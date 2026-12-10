#pragma once

// Flat only: how a gamepad works the canvases that take the input.
namespace f4cf::imgui
{
    /**
     * How fast a gamepad's sticks move the cursor and scroll, each at a full push. The right stick moves the cursor, as
     * the mouse; the left one scrolls what the cursor is on. A and RT are the left button, X the right one.
     */
    struct GamepadCursor
    {
        // how far the cursor moves, in the screen's heights a second. 0 for none.
        float cursorSpeed = 0.8f;

        // how fast it scrolls, in lines of text a second. 0 for no scrolling.
        float scrollSpeed = 50.0f;
    };

    void setGamepadCursor(const GamepadCursor& gamepad);
}
