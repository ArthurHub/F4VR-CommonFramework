#include "CanvasWindowLogic.h"

#include <algorithm>

namespace f4cf::imgui::internal
{
    /**
     * The grip at a point of a window, in its pixels from its top left: the square of the grip's size at its bottom left
     * or bottom right corner, or none.
     */
    WindowGesture gripAt(const float x, const float y, const float width, const float height, const float gripSize)
    {
        if (y < height - gripSize || y >= height || x < 0.0f || x >= width) {
            return WindowGesture::None;
        }
        if (x < gripSize) {
            return WindowGesture::ResizeLeft;
        }
        if (x >= width - gripSize) {
            return WindowGesture::ResizeRight;
        }
        return WindowGesture::None;
    }

    /**
     * The window a drag makes of the one it started on, by how far the cursor went since: moved, or resized by a bottom
     * grip down to the least size. A left grip keeps the right edge where it was, so the window stops at its least width
     * with that edge in place.
     */
    ScreenRect dragWindow(const ScreenRect& start, const WindowGesture gesture, const float dx, const float dy, const float minWidth, const float minHeight)
    {
        ScreenRect rect = start;
        switch (gesture) {
        case WindowGesture::Move:
            rect.left += dx;
            rect.top += dy;
            break;
        case WindowGesture::ResizeRight:
            rect.width = (std::max)(start.width + dx, minWidth);
            rect.height = (std::max)(start.height + dy, minHeight);
            break;
        case WindowGesture::ResizeLeft:
            rect.width = (std::max)(start.width - dx, minWidth);
            rect.left = start.left + start.width - rect.width;
            rect.height = (std::max)(start.height + dy, minHeight);
            break;
        case WindowGesture::None:
            break;
        }
        return rect;
    }

    /**
     * The window as it is drawn: at least its least size, at most the screen, and wholly on the screen, moved in from an
     * edge it is past. A screen smaller than the least size holds the window to the screen.
     */
    ScreenRect keepWindowOnScreen(const ScreenRect& rect, const float screenWidth, const float screenHeight, const float minWidth, const float minHeight)
    {
        ScreenRect kept = rect;
        kept.width = (std::min)((std::max)(rect.width, minWidth), screenWidth);
        kept.height = (std::min)((std::max)(rect.height, minHeight), screenHeight);
        kept.left = std::clamp(rect.left, 0.0f, screenWidth - kept.width);
        kept.top = std::clamp(rect.top, 0.0f, screenHeight - kept.height);
        return kept;
    }
}
