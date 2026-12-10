#include "PanelResizeLogic.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace f4cf::imgui::internal
{
    namespace
    {
        /**
         * The radius a panel of this width is curved at, as CurvedQuad takes it: at least the width over pi, so it is at
         * most half a cylinder. 0 for a flat panel.
         */
        float effectiveRadius(const float width, const float curveRadius)
        {
            return curveRadius > 0.0f ? (std::max)(curveRadius, width / std::numbers::pi_v<float>) : 0.0f;
        }

        /**
         * The top left corner of a panel in its own frame, from its middle, and the angle its left edge is at around the
         * curve's axis, which is also how far its right there is turned from the panel's.
         */
        struct TopLeft
        {
            float x = 0.0f;
            float y = 0.0f;
            float z = 0.0f;
            float angle = 0.0f;
        };

        TopLeft topLeftOf(const PanelSize& size, const float curveRadius)
        {
            const float radius = effectiveRadius(size.width, curveRadius);
            if (radius <= 0.0f) {
                return { .x = -size.width * 0.5f, .z = size.height * 0.5f };
            }
            // the axis is in front of the middle, at -radius on y, and the left edge half the width along the curve from it
            const float angle = -size.width * 0.5f / radius;
            return { .x = radius * std::sin(angle), .y = radius * std::cos(angle) - radius, .z = size.height * 0.5f, .angle = angle };
        }
    }

    /**
     * The size a drag of the bottom right corner makes of the one it started on, by how far the pointer went since, in
     * the same units: the width with the x, the height with the y, each kept between its least and its most.
     */
    PanelSize dragCorner(const PanelSize& start, const float dx, const float dy, const PanelSize& minSize, const PanelSize& maxSize)
    {
        return { .width = std::clamp(start.width + dx, minSize.width, (std::max)(minSize.width, maxSize.width)),
            .height = std::clamp(start.height + dy, minSize.height, (std::max)(minSize.height, maxSize.height)) };
    }

    /**
     * How a panel's middle moves as it is resized, so its top left corner stays where it is, and on a curved panel its
     * left edge faces the same way: the height grows down, and the width to the right, along the curve. The curve's
     * radius is the one the panel is given, 0 for a flat panel, in the units of its size.
     */
    PanelShift cornerResizeShift(const PanelSize& from, const PanelSize& to, const float curveRadius)
    {
        const TopLeft before = topLeftOf(from, curveRadius);
        const TopLeft after = topLeftOf(to, curveRadius);

        // turned so the left edge faces as it did, then moved so the corner is where it was
        const float turn = after.angle - before.angle;
        const float cos = std::cos(turn);
        const float sin = std::sin(turn);
        return { .x = before.x - (after.x * cos - after.y * sin), .y = before.y - (after.x * sin + after.y * cos), .z = before.z - after.z, .turn = turn };
    }
}
