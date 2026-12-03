#include "ImGuiCursorLogic.h"

#include <algorithm>
#include <cmath>

namespace f4cf::imgui::internal
{
    namespace
    {
        // how far from its center a stick is pushed before it moves anything, of a full push
        constexpr float STICK_DEAD_ZONE = 0.15f;

        // the lines of text a step of ImGui's wheel scrolls
        constexpr float LINES_PER_WHEEL_STEP = 5.0f;

        /**
         * How far a push of the given length is past the dead zone, from 0 at its edge to 1 at a full push, so a move
         * starts slow instead of at a jump. A NaN is no push.
         */
        float pastDeadZone(const float length)
        {
            const float past = length - STICK_DEAD_ZONE;
            if (!(past > 0.0f)) {
                return 0.0f;
            }
            return std::min(past / (1.0f - STICK_DEAD_ZONE), 1.0f);
        }
    }

    /**
     * The canvas under the cursor at the given screen pixel: of canvases that overlap there, the last one, which is drawn
     * over the others. A rectangle holds its left and top edges and not its right and bottom ones, so two canvases side by
     * side never share a pixel.
     */
    std::optional<CursorHit> canvasUnderCursor(const std::span<const ScreenRect> canvases, const float x, const float y)
    {
        for (std::size_t i = canvases.size(); i-- > 0;) {
            const auto& rect = canvases[i];
            if (x >= rect.left && y >= rect.top && x < rect.left + rect.width && y < rect.top + rect.height) {
                return CursorHit{ .index = i, .x = x - rect.left, .y = y - rect.top };
            }
        }
        return std::nullopt;
    }

    /**
     * Where a gamepad's stick moves the cursor in a frame: toward the push, up for a push up, at a speed that grows with
     * the square of the push past the dead zone, so a small push places the cursor finely, up to the given share of the
     * bounds' height a second at a full push. The stick is from -1 to 1 on each axis; the cursor stays within the bounds.
     */
    ScreenPoint cursorFromStick(const ScreenPoint cursor, const float stickX, const float stickY, const float deltaSeconds, const ScreenRect& bounds, const float screensPerSecond)
    {
        const float length = std::hypot(stickX, stickY);
        const float amount = pastDeadZone(length);
        if (!(amount > 0.0f) || !(deltaSeconds > 0.0f)) {
            return cursor;
        }
        const float step = amount * amount * screensPerSecond * bounds.height * deltaSeconds / length;
        return { .x = std::clamp(cursor.x + stickX * step, bounds.left, bounds.left + bounds.width),
            .y = std::clamp(cursor.y - stickY * step, bounds.top, bounds.top + bounds.height) };
    }

    /**
     * ImGui's mouse wheel for a frame from a gamepad's stick: a push up scrolls up, as a wheel turned away does, faster
     * the further it is pushed past the dead zone, up to the given lines a second at a full push. A push more to a side
     * scrolls nothing.
     */
    float wheelFromStick(const float stickX, const float stickY, const float deltaSeconds, const float linesPerSecond)
    {
        if (!(std::abs(stickY) >= std::abs(stickX)) || !(deltaSeconds > 0.0f)) {
            return 0.0f;
        }
        const float amount = pastDeadZone(std::abs(stickY)) * linesPerSecond / LINES_PER_WHEEL_STEP * deltaSeconds;
        return stickY < 0.0f ? -amount : amount;
    }
}
