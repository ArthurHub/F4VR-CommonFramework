#include "FlatPlacement.h"

#include <cmath>

namespace
{
    /**
     * A share as a config keeps it, to three places, so a drag writes a short number.
     */
    float roundShare(const float share)
    {
        return std::round(share * 1000.0f) / 1000.0f;
    }
}

namespace f4cf::imgui
{
    /**
     * The scale a panel's layout is drawn at on a screen of a height: the text size times the scale that draws the
     * layout's height, in its pixels, at the reference share of the screen's. It follows the screen's height alone, so
     * the window's size changes the room for the rows and not the text. A screen of no height, before the game's window
     * exists, is 1:1.
     */
    float flatPanelScale(const int screenHeight, const float textSize, const float layoutHeight)
    {
        if (screenHeight <= 0 || layoutHeight <= 0.0f) {
            return 1.0f;
        }
        return static_cast<float>(screenHeight) * FLAT_TEXT_REFERENCE_SHARE / layoutHeight * textSize;
    }

    /**
     * A panel's window on a screen from the config's shares, at its scale for a layout's height. It is not kept on the
     * screen or at its least size here: the framework's window does that as it draws it.
     */
    FlatPanelWindow flatPanelWindow(const int screenWidth, const int screenHeight, const FlatPanelShares& shares, const float layoutHeight)
    {
        const auto width = static_cast<float>(screenWidth);
        const auto height = static_cast<float>(screenHeight);
        const float windowWidth = shares.width * width;
        const float windowHeight = shares.height * height;
        return { .left = shares.centerX * width - windowWidth * 0.5f,
            .top = shares.centerY * height - windowHeight * 0.5f,
            .width = windowWidth,
            .height = windowHeight,
            .scale = flatPanelScale(screenHeight, shares.textSize, layoutHeight) };
    }

    /**
     * The config's shares of a window on a screen, as a drag left it, to three places; the text size is the default's,
     * as a drag does not change it. A screen of no size gives the defaults.
     */
    FlatPanelShares flatPanelShares(const int screenWidth, const int screenHeight, const float left, const float top, const float width, const float height)
    {
        if (screenWidth <= 0 || screenHeight <= 0) {
            return {};
        }
        const auto screenW = static_cast<float>(screenWidth);
        const auto screenH = static_cast<float>(screenHeight);
        return { .width = roundShare(width / screenW),
            .height = roundShare(height / screenH),
            .centerX = roundShare((left + width * 0.5f) / screenW),
            .centerY = roundShare((top + height * 0.5f) / screenH) };
    }

    /**
     * The badge of a minimized panel on the flat screen: at its top right, where the HUD has nothing, at the panel's
     * scale, FLAT_BADGE_MARGIN_SHARE of the screen's height from its top and right edges.
     */
    FlatPlacement flatBadgePlacement(const int screenWidth, const int screenHeight, const float badgeWidth, const float scale)
    {
        const float margin = static_cast<float>(screenHeight) * FLAT_BADGE_MARGIN_SHARE;
        return { .left = static_cast<float>(screenWidth) - margin - badgeWidth * scale, .top = margin, .scale = scale };
    }
}
