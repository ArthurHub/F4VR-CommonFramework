#pragma once

#include "core/imgui/ImGuiTheme.h"
#include "core/render/Color.h"

// A theme the theme's tests read fields of, on both runtimes' tests.
namespace f4cf::imgui::test
{
    inline bool sameColor(const render::Color& left, const render::Color& right)
    {
        return left.bytes() == right.bytes();
    }

    /**
     * A theme whose every color and size is unlike its default and unlike the others, so a field read from the
     * wrong one shows.
     */
    inline Theme probeTheme()
    {
        Theme theme;
        theme.accent = render::Color::rgba(201, 1, 2);
        theme.muted = render::Color::rgba(202, 3, 4);
        theme.track = render::Color::rgba(203, 5, 6, 30);
        theme.hover = render::Color::rgba(204, 7, 8, 40);
        theme.pressed = render::Color::rgba(205, 9, 10, 50);
        theme.glow = render::Color::rgba(206, 11, 12);
        theme.rule = render::Color::rgba(207, 13, 14, 100);
        theme.frameBorder = render::Color::rgba(208, 15, 16, 150);
        theme.onAccent = render::Color::rgba(209, 17, 18);
        theme.popup = render::Color::rgba(210, 19, 20, 240);
        theme.scrim = render::Color::rgba(211, 21, 22, 130);
        theme.glass = render::Color::rgba(212, 23, 24, 200);
        theme.bodyFontSize = 23.0f;
        theme.frameRounding = 3.0f;
        theme.frameBorderSize = 1.5f;
        theme.popupRounding = 9.0f;
        theme.scrollbarSize = 14.0f;
        theme.grabWidth = 19.0f;
        theme.grabRounding = 2.5f;
        theme.disabledOpacity = 0.35f;
        theme.space1 = 5.0f;
        theme.space2 = 9.0f;
        theme.space3 = 13.0f;
        theme.space4 = 17.0f;
        theme.space8 = 33.0f;
        theme.panelBorderUnits = 0.07f;
        theme.panelCornerUnits = 0.4f;
        theme.panelPaddingUnits = 0.25f;
        return theme;
    }
}
