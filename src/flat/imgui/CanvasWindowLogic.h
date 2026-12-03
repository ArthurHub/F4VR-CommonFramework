#pragma once

#include "ImGuiCursorLogic.h"

// The game-free part of a canvas that is a window on flat, kept here so it is tested without the game.
namespace f4cf::imgui::internal
{
    /**
     * What a press on a window canvas does while its button is held: move the window, or resize it by the grip of its
     * bottom left or bottom right corner.
     */
    enum class WindowGesture
    {
        None,
        Move,
        ResizeLeft,
        ResizeRight,
    };

    WindowGesture gripAt(float x, float y, float width, float height, float gripSize);
    ScreenRect dragWindow(const ScreenRect& start, WindowGesture gesture, float dx, float dy, float minWidth, float minHeight);
    ScreenRect keepWindowOnScreen(const ScreenRect& rect, float screenWidth, float screenHeight, float minWidth, float minHeight);
}
