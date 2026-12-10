#include <catch2/catch_test_macros.hpp>

#include "core/common/CommonUtils.h"
#include "core/imgui/ThemeProbe.h"
#include "vr/imgui/ImGuiKeyboard.h"
#include "vr/imgui/ImGuiThemeVR.h"
#include "vr/vrui/UIPanelStyle.h"

using namespace f4cf;
using namespace f4cf::imgui;
using f4cf::imgui::test::probeTheme;
using f4cf::imgui::test::sameColor;

namespace
{
    /**
     * Whether two panel styles are the same look: their colors by their bytes, their sizes within fEqual.
     */
    bool samePanelStyle(const vrui::UIPanelStyle& left, const vrui::UIPanelStyle& right)
    {
        return sameColor(left.color, right.color) && sameColor(left.background, right.background) && sameColor(left.borderColor, right.borderColor) &&
               common::fEqual(left.borderThicknessUnits, right.borderThicknessUnits) && common::fEqual(left.cornerRadiusUnits, right.cornerRadiusUnits) &&
               common::fEqual(left.padding.top, right.padding.top) && common::fEqual(left.padding.right, right.padding.right) &&
               common::fEqual(left.padding.bottom, right.padding.bottom) && common::fEqual(left.padding.left, right.padding.left);
    }

    /**
     * Whether two keyboard styles are the same: their colors by their bytes, their sizes within fEqual.
     */
    bool sameKeyboardStyle(const KeyboardStyle& left, const KeyboardStyle& right)
    {
        return common::fEqual(left.widthShare, right.widthShare) && common::fEqual(left.tiltDegrees, right.tiltDegrees) && sameColor(left.background, right.background) &&
               sameColor(left.border, right.border) && sameColor(left.key, right.key) && sameColor(left.keyHovered, right.keyHovered) && sameColor(left.text, right.text) &&
               sameColor(left.functionKey, right.functionKey) && sameColor(left.functionKeyHovered, right.functionKeyHovered) && sameColor(left.accent, right.accent) &&
               sameColor(left.accentText, right.accentText) && sameColor(left.field, right.field) && sameColor(left.selection, right.selection) &&
               common::fEqual(left.disabledOpacity, right.disabledOpacity);
    }
}

TEST_CASE("ThemeVR: the default theme is in the house colors of a vrui panel, with a heavier glass and edge")
{
    const Theme theme;
    const auto style = panelStyle(theme);
    const auto& house = vrui::F4CF_PANEL_STYLE;
    CHECK(sameColor(theme.accent, house.color));
    CHECK(sameColor(style.borderColor, house.borderColor));
    CHECK(sameColor(render::Color{ style.background.r, style.background.g, style.background.b, house.background.a }, house.background));
    CHECK(style.background.a > house.background.a);
    CHECK(style.borderThicknessUnits > house.borderThicknessUnits);
    CHECK(style.cornerRadiusUnits > house.cornerRadiusUnits);
}

TEST_CASE("ThemeVR: the default keyboard is the default theme's")
{
    CHECK(sameKeyboardStyle(keyboardStyle(Theme{}, KeyboardStyle{}), KeyboardStyle{}));
}

TEST_CASE("ThemeVR: a panel's style has the theme's colors and sizes")
{
    const auto theme = probeTheme();
    const auto style = panelStyle(theme);
    CHECK(sameColor(style.color, theme.accent));
    CHECK(sameColor(style.background, theme.glass));
    CHECK(sameColor(style.borderColor, theme.accent));
    CHECK(common::fEqual(style.borderThicknessUnits, theme.panelBorderUnits));
    CHECK(common::fEqual(style.cornerRadiusUnits, theme.panelCornerUnits));
    CHECK(samePanelStyle(style,
        { .color = theme.accent,
            .background = theme.glass,
            .borderColor = theme.accent,
            .borderThicknessUnits = theme.panelBorderUnits,
            .cornerRadiusUnits = theme.panelCornerUnits,
            .padding = vrui::UIPadding::all(theme.panelPaddingUnits) }));
}

TEST_CASE("ThemeVR: a keyboard style takes the theme's colors and keeps the rest")
{
    const auto theme = probeTheme();
    KeyboardStyle base;
    base.widthShare = 0.5f;
    base.tiltDegrees = 30.0f;
    base.key = render::Color::rgba(1, 2, 3);
    base.text = render::Color::rgba(4, 5, 6);
    base.disabledOpacity = 0.9f;
    const auto style = keyboardStyle(theme, base);

    CHECK(sameColor(style.background, theme.glass));
    CHECK(sameColor(style.border, theme.accent));
    CHECK(sameColor(style.accent, theme.accent));
    CHECK(sameColor(style.accentText, theme.onAccent));
    CHECK(sameColor(style.selection, render::Color::rgba(201, 1, 2, 90)));
    CHECK(common::fEqual(style.disabledOpacity, theme.disabledOpacity));

    auto expected = base;
    expected.background = style.background;
    expected.border = style.border;
    expected.accent = style.accent;
    expected.accentText = style.accentText;
    expected.selection = style.selection;
    expected.disabledOpacity = style.disabledOpacity;
    CHECK(sameKeyboardStyle(style, expected));
}
