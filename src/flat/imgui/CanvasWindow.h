#pragma once

#include <functional>

#include "core/imgui/ImGuiCanvas.h"

// Flat only: a canvas the player moves and resizes with the mouse, as a window.
namespace f4cf::imgui
{
    // the grip of a window's bottom corner in layout pixels: how far it reaches along each side from the corner, and the
    // square a press takes it in
    inline constexpr float WINDOW_GRIP_PIXELS = 32.0f;
    inline constexpr float WINDOW_GRIP_HIT_PIXELS = 32.0f;

    /**
     * A rectangle of the flat screen, in its pixels from its top left.
     */
    struct CanvasRect
    {
        float left = 0.0f;
        float top = 0.0f;
        float width = 0.0f;
        float height = 0.0f;
    };

    /**
     * What makes an interactive flat canvas a window (setWindow).
     */
    struct CanvasWindow
    {
        // the least size of its layout, in layout pixels: a resize stops there
        CanvasSize minSize;

        // Called on the game thread as the drag's button is let go, at the start of the next frame, with the rectangle the
        // canvas was drawn at. The mod keeps it: the drag holds the canvas only while it lasts.
        std::function<void(const CanvasRect&)> onChanged;

        // whether a drag may start now, checked as the button goes down; none is always
        std::function<bool()> dragsAllowed;
    };

    void setWindow(const Canvas& canvas, CanvasWindow window);

    namespace internal
    {
        // Internal: the input source lets go of a canvas that is removed.
        void forgetWindow(const Canvas* canvas);
    }
}
