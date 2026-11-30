#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include <nlohmann/json.hpp>

#include "ThemeProbe.h"
#include "core/common/CommonUtils.h"
#include "core/imgui/ImGuiSettings.h"
#include "core/imgui/ImGuiTheme.h"

using namespace f4cf;
using namespace f4cf::imgui;
using f4cf::imgui::test::probeTheme;

namespace
{
    using f4cf::imgui::test::sameColor;

    bool sameColor(const ImVec4& left, const render::Color& right)
    {
        return sameColor(render::Color{ left.x, left.y, left.z, left.w }, right);
    }

    bool sameColor(const ImVec4& left, const ImVec4& right)
    {
        return common::fEqual(left.x, right.x) && common::fEqual(left.y, right.y) && common::fEqual(left.z, right.z) && common::fEqual(left.w, right.w);
    }

    bool samePair(const ImVec2& value, const float x, const float y)
    {
        return common::fEqual(value.x, x) && common::fEqual(value.y, y);
    }

    /**
     * Whether two themes are the same field by field: their colors by their bytes, their numbers within fEqual.
     */
    bool sameTheme(const Theme& left, const Theme& right)
    {
        for (const auto& field : themeFields()) {
            const bool same = field.color ? sameColor(left.*field.color, right.*field.color) : common::fEqual(left.*field.number, right.*field.number);
            if (!same) {
                UNSCOPED_INFO("differs in " << field.name);
                return false;
            }
        }
        return true;
    }
}

TEST_CASE("Theme: ImGui's style has the theme's sizes")
{
    const auto theme = probeTheme();
    ImGuiStyle style;
    theme.applyTo(style);

    CHECK(common::fEqual(style.FontSizeBase, theme.bodyFontSize));
    CHECK(samePair(style.WindowPadding, theme.space4, theme.space4));
    CHECK(samePair(style.FramePadding, theme.space4, theme.space3));
    CHECK(samePair(style.ItemSpacing, theme.space3, theme.space2));
    CHECK(samePair(style.ItemInnerSpacing, theme.space2, theme.space2));
    CHECK(samePair(style.TouchExtraPadding, theme.space1, theme.space1));
    CHECK(samePair(style.SeparatorTextPadding, theme.space2, theme.space2));
    CHECK(samePair(style.SeparatorTextAlign, 0.0f, 0.5f));
    CHECK(samePair(style.SelectableTextAlign, 0.0f, 0.5f));
    CHECK(common::fEqual(style.IndentSpacing, theme.space8));
    CHECK(common::fEqual(style.ScrollbarSize, theme.scrollbarSize));
    CHECK(common::fEqual(style.GrabMinSize, theme.grabWidth));
    CHECK(common::fEqual(style.FrameBorderSize, theme.frameBorderSize));
    CHECK(common::fEqual(style.PopupBorderSize, theme.frameBorderSize));
    CHECK(common::fEqual(style.WindowBorderSize, theme.frameBorderSize));
    CHECK(common::fEqual(style.SeparatorTextBorderSize, theme.frameBorderSize));
    CHECK(common::fEqual(style.ChildBorderSize, 0.0f));
    CHECK(common::fEqual(style.FrameRounding, theme.frameRounding));
    CHECK(common::fEqual(style.ScrollbarRounding, theme.frameRounding));
    CHECK(common::fEqual(style.WindowRounding, theme.popupRounding));
    CHECK(common::fEqual(style.ChildRounding, theme.popupRounding));
    CHECK(common::fEqual(style.PopupRounding, theme.popupRounding));
    CHECK(common::fEqual(style.GrabRounding, theme.grabRounding));
    CHECK(common::fEqual(style.DisabledAlpha, theme.disabledOpacity));
}

TEST_CASE("Theme: ImGui's colors are the theme's, and the rest as StyleColorsDark leaves them")
{
    const auto theme = probeTheme();
    const render::Color none{ 0.0f, 0.0f, 0.0f, 0.0f };
    const std::vector<std::pair<ImGuiCol, render::Color>> table{
        { ImGuiCol_Text, theme.accent },
        { ImGuiCol_TextDisabled, theme.muted },
        { ImGuiCol_WindowBg, none },
        { ImGuiCol_ChildBg, none },
        { ImGuiCol_BorderShadow, none },
        { ImGuiCol_Button, none },
        { ImGuiCol_PopupBg, theme.popup },
        { ImGuiCol_Border, theme.frameBorder },
        { ImGuiCol_FrameBg, theme.track },
        { ImGuiCol_ScrollbarBg, theme.track },
        { ImGuiCol_FrameBgHovered, theme.hover },
        { ImGuiCol_ButtonHovered, theme.hover },
        { ImGuiCol_HeaderHovered, theme.hover },
        { ImGuiCol_FrameBgActive, theme.pressed },
        { ImGuiCol_ButtonActive, theme.pressed },
        { ImGuiCol_HeaderActive, theme.pressed },
        { ImGuiCol_TextSelectedBg, theme.pressed },
        { ImGuiCol_Header, theme.accent },
        { ImGuiCol_CheckMark, theme.onAccent },
        { ImGuiCol_SliderGrab, theme.accent },
        { ImGuiCol_ScrollbarGrabHovered, theme.accent },
        { ImGuiCol_NavCursor, theme.accent },
        { ImGuiCol_InputTextCursor, theme.accent },
        { ImGuiCol_SliderGrabActive, theme.glow },
        { ImGuiCol_ScrollbarGrabActive, theme.glow },
        { ImGuiCol_ScrollbarGrab, theme.frameBorder },
        { ImGuiCol_Separator, theme.rule },
        { ImGuiCol_ModalWindowDimBg, theme.scrim },
    };

    ImGuiStyle dark;
    ImGui::StyleColorsDark(&dark);
    auto style = dark;
    theme.applyTo(style);

    std::set<int> inTable;
    for (const auto& [col, color] : table) {
        INFO(ImGui::GetStyleColorName(col));
        CHECK(sameColor(style.Colors[col], color));
        inTable.insert(col);
    }
    for (int col = 0; col < ImGuiCol_COUNT; ++col) {
        if (!inTable.contains(col)) {
            INFO(ImGui::GetStyleColorName(col));
            CHECK(sameColor(style.Colors[col], dark.Colors[col]));
        }
    }
    CHECK(samePair(style.CellPadding, dark.CellPadding.x, dark.CellPadding.y));
    CHECK(common::fEqual(style.TabRounding, dark.TabRounding));
}

TEST_CASE("Theme: as JSON, every field of the table in its shape")
{
    const auto theme = probeTheme();
    const auto json = themeJson(theme);
    CHECK(json.size() == themeFields().size());
    for (const auto& field : themeFields()) {
        const std::string name(field.name);
        INFO(name);
        REQUIRE(json.contains(name));
        if (field.color) {
            CHECK(json[name] == nlohmann::json((theme.*field.color).bytes()));
        } else {
            REQUIRE(json[name].is_number());
            CHECK(common::fEqual(json[name].get<float>(), theme.*field.number));
        }
    }
    // a number is the shortest text of its float
    CHECK(themeJson(Theme{})["panelBorderUnits"].dump() == "0.05");
}

TEST_CASE("Theme: a theme's JSON set on another theme gives that theme")
{
    const auto theme = probeTheme();
    const auto set = themeWithFields(Theme{}, themeJson(theme));
    REQUIRE(set.has_value());
    CHECK(sameTheme(*set, theme));
}

TEST_CASE("Theme: setting fields changes those fields and no other")
{
    const auto base = probeTheme();
    const auto set = themeWithFields(base, { { "accent", { 255, 180, 60, 128 } }, { "space2", 6 }, { "panelCornerUnits", 0.3 } });
    REQUIRE(set.has_value());
    CHECK(sameColor(set->accent, render::Color::rgba(255, 180, 60, 128)));
    CHECK(common::fEqual(set->space2, 6.0f));
    CHECK(common::fEqual(set->panelCornerUnits, 0.3f));

    auto expected = base;
    expected.accent = set->accent;
    expected.space2 = set->space2;
    expected.panelCornerUnits = set->panelCornerUnits;
    CHECK(sameTheme(*set, expected));
}

TEST_CASE("Theme: an unknown field or a value of the wrong shape sets nothing and is named")
{
    const std::vector<std::pair<nlohmann::json, std::string>> wrong{
        { { { "accent", { 1, 2, 3, 4 } }, { "nope", 1 } }, "'nope'" },
        { { { "accent", { 1, 2, 3 } } }, "'accent'" },
        { { { "accent", { 1, 2, 3, 256 } } }, "'accent'" },
        { { { "accent", { 1, 2, -1, 4 } } }, "'accent'" },
        { { { "accent", { 1, 2, 3.5, 4 } } }, "'accent'" },
        { { { "accent", "#ffffff" } }, "'accent'" },
        { { { "space2", "6" } }, "'space2'" },
        { { { "space2", true } }, "'space2'" },
        { { { "space2", nlohmann::json::array({ 6 }) } }, "'space2'" },
        { { { "space2", 6 }, { "glass", 3 } }, "'glass'" },
        { { { "space2", -1 } }, "'space2'" },
        { { { "space2", 1e39 } }, "'space2'" },
        { { { "controlHeight", 0 } }, "'controlHeight'" },
        { { { "bodyFontSize", 0.5 } }, "'bodyFontSize'" },
        { { { "disabledOpacity", 1.5 } }, "'disabledOpacity'" },
        { nlohmann::json::object(), "object" },
        { nlohmann::json::array({ 1 }), "object" },
    };
    for (const auto& [fields, named] : wrong) {
        INFO(fields.dump());
        const auto set = themeWithFields(Theme{}, fields);
        REQUIRE_FALSE(set.has_value());
        CHECK(set.error().find(named) != std::string::npos);
    }
}

TEST_CASE("Theme: a number at the edge of its field's range is set")
{
    const auto set = themeWithFields(Theme{}, { { "frameRounding", 0 }, { "controlHeight", 1 }, { "disabledOpacity", 1 }, { "panelBorderUnits", 0 } });
    REQUIRE(set.has_value());
    CHECK(common::fEqual(set->frameRounding, 0.0f));
    CHECK(common::fEqual(set->controlHeight, 1.0f));
    CHECK(common::fEqual(set->disabledOpacity, 1.0f));
    CHECK(common::fEqual(set->panelBorderUnits, 0.0f));
}

TEST_CASE("Theme: the body font size is clamped")
{
    Theme theme;
    ImGuiStyle style;

    theme.bodyFontSize = 4.0f;
    theme.applyTo(style);
    CHECK(common::fEqual(style.FontSizeBase, MIN_FONT_SIZE_PIXELS));

    theme.bodyFontSize = 400.0f;
    theme.applyTo(style);
    CHECK(common::fEqual(style.FontSizeBase, MAX_FONT_SIZE_PIXELS));
}

TEST_CASE("Theme: a scaled theme has every size times the factor, its fonts at whole pixels")
{
    Theme theme;
    const auto big = scaled(theme, 1.5f);

    CHECK(common::fEqual(big.controlHeight, 72.0f));
    CHECK(common::fEqual(big.frameBorderSize, 3.0f));
    CHECK(common::fEqual(big.space2, 12.0f));
    CHECK(common::fEqual(big.panelBorderUnits, 0.075f));
    // 26 x 1.5 = 39, 21 x 1.5 = 31.5, 18 x 1.5 = 27
    CHECK(common::fEqual(big.titleFontSize, 39.0f));
    CHECK(common::fEqual(big.bodyFontSize, 32.0f));
    CHECK(common::fEqual(big.detailFontSize, 27.0f));
}

TEST_CASE("Theme: a scaled theme keeps its colors and its disabled opacity")
{
    const auto theme = probeTheme();
    const auto half = scaled(theme, 0.5f);

    for (const auto& field : themeFields()) {
        if (field.color) {
            CHECK(sameColor(half.*field.color, theme.*field.color));
        }
    }
    CHECK(common::fEqual(half.disabledOpacity, theme.disabledOpacity));
}

TEST_CASE("Theme: a theme scaled by 1 is the same theme, and no size goes under its field's least")
{
    const auto theme = probeTheme();
    CHECK(sameTheme(scaled(theme, 1.0f), theme));

    const auto tiny = scaled(theme, 0.001f);
    CHECK(common::fEqual(tiny.controlHeight, 1.0f));
    CHECK(common::fEqual(tiny.bodyFontSize, 1.0f));
}
