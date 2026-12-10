#include "core/imgui/ImGuiRuntime.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "ImGuiPointerLogic.h"
#include "core/common/MatrixUtils.h"
#include "core/imgui/ImGuiSettings.h"
#include "vr/game/VRPlayerNodes.h"

// VR's side of where the canvases are drawn: a quad in the world, curved or flat, seen from the headset and drawn into
// both eyes, hidden by the world where the canvas asks.
namespace f4cf::imgui::internal
{
    namespace
    {
        // a curved canvas is drawn as flat pieces side by side, each turned this much from the one beside it
        constexpr float CURVE_PIECE_DEGREES = 2.0f;

        // One depth-testing state per comparison function, built on demand: the engine's comparison is read from the
        // captured frame rather than assumed, so which one is needed is not known until the first draw. Render thread.
        std::array<ID3D11DepthStencilState*, 9> s_quadDepthTestStates{};

        /**
         * The state that lets the world hide a canvas: test against the engine's own depth with its own comparison, and
         * never write. The write mask matters as much as the read-only view the host binds - together they make it
         * impossible for a canvas to disturb the scene's depth.
         *
         * Falls back to the always-on-top state if the state cannot be built, so a canvas still draws.
         */
        ID3D11DepthStencilState* quadDepthTestState(ID3D11Device* device, const D3D11_COMPARISON_FUNC comparison, ID3D11DepthStencilState* onTop)
        {
            const auto index = static_cast<std::size_t>(comparison);
            if (index >= s_quadDepthTestStates.size()) {
                return onTop;
            }
            if (!s_quadDepthTestStates[index]) {
                D3D11_DEPTH_STENCIL_DESC desc{};
                desc.DepthEnable = TRUE;
                desc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
                desc.DepthFunc = comparison;
                if (FAILED(device->CreateDepthStencilState(&desc, &s_quadDepthTestStates[index]))) {
                    return onTop;
                }
            }
            return s_quadDepthTestStates[index];
        }
    }

    /**
     * The supersample factor the mod set: a quad in the world is resampled as the headset sees it at any distance.
     */
    float atlasFactor()
    {
        return supersample();
    }

    /**
     * The headset, which orders overlapping quads: far ones are drawn first.
     */
    RE::NiPoint3 viewerPosition()
    {
        const auto* nodes = game::getVRPlayerNodes();
        return nodes && nodes->hmdNode ? nodes->hmdNode->world.translate : RE::NiPoint3();
    }

    /**
     * The canvas's four corners in the world: local +X is right, local +Z is up, and the quad is centred on the
     * transform's translate. For a curved canvas this is the quad as it is when flat, see appendDrawnQuads.
     */
    void placeQuad(CanvasQuad& quad, const CanvasPlacement& placement, int, int, const RE::NiPoint3& viewer)
    {
        const RE::NiMatrix3 toWorld = placement.transform.rotate.Transpose(); // the codebase's local->world convention
        const RE::NiPoint3 right = toWorld * RE::NiPoint3(1, 0, 0) * (placement.worldWidth * 0.5f);
        const RE::NiPoint3 up = toWorld * RE::NiPoint3(0, 0, 1) * (placement.worldHeight * 0.5f);
        const RE::NiPoint3 centre = placement.transform.translate;
        quad.topLeft = centre - right + up;
        quad.topRight = centre + right + up;
        quad.bottomRight = centre + right - up;
        quad.bottomLeft = centre - right - up;
        quad.viewerDistance = common::MatrixUtils::vec3Len(centre - viewer);
    }

    float curveRadiusOf(const CanvasPlacement& placement)
    {
        return placement.curveRadius;
    }

    /**
     * Add the quads a canvas is drawn with. A flat canvas is drawn with its own quad. A curved one is that quad bent
     * around a cylinder (CurvedQuad), drawn as flat pieces side by side, each with its part of the canvas's texture.
     * A piece has its own distance to the viewer, so the far pieces of a canvas are drawn before its near ones.
     */
    void appendDrawnQuads(std::vector<CanvasQuad>& quads, const CanvasQuad& quad, const CanvasPlacement& placement, const RE::NiPoint3& viewer)
    {
        const float curveRadius = placement.curveRadius;
        if (!(curveRadius > 0.0f)) {
            quads.push_back(quad);
            return;
        }

        const CurvedQuad curve(quad.topLeft, quad.topRight, quad.bottomLeft, curveRadius);
        const int pieces = (std::max)(1, static_cast<int>(std::ceil(common::MatrixUtils::radsToDegrees(curve.arc()) / CURVE_PIECE_DEGREES)));
        RE::NiPoint3 top = curve.pointAt(0.0f, 0.0f);
        RE::NiPoint3 bottom = curve.pointAt(0.0f, 1.0f);
        for (int i = 1; i <= pieces; ++i) {
            // a piece starts at the very points the one before it ends at, so no gap shows between them
            const float from = static_cast<float>(i - 1) / static_cast<float>(pieces);
            const float to = static_cast<float>(i) / static_cast<float>(pieces);
            const RE::NiPoint3 nextTop = curve.pointAt(to, 0.0f);
            const RE::NiPoint3 nextBottom = curve.pointAt(to, 1.0f);

            CanvasQuad piece = quad;
            piece.topLeft = top;
            piece.topRight = nextTop;
            piece.bottomRight = nextBottom;
            piece.bottomLeft = bottom;
            piece.u0 = std::lerp(quad.u0, quad.u1, from);
            piece.u1 = std::lerp(quad.u0, quad.u1, to);
            piece.viewerDistance = common::MatrixUtils::vec3Len((top + nextBottom) * 0.5f - viewer);
            quads.push_back(piece);

            top = nextTop;
            bottom = nextBottom;
        }
    }

    /**
     * The quad as it is: its corners are in the world, which the shader projects.
     */
    CanvasQuad toTarget(const CanvasQuad& quad, const render::DrawFrame&)
    {
        return quad;
    }

    /**
     * At most two draws, x2 each for the eye split: the occluded quads, which come first, tested against the scene's
     * depth, then the rest on top. With no scene depth captured there is nothing to test against, so everything draws
     * on top.
     */
    void drawQuadVertices(const render::DrawFrame& frame, ID3D11DepthStencilState* onTop, const std::size_t occludedVertices, const std::size_t vertexCount)
    {
        auto* context = frame.context;
        const std::size_t occludedCount = frame.sceneDepth ? occludedVertices : 0;
        if (occludedCount > 0) {
            context->OMSetDepthStencilState(quadDepthTestState(frame.device, frame.sceneDepthComparison, onTop), 0);
            context->DrawInstanced(static_cast<UINT>(occludedCount), 2, 0, 0);
        }
        if (occludedCount < vertexCount) {
            context->OMSetDepthStencilState(onTop, 0);
            context->DrawInstanced(static_cast<UINT>(vertexCount - occludedCount), 2, static_cast<UINT>(occludedCount), 0);
        }
    }
}
