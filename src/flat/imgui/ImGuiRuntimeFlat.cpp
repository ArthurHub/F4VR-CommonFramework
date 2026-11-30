#include "core/imgui/ImGuiRuntime.h"

#include <cmath>

#include "core/imgui/ImGuiSettings.h"

// Flat's side of where the canvases are drawn: a rectangle of the screen, the canvas's pixel size at its placement's scale.
namespace f4cf::imgui::internal
{
    /**
     * The supersample factor the mod set, 1 unless it scales its canvases: a canvas drawn at a scale is rasterized at
     * the same scale, so each of its texture's pixels is one screen pixel.
     */
    float atlasFactor()
    {
        return supersample();
    }

    /**
     * None: the screen has no viewer distance, so overlapping canvases keep the order they were packed in.
     */
    RE::NiPoint3 viewerPosition()
    {
        return {};
    }

    /**
     * The canvas's corners on the screen, in its pixels, from the placement's corner, at the canvas's size times the
     * placement's scale, on whole pixels so the texture's pixels land on the screen's.
     */
    void placeQuad(CanvasQuad& quad, const CanvasPlacement& placement, const int width, const int height, const RE::NiPoint3&)
    {
        const float left = std::round(placement.screenX);
        const float top = std::round(placement.screenY);
        const auto right = left + std::round(static_cast<float>(width) * placement.screenScale);
        const auto bottom = top + std::round(static_cast<float>(height) * placement.screenScale);
        quad.topLeft = RE::NiPoint3(left, top, 0.0f);
        quad.topRight = RE::NiPoint3(right, top, 0.0f);
        quad.bottomRight = RE::NiPoint3(right, bottom, 0.0f);
        quad.bottomLeft = RE::NiPoint3(left, bottom, 0.0f);
    }

    /**
     * 0: the screen does not curve a canvas.
     */
    float curveRadiusOf(const CanvasPlacement&)
    {
        return 0.0f;
    }

    /**
     * The canvas's own quad.
     */
    void appendDrawnQuads(std::vector<CanvasQuad>& quads, const CanvasQuad& quad, const CanvasPlacement&, const RE::NiPoint3&)
    {
        quads.push_back(quad);
    }

    /**
     * The quads' corners arrive in the target's normalized coordinates, converted from screen pixels as they are drawn
     * (toTarget), so they pass through.
     */
    const char* quadVertexShader()
    {
        return R"(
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
    }

    /**
     * A quad whose corners are screen pixels, in the target's normalized coordinates, where the target's top left is
     * (-1, 1).
     */
    CanvasQuad toTarget(const CanvasQuad& quad, const render::DrawFrame& frame)
    {
        CanvasQuad converted = quad;
        for (RE::NiPoint3* corner : { &converted.topLeft, &converted.topRight, &converted.bottomRight, &converted.bottomLeft }) {
            corner->x = corner->x / frame.width * 2.0f - 1.0f;
            corner->y = 1.0f - corner->y / frame.height * 2.0f;
        }
        return converted;
    }

    /**
     * One draw, on top: the screen has no scene depth and one view.
     */
    void drawQuadVertices(const render::DrawFrame& frame, ID3D11DepthStencilState* onTop, std::size_t, const std::size_t vertexCount)
    {
        frame.context->OMSetDepthStencilState(onTop, 0);
        frame.context->Draw(static_cast<UINT>(vertexCount), 0);
    }
}
