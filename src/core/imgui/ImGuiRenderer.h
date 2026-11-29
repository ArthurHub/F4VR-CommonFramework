#pragma once

#include <cstdint>
#include <future>
#include <memory>
#include <mutex>
#include <vector>

#include <d3d11.h>
#include <wrl/client.h>

#include "ImGuiLayer.h"
#include "core/render/DrawHost.h"

namespace f4cf::imgui::internal
{
    /**
     * Render-thread half of the ImGui layer: rasterizes each published ImGui frame into an offscreen
     * texture, the atlas the canvases share, the dedicated canvas's own or the own context's canvas's,
     * then composites each canvas's slice of its texture as a world-space quad on the submitted eye
     * texture, through the engine's own per-eye matrices; on flat as a rectangle of the screen, 1:1.
     *
     * ImGui emits per-command SCISSOR RECTANGLES in 2D screen space - that is how scrolling regions,
     * child windows and tables clip - and there is no scissor for an arbitrarily oriented 3D quad.
     * Which is why the draw data is rasterized flat into a texture first and only then placed in the
     * world, rather than transforming ImGui's vertices into world space directly.
     *
     * Its state is grouped by the thread that touches it: the published frame is shared under a lock, the
     * install state is the game thread's, the textures and the draw context the render thread's.
     */
    class Renderer
    {
    public:
        /**
         * The pixels of the texture the canvases were drawn into, the atlas or the dedicated canvas's own: RGBA, 4 bytes
         * a pixel, in rows from the top.
         */
        struct Capture
        {
            int width = 0;
            int height = 0;
            bool dedicated = false;
            std::vector<std::uint8_t> rgba;
        };

        static Renderer& get();

        // game thread
        bool ensureInstalled();
        void publish(RenderFrame&& frame);

        // any thread
        std::future<Capture> requestCapture();

        // render thread: a callback of ImGui's draw data, so a plain function
        static void setSrgbImageShader(const ImDrawList* drawList, const ImDrawCmd* command);

    private:
        /**
         * A texture an ImGui frame is rasterized into, which the quads then sample.
         */
        struct RenderTarget
        {
            Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
            Microsoft::WRL::ComPtr<ID3D11RenderTargetView> rtv;
            Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv;

            // the size asked for last, also when the texture could not be created at it
            int width = 0;
            int height = 0;
        };

        /**
         * A capture that was asked for: the promise its pixels are given to, and the render thread's copy of the
         * texture, which the CPU reads once the GPU has made it.
         */
        struct CaptureRequest
        {
            std::promise<Capture> promise;
            Microsoft::WRL::ComPtr<ID3D11Texture2D> staging;
            Capture capture;
        };

        Renderer() = default;

        static bool ensureTarget(ID3D11Device* device, RenderTarget& target, int width, int height);
        bool createDeviceObjects(ID3D11Device* device);
        RenderTarget& targetOf(PassTarget target);
        void drawQuads(const render::DrawFrame& submitFrame, const std::vector<CanvasQuad>& quads, ID3D11ShaderResourceView* texture) const;
        void copyForCapture(ID3D11Device* device, ID3D11DeviceContext* context, const RenderTarget& target, bool dedicated);
        void readCapture(ID3D11DeviceContext* context);
        void drawFrame(const render::DrawFrame& submitFrame);

        // --- shared by both threads, under _frameMutex ------------------------------------------
        RenderFrame _frame;
        std::mutex _frameMutex;

        // --- game thread only -------------------------------------------------------------------
        bool _installed = false;
        // the pipeline could not be created, which is not tried again: the same device and shaders fail the same way
        bool _initFailed = false;
        // the last frame published was empty, and the draw callback is dormant
        bool _publishedEmpty = false;
        render::DrawCallbackId _drawCallback = render::INVALID_DRAW_CALLBACK;

        // --- render thread only -----------------------------------------------------------------
        // The atlas the canvases share, the texture of the dedicated canvas, and the texture of the own context's
        // canvas. Each is created by the first frame that draws into it, so a mod has only the ones it uses.
        RenderTarget _atlasTarget;
        RenderTarget _dedicatedTarget;
        RenderTarget _ownContextTarget;

        // the context of the frame being drawn, for the callbacks of its draw data
        ID3D11DeviceContext* _drawContext = nullptr;

        // a capture copied, and not read yet
        std::unique_ptr<CaptureRequest> _captureCopied;

        // --- a capture asked for on any thread, and not copied yet, under _captureMutex ---------
        std::mutex _captureMutex;
        std::unique_ptr<CaptureRequest> _captureAsked;

        // --- D3D objects, created once on the game thread before the draw callback is registered, then read on the
        // render thread ------------------------------------------------------------------------------------------------
        Microsoft::WRL::ComPtr<ID3D11VertexShader> _quadVertexShader;
        Microsoft::WRL::ComPtr<ID3D11PixelShader> _quadPixelShader;
        Microsoft::WRL::ComPtr<ID3D11PixelShader> _srgbImagePixelShader;
        Microsoft::WRL::ComPtr<ID3D11InputLayout> _quadInputLayout;
        Microsoft::WRL::ComPtr<ID3D11Buffer> _quadVertexBuffer;
        Microsoft::WRL::ComPtr<ID3D11SamplerState> _atlasSampler;
        Microsoft::WRL::ComPtr<ID3D11RasterizerState> _quadRasterizer;
        Microsoft::WRL::ComPtr<ID3D11DepthStencilState> _quadDepthStencil;
        Microsoft::WRL::ComPtr<ID3D11BlendState> _quadBlend;
    };
}
