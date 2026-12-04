#pragma once

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace f4cf::imgui
{
    /**
     * Where a canvas is drawn on the flat screen: its top-left corner in the screen's pixels, and the scale it is drawn
     * at, from its layout pixels to the screen's.
     */
    struct FlatPlacement
    {
        float left = 0.0f;
        float top = 0.0f;
        float scale = 1.0f;
    };

    /**
     * A panel's window as a mod's config keeps it on flat, each a share of the screen: its width and height, and its
     * center from the screen's left and top edges. And its text size, 1 for the size the panel lays out at in VR.
     */
    struct FlatPanelShares
    {
        float width = 0.7f;
        float height = 0.667f;
        float centerX = 0.5f;
        float centerY = 0.5f;
        float textSize = 1.0f;
    };

    /**
     * A panel's window on the flat screen, in its pixels, and the scale its layout is drawn at.
     */
    struct FlatPanelWindow
    {
        float left = 0.0f;
        float top = 0.0f;
        float width = 0.0f;
        float height = 0.0f;
        float scale = 1.0f;
    };

    // The text size 1 is a panel's text at its layout's height drawn at this share of the screen's height: the share a
    // panel takes as it keeps VR's proportions.
    inline constexpr float FLAT_TEXT_REFERENCE_SHARE = 0.667f;

    // the badge's room from the screen's top and right edges, as a share of the screen's height
    inline constexpr float FLAT_BADGE_MARGIN_SHARE = 0.03f;

    float flatPanelScale(int screenHeight, float textSize, float layoutHeight);
    FlatPanelWindow flatPanelWindow(int screenWidth, int screenHeight, const FlatPanelShares& shares, float layoutHeight);
    FlatPanelShares flatPanelShares(int screenWidth, int screenHeight, float left, float top, float width, float height);
    FlatPlacement flatBadgePlacement(int screenWidth, int screenHeight, float badgeWidth, float scale);
}
