#pragma once

#include <imgui.h>

#include "CanvasGripLogic.h"

// The grips of a canvas's bottom corners, which resize it: flat's window (CanvasWindow.h) and VR's panel
// (UIImGuiPanel::setCornerResize) draw and hit them the same way.
namespace f4cf::imgui
{
    // the grip of a canvas's bottom corner in layout pixels: how far it reaches along each side from the corner, and the
    // square a press takes it in; on flat, where the mouse is steady, and larger in VR, for the distance it is seen at
    // and the wand's shake
    inline constexpr float WINDOW_GRIP_PIXELS = 32.0f;
    inline constexpr float WINDOW_GRIP_HIT_PIXELS = 32.0f;
    inline constexpr float PANEL_GRIP_PIXELS = 38.0f;
    inline constexpr float PANEL_GRIP_HIT_PIXELS = 72.0f;

    namespace internal
    {
        /**
         * A canvas as its grips are drawn on it: its top left in ImGui's display, its size, and its border's thickness
         * and corner radius, all in its layout pixels.
         */
        struct GripFrame
        {
            ImVec2 origin;
            ImVec2 size;
            float border = 0.0f;
            float radius = 0.0f;
        };

        float gripSide(const GripFrame& frame, float gripPixels);
        void drawGrips(const GripFrame& frame, bool leftGrip, float gripPixels, float hitPixels, WindowGesture lit);
    }
}
