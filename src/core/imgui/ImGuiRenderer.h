#pragma once

#include <cstdint>
#include <future>
#include <vector>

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
     */
    namespace renderer
    {
        /**
         * Create the quad pipeline and register the draw callback on the shared Submit hook
         * (idempotent). False while the D3D device or the OpenVR compositor is unavailable - safe to
         * retry every frame from the game thread.
         */
        bool ensureInstalled();

        /**
         * Hand this frame's ImGui pixels and quads to the render thread (game thread). An empty
         * frame goes dormant, and its texture writes wait for the next frame that is drawn. The
         * texture the frame names is created when its first frame is drawn.
         */
        void publish(RenderFrame&& frame);

        void setSrgbImageShader(const ImDrawList* drawList, const ImDrawCmd* command);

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

        std::future<Capture> requestCapture();
    }
}
