#pragma once

// The game-free part of a canvas's corner grips, which flat's window and VR's panel share, kept here so it is tested
// without the game.
namespace f4cf::imgui::internal
{
    /**
     * What a press on a canvas does while its button is held: move it (a flat window), or resize it by the grip of its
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
}
