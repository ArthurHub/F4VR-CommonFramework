#pragma once

#include <functional>

#include "core/imgui/ImGuiCanvas.h"

// VR only: the drag of a canvas's bottom right corner with the trigger, which UIImGuiPanel::setCornerResize asks for.
namespace f4cf::imgui::internal
{
    /**
     * What a canvas's corner drag may do and whom it tells, in the canvas's layout pixels.
     */
    struct CornerResize
    {
        CanvasSize minSize;
        CanvasSize maxSize;

        // each frame the drag changes the size, from the size it had to the new one, in the ImGui frame
        std::function<void(const CanvasSize& from, const CanvasSize& to)> resizing;

        // the trigger let go, with the size the drag left
        std::function<void(const CanvasSize& size)> resized;

        // whether a drag may start now, checked as the trigger is pulled; none is always
        std::function<bool()> allowed;
    };

    void setCornerResize(const Canvas& canvas, CornerResize resize);
    void forgetCornerResize(const Canvas* canvas);
}
