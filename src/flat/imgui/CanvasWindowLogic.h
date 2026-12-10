#pragma once

#include "ImGuiCursorLogic.h"
#include "core/imgui/CanvasGripLogic.h"

// The game-free part of a canvas that is a window on flat, kept here so it is tested without the game.
namespace f4cf::imgui::internal
{
    ScreenRect dragWindow(const ScreenRect& start, WindowGesture gesture, float dx, float dy, float minWidth, float minHeight);
    ScreenRect keepWindowOnScreen(const ScreenRect& rect, float screenWidth, float screenHeight, float minWidth, float minHeight);
}
