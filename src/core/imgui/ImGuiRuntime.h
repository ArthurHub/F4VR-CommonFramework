#pragma once

#include <cstddef>
#include <vector>

#include <d3d11.h>

#include "ImGuiCanvas.h"
#include "ImGuiLayer.h"
#include "core/render/DrawHost.h"

// Internal: where the canvases are drawn, one side per runtime. VR's is a quad in the world, curved or flat, seen from
// the headset and drawn into both eyes (vr/imgui/ImGuiRuntimeVR.cpp); flat's a rectangle of the screen, drawn 1:1
// (flat/imgui/ImGuiRuntimeFlat.cpp). The layer and the renderer are the same on both.
namespace f4cf::imgui::internal
{
    // the layer, on the game thread
    float atlasFactor();
    RE::NiPoint3 viewerPosition();
    void placeQuad(CanvasQuad& quad, const CanvasPlacement& placement, int width, int height, const RE::NiPoint3& viewer);
    float curveRadiusOf(const CanvasPlacement& placement);
    void appendDrawnQuads(std::vector<CanvasQuad>& quads, const CanvasQuad& quad, const CanvasPlacement& placement, const RE::NiPoint3& viewer);

    // the renderer, on the render thread
    const char* quadVertexShader();
    CanvasQuad toTarget(const CanvasQuad& quad, const render::SubmitFrame& frame);
    void drawQuadVertices(const render::SubmitFrame& frame, ID3D11DepthStencilState* onTop, std::size_t occludedVertices, std::size_t vertexCount);
}
