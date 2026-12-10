#pragma once

// The game-free part of resizing a panel in the world by its bottom right corner, kept here so it is tested without the
// game.
namespace f4cf::imgui::internal
{
    /**
     * A panel's size, in any unit both sides share.
     */
    struct PanelSize
    {
        float width = 0.0f;
        float height = 0.0f;
    };

    /**
     * How a panel's middle moves as it is resized: by an offset and a turn around its height, both in the panel's own
     * frame before the resize (+x right, +y away from its front, +z up), the offset in the units of its size. The turn
     * takes +x toward +y, in radians.
     */
    struct PanelShift
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float turn = 0.0f;
    };

    PanelSize dragCorner(const PanelSize& start, float dx, float dy, const PanelSize& minSize, const PanelSize& maxSize);
    PanelShift cornerResizeShift(const PanelSize& from, const PanelSize& to, float curveRadius);
}
