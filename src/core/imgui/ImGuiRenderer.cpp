#include "ImGuiRenderer.h"

#include <algorithm>
#include <cstring>
#include <format>
#include <iterator>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <utility>
#include <vector>

#include <d3d11.h>
#include <d3dcompiler.h>

#include <imgui_impl_dx11.h>

#include "core/render/RenderUtils.h"

namespace f4cf::imgui::internal::renderer
{
    namespace
    {
        /**
         * One corner of a canvas quad, already in world space (the game thread resolved the
         * placement) plus its spot in the atlas. Putting world coordinates in the vertex buffer
         * rather than a per-quad model matrix means every canvas this frame draws in ONE call.
         */
        struct QuadVertex
        {
            float x;
            float y;
            float z;
            float u;
            float v;
        };

        constexpr UINT VERTICES_PER_QUAD = 6;

        // a flat canvas is one quad, and a curved one is up to 90, for half of a cylinder
        constexpr UINT MAX_QUADS = 256;
        constexpr UINT MAX_QUAD_VERTICES = MAX_QUADS * VERTICES_PER_QUAD;

#ifdef ENABLE_FALLOUT_VR
        // Same stereo split the rest of the framework's overlays use: FO4VR renders both eyes into
        // one double-wide target, so each quad is drawn instanced x2 and the shader picks the eye by
        // SV_InstanceID, then packs X into that eye's half with a clip/cull split.
        const char* K_QUAD_VERTEX_SHADER = R"(
struct VS_INPUT {
    float3 vPos : POS;
    float2 vUV : TEXCOORD0;
    uint instanceId : SV_InstanceID;
};

struct VS_OUTPUT {
    float4 vPos : SV_POSITION;
    float2 vUV : TEXCOORD0;
    float clipDistance : SV_ClipDistance0;
    float cullDistance : SV_CullDistance0;
};

cbuffer Camera : register(b0) {
    column_major float4x4 matProjView[2];
    float4 posAdjust[2];
};

VS_OUTPUT main(VS_INPUT input) {
    const float4 eyeClipEdge[2] = { { -1, 0, 0, 1 }, { 1, 0, 0, 1 } };
    const float eyeOffsetScale[2] = { -0.5, 0.5 };

    float4 pos = float4(input.vPos.xyz, 1.0f);
    pos.xyz -= posAdjust[input.instanceId].xyz;
    pos = mul(matProjView[input.instanceId], pos);

    VS_OUTPUT output;
    output.vUV = input.vUV;
    output.clipDistance = dot(pos, eyeClipEdge[input.instanceId]);
    output.cullDistance = output.clipDistance;
    output.vPos = pos;
    output.vPos.x *= 0.5;
    output.vPos.x += eyeOffsetScale[input.instanceId] * output.vPos.w;
    return output;
}
)";
#else
        // Flat: the quads' corners arrive in the target's normalized coordinates, converted from screen pixels as
        // they are drawn (drawQuads), so they pass through.
        const char* K_QUAD_VERTEX_SHADER = R"(
struct VS_INPUT {
    float3 vPos : POS;
    float2 vUV : TEXCOORD0;
};

struct VS_OUTPUT {
    float4 vPos : SV_POSITION;
    float2 vUV : TEXCOORD0;
};

VS_OUTPUT main(VS_INPUT input) {
    VS_OUTPUT output;
    output.vPos = float4(input.vPos.xy, 0.0f, 1.0f);
    output.vUV = input.vUV;
    return output;
}
)";
#endif

        const char* K_QUAD_PIXEL_SHADER = R"(
Texture2D atlas : register(t0);
SamplerState atlasSampler : register(s0);

struct PS_INPUT {
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD0;
};

float4 main(PS_INPUT input) : SV_Target {
    return atlas.Sample(atlasSampler, input.uv);
}
)";

        // An image of the content whose view decodes sRGB, drawn by ImGui's backend with this in place of
        // its own pixel shader, which it matches but for the encoding. The canvas texture is not
        // sRGB-encoded, so the sample is encoded back, or the image would come out darker than its file.
        const char* K_SRGB_IMAGE_PIXEL_SHADER = R"(
Texture2D image : register(t0);
SamplerState imageSampler : register(s0);

struct PS_INPUT {
    float4 pos : SV_POSITION;
    float4 col : COLOR0;
    float2 uv : TEXCOORD0;
};

float3 linearToSrgb(float3 value) {
    value = saturate(value);
    return value <= 0.0031308 ? value * 12.92 : 1.055 * pow(max(value, 1.0e-6), 1.0 / 2.4) - 0.055;
}

float4 main(PS_INPUT input) : SV_Target {
    float4 texel = image.Sample(imageSampler, input.uv);
    return input.col * float4(linearToSrgb(texel.rgb), texel.a);
}
)";

        // --- shared by both threads ------------------------------------------------------------
        RenderFrame s_frame;
        std::mutex s_frameMutex;

        // --- game thread only -------------------------------------------------------------------
        bool s_installed = false;
        bool s_loggedInitFailed = false;
        render::DrawCallbackId s_drawCallback = render::INVALID_DRAW_CALLBACK;

        // --- render thread only -----------------------------------------------------------------
        /**
         * A texture an ImGui frame is rasterized into, which the quads then sample.
         */
        struct RenderTarget
        {
            ID3D11Texture2D* texture = nullptr;
            ID3D11RenderTargetView* rtv = nullptr;
            ID3D11ShaderResourceView* srv = nullptr;

            // the size asked for last, also when the texture could not be created at it
            int width = 0;
            int height = 0;
        };

        // The atlas the canvases share, the texture of the dedicated canvas, and the texture of the own context's
        // canvas. Each is created by the first frame that draws into it, so a mod has only the ones it uses.
        RenderTarget s_atlasTarget;
        RenderTarget s_dedicatedTarget;
        RenderTarget s_ownContextTarget;

        RenderTarget& targetOf(const PassTarget target)
        {
            switch (target) {
            case PassTarget::Dedicated:
                return s_dedicatedTarget;
            case PassTarget::OwnContext:
                return s_ownContextTarget;
            case PassTarget::Atlas:
                break;
            }
            return s_atlasTarget;
        }

        // the context of the frame being drawn, for the callbacks of its draw data
        ID3D11DeviceContext* s_drawContext = nullptr;

        // --- a capture of the canvases' texture: asked on any thread, made on the render thread ---------
        /**
         * A capture that was asked for: the promise its pixels are given to, and the render thread's copy of the
         * texture, which the CPU reads once the GPU has made it.
         */
        struct CaptureRequest
        {
            std::promise<Capture> promise;
            ID3D11Texture2D* staging = nullptr;
            Capture capture;
        };

        // asked for, and not copied yet
        std::mutex s_captureMutex;
        std::unique_ptr<CaptureRequest> s_captureAsked;

        // render thread only: copied, and not read yet
        std::unique_ptr<CaptureRequest> s_captureCopied;

        // --- D3D objects, created once ----------------------------------------------------------
        ID3D11VertexShader* s_quadVertexShader = nullptr;
        ID3D11PixelShader* s_quadPixelShader = nullptr;
        ID3D11PixelShader* s_srgbImagePixelShader = nullptr;
        ID3D11InputLayout* s_quadInputLayout = nullptr;
        ID3D11Buffer* s_quadVertexBuffer = nullptr;
        ID3D11SamplerState* s_atlasSampler = nullptr;
        ID3D11RasterizerState* s_quadRasterizer = nullptr;
        ID3D11DepthStencilState* s_quadDepthStencil = nullptr;

        // One depth-testing state per comparison function, built on demand: the engine's comparison
        // is read from the captured frame rather than assumed, so which one is needed is not known
        // until the first draw.
        std::array<ID3D11DepthStencilState*, 9> s_quadDepthTestStates{};
        ID3D11BlendState* s_quadBlend = nullptr;

        bool compileShader(const char* source, const char* name, const char* target, ID3DBlob** outBlob)
        {
            ID3DBlob* errorBlob = nullptr;
            const HRESULT hr = D3DCompile(source,
                std::strlen(source),
                name,
                nullptr,
                nullptr,
                "main",
                target,
                D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_PACK_MATRIX_COLUMN_MAJOR,
                0,
                outBlob,
                &errorBlob);
            if (FAILED(hr)) {
                if (errorBlob) {
                    logger::error("{} compile failed: {}", name, static_cast<const char*>(errorBlob->GetBufferPointer()));
                    errorBlob->Release();
                }
                return false;
            }
            return true;
        }

        void releaseTarget(RenderTarget& target)
        {
            if (target.srv) {
                target.srv->Release();
            }
            if (target.rtv) {
                target.rtv->Release();
            }
            if (target.texture) {
                target.texture->Release();
            }
            target = {};
        }

        /**
         * Have the target at the given size, in texture pixels: created the first time, and created again
         * when the size changes, which it does for the dedicated canvas when the canvas changes its size.
         * False when it cannot be created at that size, which is logged and not tried again until the size
         * changes.
         */
        bool ensureTarget(ID3D11Device* device, RenderTarget& target, const int width, const int height)
        {
            if (target.width == width && target.height == height) {
                return target.srv != nullptr;
            }
            releaseTarget(target);
            target.width = width;
            target.height = height;

            D3D11_TEXTURE2D_DESC desc{};
            desc.Width = static_cast<UINT>(width);
            desc.Height = static_cast<UINT>(height);
            desc.MipLevels = 1;
            desc.ArraySize = 1;
            desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            desc.SampleDesc.Count = 1;
            desc.Usage = D3D11_USAGE_DEFAULT;
            desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
            if (FAILED(device->CreateTexture2D(&desc, nullptr, &target.texture)) || FAILED(device->CreateRenderTargetView(target.texture, nullptr, &target.rtv)) ||
                FAILED(device->CreateShaderResourceView(target.texture, nullptr, &target.srv))) {
                logger::error("ImGui canvas texture of {}x{} could not be created; its canvases are not drawn", width, height);
                releaseTarget(target);
                target.width = width;
                target.height = height;
                return false;
            }
            logger::info("ImGui canvas texture created ({}x{})", width, height);
            return true;
        }

        /**
         * The pipeline that composites the canvases into the world. The textures they are rasterized into
         * are created by the frames that draw into them, see ensureTarget.
         */
        bool createDeviceObjects(ID3D11Device* device)
        {
            ID3DBlob* vsBlob = nullptr;
            if (!compileShader(K_QUAD_VERTEX_SHADER, "F4CFImGuiQuadVS", "vs_5_0", &vsBlob)) {
                return false;
            }
            HRESULT hr = device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &s_quadVertexShader);
            if (FAILED(hr)) {
                vsBlob->Release();
                return false;
            }
            const D3D11_INPUT_ELEMENT_DESC layoutDesc[] = {
                { "POS", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
                { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
            };
            hr = device->CreateInputLayout(layoutDesc, 2, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &s_quadInputLayout);
            vsBlob->Release();
            if (FAILED(hr)) {
                return false;
            }

            ID3DBlob* psBlob = nullptr;
            if (!compileShader(K_QUAD_PIXEL_SHADER, "F4CFImGuiQuadPS", "ps_5_0", &psBlob)) {
                return false;
            }
            hr = device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &s_quadPixelShader);
            psBlob->Release();
            if (FAILED(hr)) {
                return false;
            }

            psBlob = nullptr;
            if (!compileShader(K_SRGB_IMAGE_PIXEL_SHADER, "F4CFImGuiSrgbImagePS", "ps_5_0", &psBlob)) {
                return false;
            }
            hr = device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &s_srgbImagePixelShader);
            psBlob->Release();
            if (FAILED(hr)) {
                return false;
            }

            D3D11_BUFFER_DESC vertexDesc{};
            vertexDesc.Usage = D3D11_USAGE_DYNAMIC;
            vertexDesc.ByteWidth = sizeof(QuadVertex) * MAX_QUAD_VERTICES;
            vertexDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
            vertexDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            if (FAILED(device->CreateBuffer(&vertexDesc, nullptr, &s_quadVertexBuffer))) {
                return false;
            }

            D3D11_SAMPLER_DESC samplerDesc{};
            samplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
            samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
            samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
            samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
            samplerDesc.ComparisonFunc = D3D11_COMPARISON_ALWAYS;
            if (FAILED(device->CreateSamplerState(&samplerDesc, &s_atlasSampler))) {
                return false;
            }

            D3D11_RASTERIZER_DESC rasterDesc{};
            rasterDesc.FillMode = D3D11_FILL_SOLID;
            // no back-face culling: a canvas seen from behind should still render rather than vanish
            rasterDesc.CullMode = D3D11_CULL_NONE;
            rasterDesc.FrontCounterClockwise = TRUE;
            rasterDesc.DepthClipEnable = TRUE;
            if (FAILED(device->CreateRasterizerState(&rasterDesc, &s_quadRasterizer))) {
                return false;
            }

            // the Submit path has no scene depth bound; overlays draw on top
            D3D11_DEPTH_STENCIL_DESC depthDesc{};
            depthDesc.DepthEnable = FALSE;
            depthDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
            depthDesc.DepthFunc = D3D11_COMPARISON_ALWAYS;
            if (FAILED(device->CreateDepthStencilState(&depthDesc, &s_quadDepthStencil))) {
                return false;
            }

            // PREMULTIPLIED alpha (ONE / INV_SRC_ALPHA), not the usual SRC_ALPHA / INV_SRC_ALPHA:
            // ImGui's DX11 backend blends alpha as ONE / INV_SRC_ALPHA, so rasterizing onto a
            // cleared transparent atlas leaves colour already multiplied by coverage. Compositing
            // that with straight alpha would apply coverage twice and halo every glyph edge.
            D3D11_BLEND_DESC blendDesc{};
            blendDesc.RenderTarget[0].BlendEnable = TRUE;
            blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
            blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
            blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
            blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
            blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
            blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
            blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
            if (FAILED(device->CreateBlendState(&blendDesc, &s_quadBlend))) {
                return false;
            }

            return true;
        }

        void appendQuad(std::vector<QuadVertex>& vertices, const CanvasQuad& quad)
        {
            const auto vertex = [](const RE::NiPoint3& p, const float u, const float v) {
                return QuadVertex{ .x = p.x, .y = p.y, .z = p.z, .u = u, .v = v };
            };
            const QuadVertex topLeft = vertex(quad.topLeft, quad.u0, quad.v0);
            const QuadVertex topRight = vertex(quad.topRight, quad.u1, quad.v0);
            const QuadVertex bottomRight = vertex(quad.bottomRight, quad.u1, quad.v1);
            const QuadVertex bottomLeft = vertex(quad.bottomLeft, quad.u0, quad.v1);
            vertices.push_back(topLeft);
            vertices.push_back(topRight);
            vertices.push_back(bottomRight);
            vertices.push_back(topLeft);
            vertices.push_back(bottomRight);
            vertices.push_back(bottomLeft);
        }

#ifdef ENABLE_FALLOUT_VR
        /**
         * The state that lets the world hide a canvas: test against the engine's own depth with its
         * own comparison, and never write. The write mask matters as much as the read-only view the
         * host binds - together they make it impossible for a canvas to disturb the scene's depth.
         *
         * Falls back to the always-on-top state if the state cannot be built, so a canvas still draws.
         */
        ID3D11DepthStencilState* quadDepthTestState(ID3D11Device* device, const D3D11_COMPARISON_FUNC comparison)
        {
            const auto index = static_cast<std::size_t>(comparison);
            if (index >= s_quadDepthTestStates.size()) {
                return s_quadDepthStencil;
            }
            if (!s_quadDepthTestStates[index]) {
                D3D11_DEPTH_STENCIL_DESC desc{};
                desc.DepthEnable = TRUE;
                desc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
                desc.DepthFunc = comparison;
                if (FAILED(device->CreateDepthStencilState(&desc, &s_quadDepthTestStates[index]))) {
                    return s_quadDepthStencil;
                }
            }
            return s_quadDepthTestStates[index];
        }
#endif

#ifndef ENABLE_FALLOUT_VR
        /**
         * Flat: a quad whose corners are screen pixels, in the target's normalized coordinates, where the
         * target's top left is (-1, 1).
         */
        CanvasQuad toTargetCoordinates(CanvasQuad quad, const float width, const float height)
        {
            for (RE::NiPoint3* corner : { &quad.topLeft, &quad.topRight, &quad.bottomRight, &quad.bottomLeft }) {
                corner->x = corner->x / width * 2.0f - 1.0f;
                corner->y = 1.0f - corner->y / height * 2.0f;
            }
            return quad;
        }
#endif

        /**
         * Composite the canvases: every quad samples the same texture with the same shaders, so the only
         * thing that splits a draw is whether the world may hide it. The quads arrive sorted with the
         * occluded ones first, so that is at most two draws (x2 each for the eye split) - and exactly
         * one whenever every canvas agrees, which is the usual case. Flat has no scene depth and one
         * view: one draw, on top.
         */
        void drawQuads(const render::SubmitFrame& submitFrame, const std::vector<CanvasQuad>& quads, ID3D11ShaderResourceView* texture)
        {
            std::vector<QuadVertex> vertices;
            vertices.reserve(quads.size() * VERTICES_PER_QUAD);
            std::size_t occludedVertices = 0;
            for (const auto& quad : quads) {
                if (vertices.size() + VERTICES_PER_QUAD > MAX_QUAD_VERTICES) {
                    break;
                }
#ifdef ENABLE_FALLOUT_VR
                appendQuad(vertices, quad);
#else
                appendQuad(vertices, toTargetCoordinates(quad, submitFrame.width, submitFrame.height));
#endif
                if (quad.occluded) {
                    occludedVertices = vertices.size(); // the sort keeps these contiguous, at the front
                }
            }
            if (vertices.empty()) {
                return;
            }

            auto* context = submitFrame.context;
            D3D11_MAPPED_SUBRESOURCE mapped{};
            if (FAILED(context->Map(s_quadVertexBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
                return;
            }
            std::memcpy(mapped.pData, vertices.data(), vertices.size() * sizeof(QuadVertex));
            context->Unmap(s_quadVertexBuffer, 0);

            context->IASetInputLayout(s_quadInputLayout);
            context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            constexpr UINT stride = sizeof(QuadVertex);
            constexpr UINT offset = 0;
            ID3D11Buffer* vertexBuffer = s_quadVertexBuffer;
            context->IASetVertexBuffers(0, 1, &vertexBuffer, &stride, &offset);
            context->IASetIndexBuffer(nullptr, DXGI_FORMAT_UNKNOWN, 0);
            context->VSSetShader(s_quadVertexShader, nullptr, 0);
            context->PSSetShader(s_quadPixelShader, nullptr, 0);
            context->PSSetShaderResources(0, 1, &texture);
            context->PSSetSamplers(0, 1, &s_atlasSampler);
            context->RSSetState(s_quadRasterizer);
            FLOAT blendFactor[4] = {};
            context->OMSetBlendState(s_quadBlend, blendFactor, 0xFFFFFFFF);

#ifndef ENABLE_FALLOUT_VR
            (void)occludedVertices;
            context->OMSetDepthStencilState(s_quadDepthStencil, 0);
            context->Draw(static_cast<UINT>(vertices.size()), 0);
#else
            // with no scene depth captured there is nothing to test against, so everything draws on
            // top exactly as it did before occlusion existed
            const std::size_t occludedCount = submitFrame.sceneDepth ? occludedVertices : 0;
            if (occludedCount > 0) {
                context->OMSetDepthStencilState(quadDepthTestState(submitFrame.device, submitFrame.sceneDepthComparison), 0);
                context->DrawInstanced(static_cast<UINT>(occludedCount), 2, 0, 0); // x2: the shader splits the eyes
            }
            if (occludedCount < vertices.size()) {
                context->OMSetDepthStencilState(s_quadDepthStencil, 0);
                context->DrawInstanced(static_cast<UINT>(vertices.size() - occludedCount), 2, static_cast<UINT>(occludedCount), 0);
            }
#endif
        }

        /**
         * Copies the texture a frame was just drawn into for a capture that was asked for, into a texture the CPU
         * reads, which readCapture reads once the GPU has made it. A capture copied before and not read yet is
         * dropped, which breaks its promise.
         */
        void copyForCapture(ID3D11Device* device, ID3D11DeviceContext* context, const RenderTarget& target, const bool dedicated)
        {
            std::unique_ptr<CaptureRequest> request;
            {
                std::scoped_lock lock(s_captureMutex);
                request = std::move(s_captureAsked);
            }
            if (!request) {
                return;
            }
            if (s_captureCopied && s_captureCopied->staging) {
                s_captureCopied->staging->Release();
            }
            s_captureCopied.reset();

            D3D11_TEXTURE2D_DESC desc{};
            target.texture->GetDesc(&desc);
            desc.Usage = D3D11_USAGE_STAGING;
            desc.BindFlags = 0;
            desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            desc.MiscFlags = 0;
            if (FAILED(device->CreateTexture2D(&desc, nullptr, &request->staging))) {
                request->promise.set_exception(std::make_exception_ptr(std::runtime_error("the texture to read the canvases back could not be created")));
                return;
            }
            context->CopyResource(request->staging, target.texture);
            request->capture = { .width = target.width, .height = target.height, .dedicated = dedicated, .rgba = {} };
            s_captureCopied = std::move(request);
        }

        /**
         * Reads the copy of a capture into its pixels once the GPU has made it, without waiting for the GPU: a copy
         * that is not made yet is read by a later frame.
         */
        void readCapture(ID3D11DeviceContext* context)
        {
            if (!s_captureCopied) {
                return;
            }
            auto& request = *s_captureCopied;
            D3D11_MAPPED_SUBRESOURCE mapped{};
            const HRESULT hr = context->Map(request.staging, 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &mapped);
            if (hr == DXGI_ERROR_WAS_STILL_DRAWING) {
                return;
            }
            if (SUCCEEDED(hr)) {
                auto& capture = request.capture;
                const auto rowBytes = static_cast<std::size_t>(capture.width) * 4;
                capture.rgba.resize(rowBytes * static_cast<std::size_t>(capture.height));
                for (int row = 0; row < capture.height; ++row) {
                    std::memcpy(capture.rgba.data() + rowBytes * row, static_cast<const std::uint8_t*>(mapped.pData) + static_cast<std::size_t>(mapped.RowPitch) * row, rowBytes);
                }
                context->Unmap(request.staging, 0);
                request.promise.set_value(std::move(capture));
            } else {
                request.promise.set_exception(
                    std::make_exception_ptr(std::runtime_error(std::format("the canvases could not be read back (0x{:08X})", static_cast<unsigned>(hr)))));
            }
            request.staging->Release();
            s_captureCopied.reset();
        }

        /**
         * The distance to the viewer of a pass's farthest quad, which orders the passes' composites.
         */
        float farthestQuad(const FramePass& pass)
        {
            float farthest = 0.0f;
            for (const auto& quad : pass.quads) {
                farthest = (std::max)(farthest, quad.viewerDistance);
            }
            return farthest;
        }

        /**
         * The registered draw callback. Two steps: rasterize each ImGui frame flat into its texture, the
         * atlas, the dedicated canvas's own or the own context's canvas's, then place slices of those textures
         * in the world.
         */
        void drawFrame(const render::SubmitFrame& submitFrame)
        {
            // take a reference and draw outside the lock, so publishing never waits on a draw.
            // ImGui_ImplDX11_RenderDrawData reads its backend state off the current ImGui context, which the
            // game thread may switch between the main context and the own one, but both have the same backend
            // data (see ensureOwnContext), which is set once at init and never changes - a stable read from here.
            std::vector<FramePass> passes;
            std::vector<TextureWrite> textureWrites;
            {
                std::scoped_lock lock(s_frameMutex);
                passes = s_frame.passes;
                // written once, also when the frame is drawn again
                textureWrites = std::exchange(s_frame.textureWrites, {});
            }
            auto* context = submitFrame.context;
            writeTextures(context, textureWrites);
            readCapture(context);

            // step 1: each frame into its texture. ImGui_ImplDX11_RenderDrawData sets its own viewport
            // and projection from the draw data's display size, and backs up / restores the
            // pipeline around itself - including vertex-shader constant buffer b0, which is where
            // the hook host put the camera matrices step 2 needs. It does NOT touch render targets,
            // hence the rebind below.
            // The capture is of the first frame's texture, the mod's canvases'.
            std::vector<std::pair<const FramePass*, ID3D11ShaderResourceView*>> drawn;
            for (const auto& pass : passes) {
                RenderTarget& target = targetOf(pass.target);
                if (pass.empty() || !ensureTarget(submitFrame.device, target, pass.textureWidth, pass.textureHeight)) {
                    continue;
                }
                constexpr FLOAT transparent[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
                context->OMSetRenderTargets(1, &target.rtv, nullptr);
                context->ClearRenderTargetView(target.rtv, transparent);
                s_drawContext = context;
                ImGui_ImplDX11_RenderDrawData(&pass.drawData->drawData);
                s_drawContext = nullptr;
                if (&pass == &passes.front()) {
                    copyForCapture(submitFrame.device, context, target, pass.target == PassTarget::Dedicated);
                }
                drawn.emplace_back(&pass, target.srv);
            }
            if (drawn.empty()) {
                return;
            }

            // step 2: back onto the eye texture the hook host bound for us. Rebinding it is this
            // callback's responsibility - the host binds it once for the whole callback list, so a
            // callback that redirects the render target and does not put it back would silently
            // steal every overlay drawn after it.
            // Restores the host's DEPTH view as well as its render target. Binding null here would
            // not just skip occlusion for this pass - it would strip the depth view out from under
            // every callback drawn after this one, which is the same silent theft the comment above
            // warns about, one binding further along.
            context->OMSetRenderTargets(1, &submitFrame.renderTarget, submitFrame.sceneDepth);
            D3D11_VIEWPORT viewport{};
            viewport.Width = submitFrame.width;
            viewport.Height = submitFrame.height;
            viewport.MinDepth = 0.0f;
            viewport.MaxDepth = 1.0f;
            context->RSSetViewports(1, &viewport);

            // no depth write, so where two frames' canvases overlap the farther frame is drawn first
            std::ranges::stable_sort(drawn, [](const auto& lhs, const auto& rhs) {
                return farthestQuad(*lhs.first) > farthestQuad(*rhs.first);
            });
            for (const auto& [pass, texture] : drawn) {
                drawQuads(submitFrame, pass->quads, texture);
            }
        }
    }

    /**
     * The shader an image whose view decodes sRGB is drawn with, set by a callback of the draw data before
     * the image (render thread): it encodes the sample back, as the canvas texture is not sRGB-encoded.
     * ImDrawCallback_ResetRenderState puts the backend's own back.
     */
    void setSrgbImageShader(const ImDrawList*, const ImDrawCmd*)
    {
        if (s_drawContext) {
            s_drawContext->PSSetShader(s_srgbImagePixelShader, nullptr, 0);
        }
    }

    bool ensureInstalled()
    {
        if (!s_installed) {
            auto* device = render::getDevice();
            if (!device) {
                return false;
            }
            if (!createDeviceObjects(device)) {
                if (!s_loggedInitFailed) {
                    s_loggedInitFailed = true;
                    logger::error("D3D initialization failed; ImGui canvases disabled");
                }
                return false;
            }
            s_installed = true;
            s_drawCallback = render::registerDrawCallback("ImGuiCanvases", &drawFrame, render::DRAW_ORDER_PANELS);
        }

        return render::ensureInstalled();
    }

    void publish(RenderFrame&& frame)
    {
        const bool hasContent = !frame.empty();
        // a frame of canvases that are all drawn on top needs no scene depth
        const bool readsSceneDepth = std::ranges::any_of(frame.passes, [](const FramePass& pass) {
            return std::ranges::any_of(pass.quads, &CanvasQuad::occluded);
        });
        {
            std::scoped_lock lock(s_frameMutex);
            // the texture writes of a frame that was not drawn come before this frame's
            frame.textureWrites.insert(frame.textureWrites.begin(), std::make_move_iterator(s_frame.textureWrites.begin()), std::make_move_iterator(s_frame.textureWrites.end()));
            s_frame = std::move(frame);
        }
        render::setDrawCallbackActive(s_drawCallback, hasContent, readsSceneDepth);
    }

    /**
     * Asks the render thread for the pixels of the texture the canvases are drawn into, as the next frame that draws a
     * canvas leaves it (any thread). The future is ready 1-3 frames later, once the GPU has made the copy, and never
     * while no canvas is drawn: wait for it with a timeout. A capture asked again before it was copied is replaced,
     * which breaks the first one's promise.
     */
    std::future<Capture> requestCapture()
    {
        auto request = std::make_unique<CaptureRequest>();
        auto future = request->promise.get_future();
        std::scoped_lock lock(s_captureMutex);
        s_captureAsked = std::move(request);
        return future;
    }
}
