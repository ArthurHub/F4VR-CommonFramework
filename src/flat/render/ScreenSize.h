#pragma once

namespace f4cf::render
{
    /**
     * A width and height in screen pixels.
     */
    struct ScreenSize
    {
        int width = 0;
        int height = 0;
    };

    /**
     * Flat: the size of the screen the game's UI pass draws, in pixels, which a canvas's placement is in (any thread).
     * Zero before the game's window exists.
     */
    ScreenSize screenSize();
}
