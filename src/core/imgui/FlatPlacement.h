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
     * center from the screen's left and top edges. And its text size, 1 for the layout 1:1 on a screen
     * FLAT_TEXT_REFERENCE_SCREEN_HEIGHT pixels high.
     */
    struct FlatPanelShares
    {
        float width = 0.7f;
        float height = 0.75f;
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

    // The text size 1 draws a panel's layout 1:1 on a screen this many pixels high, larger on a higher one, whatever the
    // panel's layout in VR: a flat panel's text is its text size's alone.
    inline constexpr float FLAT_TEXT_REFERENCE_SCREEN_HEIGHT = 1080.0f;

    // the badge's room from the screen's top and right edges, as a share of the screen's height
    inline constexpr float FLAT_BADGE_MARGIN_SHARE = 0.03f;

    float flatPanelScale(int screenHeight, float textSize);
    FlatPanelWindow flatPanelWindow(int screenWidth, int screenHeight, const FlatPanelShares& shares);
    FlatPanelShares flatPanelShares(int screenWidth, int screenHeight, float left, float top, float width, float height);
    FlatPlacement flatBadgePlacement(int screenWidth, int screenHeight, float badgeWidth, float scale);
}
