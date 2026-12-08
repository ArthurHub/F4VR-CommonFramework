#include "CanvasGripLogic.h"

namespace f4cf::imgui::internal
{
    /**
     * The grip at a point of a canvas, in its pixels from its top left: the square of the grip's size at its bottom left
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
}
