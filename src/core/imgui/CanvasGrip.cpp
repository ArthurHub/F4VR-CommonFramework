#include "CanvasGrip.h"

#include <algorithm>
#include <numbers>

#include <imgui.h>
#include <imgui_internal.h>

#include "controls/Controls.h"
#include "controls/Targets.h"

namespace f4cf::imgui::internal
{
    namespace
    {
        constexpr float QUARTER_TURN = std::numbers::pi_v<float> * 0.5f;
    }

    /**
     * How far the grip reaches along each side from the corner: the grip's size, and past the corner's curve by the
     * border at least, so it never shrinks to the sliver between the curve and its chord.
     */
    float gripSide(const GripFrame& frame, const float gripPixels)
    {
        return (std::max)(gripPixels, frame.radius + frame.border);
    }

    /**
     * The grip of the bottom right corner, and of the bottom left one too where asked, as Dear ImGui draws a window's:
     * each fills its corner inside the canvas's border, along the curve of the border's inner edge, to gripSide along
     * each side (the grip's size, WINDOW_GRIP_PIXELS or PANEL_GRIP_PIXELS), in the theme's rule and in its accent while
     * it is lit. Each is a devbench target ("grip", by its corner)
     * of the square a press takes it in, at least the grip. Drawn in the canvas's ImGui window, after its content.
     */
    void drawGrips(const GripFrame& frame, const bool leftGrip, const float gripPixels, const float hitPixels, const WindowGesture lit)
    {
        const auto& colors = controls::get().colors();
        const float border = frame.border;
        const float radius = frame.radius;
        const float leg = gripSide(frame, gripPixels);
        const float left = frame.origin.x;
        const float right = frame.origin.x + frame.size.x;
        const float bottom = frame.origin.y + frame.size.y;
        const float hit = (std::max)(hitPixels, leg);
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        drawList->PushClipRect(ImVec2(left, frame.origin.y), ImVec2(right, bottom), false);

        if (leftGrip) {
            drawList->PathLineTo(ImVec2(left + leg, bottom - border));
            if (radius > border) {
                drawList->PathArcTo(ImVec2(left + radius, bottom - radius), radius - border, QUARTER_TURN, QUARTER_TURN * 2.0f);
            } else {
                drawList->PathLineTo(ImVec2(left + border, bottom - border));
            }
            drawList->PathLineTo(ImVec2(left + border, bottom - leg));
            drawList->PathFillConvex(lit == WindowGesture::ResizeLeft ? colors.accent : colors.rule);
            controls::targets().add(controls::target::GRIP, "bottomLeft", ImRect(left, bottom - hit, left + hit, bottom));
        }

        drawList->PathLineTo(ImVec2(right - border, bottom - leg));
        if (radius > border) {
            drawList->PathArcTo(ImVec2(right - radius, bottom - radius), radius - border, 0.0f, QUARTER_TURN);
        } else {
            drawList->PathLineTo(ImVec2(right - border, bottom - border));
        }
        drawList->PathLineTo(ImVec2(right - leg, bottom - border));
        drawList->PathFillConvex(lit == WindowGesture::ResizeRight ? colors.accent : colors.rule);
        controls::targets().add(controls::target::GRIP, "bottomRight", ImRect(right - hit, bottom - hit, right, bottom));

        drawList->PopClipRect();
    }
}
