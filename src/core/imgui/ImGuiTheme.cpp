#include "ImGuiTheme.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>

#include <nlohmann/json.hpp>

#include "ImGuiCanvas.h"
#include "ImGuiSettings.h"

namespace
{
    using namespace f4cf;

    ImVec4 vec4(const render::Color& color)
    {
        return { color.r, color.g, color.b, color.a };
    }

    using imgui::Theme;
    using imgui::ThemeField;

    constexpr ThemeField colorField(const std::string_view name, render::Color Theme::* color)
    {
        return { .name = name, .color = color };
    }

    constexpr ThemeField numberField(const std::string_view name, float Theme::* number, const float least = 0.0f, const float most = (std::numeric_limits<float>::max)())
    {
        return { .name = name, .number = number, .least = least, .most = most };
    }

    // the least height of a control and size of a font, of which ImGui cannot draw 0
    constexpr float LEAST_PIXEL = 1.0f;

    // every field of Theme, in its order
    constexpr std::array THEME_FIELDS{
        colorField("accent", &Theme::accent),
        colorField("muted", &Theme::muted),
        colorField("track", &Theme::track),
        colorField("hover", &Theme::hover),
        colorField("pressed", &Theme::pressed),
        colorField("glow", &Theme::glow),
        colorField("rule", &Theme::rule),
        colorField("frameBorder", &Theme::frameBorder),
        colorField("onAccent", &Theme::onAccent),
        colorField("warning", &Theme::warning),
        colorField("onWarning", &Theme::onWarning),
        colorField("error", &Theme::error),
        colorField("onError", &Theme::onError),
        colorField("popup", &Theme::popup),
        colorField("scrim", &Theme::scrim),
        colorField("glass", &Theme::glass),
        colorField("plate", &Theme::plate),
        colorField("important", &Theme::important),
        numberField("controlHeight", &Theme::controlHeight, LEAST_PIXEL),
        numberField("frameRounding", &Theme::frameRounding),
        numberField("frameBorderSize", &Theme::frameBorderSize),
        numberField("popupRounding", &Theme::popupRounding),
        numberField("titleFontSize", &Theme::titleFontSize, LEAST_PIXEL),
        numberField("bodyFontSize", &Theme::bodyFontSize, LEAST_PIXEL),
        numberField("detailFontSize", &Theme::detailFontSize, LEAST_PIXEL),
        numberField("scrollbarSize", &Theme::scrollbarSize),
        numberField("grabWidth", &Theme::grabWidth),
        numberField("grabRounding", &Theme::grabRounding),
        numberField("disabledOpacity", &Theme::disabledOpacity, 0.0f, 1.0f),
        numberField("space1", &Theme::space1),
        numberField("space2", &Theme::space2),
        numberField("space3", &Theme::space3),
        numberField("space4", &Theme::space4),
        numberField("space6", &Theme::space6),
        numberField("space8", &Theme::space8),
        numberField("space12", &Theme::space12),
        numberField("panelBorderUnits", &Theme::panelBorderUnits),
        numberField("panelCornerUnits", &Theme::panelCornerUnits),
        numberField("panelPaddingUnits", &Theme::panelPaddingUnits),
    };

    constexpr std::size_t sizeOfFields()
    {
        std::size_t size = 0;
        for (const auto& field : THEME_FIELDS) {
            size += field.color ? sizeof(render::Color) : sizeof(float);
        }
        return size;
    }

    // a field of Theme the table lacks stops the build here
    static_assert(sizeOfFields() == sizeof(Theme), "a field of imgui::Theme is not in THEME_FIELDS");

    /**
     * The field of the table by its name, or null.
     */
    const ThemeField* findField(const std::string_view name)
    {
        const auto it = std::ranges::find(THEME_FIELDS, name, &ThemeField::name);
        return it == THEME_FIELDS.end() ? nullptr : &*it;
    }

    /**
     * A color from its JSON, [r, g, b, a] of integers from 0 to 255, or none in another shape.
     */
    std::optional<render::Color> colorOf(const nlohmann::json& value)
    {
        if (!value.is_array() || value.size() != 4) {
            return std::nullopt;
        }
        std::array<int, 4> bytes{};
        for (std::size_t i = 0; i < bytes.size(); ++i) {
            if (!value[i].is_number_integer() || value[i].get<std::int64_t>() < 0 || value[i].get<std::int64_t>() > 255) {
                return std::nullopt;
            }
            bytes[i] = value[i].get<int>();
        }
        return render::Color::rgba(bytes[0], bytes[1], bytes[2], bytes[3]);
    }
}

namespace f4cf::imgui
{
    /**
     * Sets ImGui's sizes and colors from the theme: the fields of the design system's ImGui style tables, and the body
     * font size. Only those fields: the rest stay as they are, StyleColorsDark's on a new context, so a field a mod set
     * by hand outside of them outlives a new theme.
     * The font size takes effect as ImGui's next frame begins, which is when the framework applies it.
     */
    void Theme::applyTo(ImGuiStyle& style) const
    {
        style.FontSizeBase = std::clamp(bodyFontSize, MIN_FONT_SIZE_PIXELS, MAX_FONT_SIZE_PIXELS);

        style.WindowPadding = ImVec2(space4, space4);
        style.FramePadding = ImVec2(space4, space3);
        style.ItemSpacing = ImVec2(space3, space2);
        style.ItemInnerSpacing = ImVec2(space2, space2);
        style.TouchExtraPadding = ImVec2(space1, space1);
        style.IndentSpacing = space8;
        style.ScrollbarSize = scrollbarSize;
        style.GrabMinSize = grabWidth;
        style.FrameBorderSize = frameBorderSize;
        style.PopupBorderSize = frameBorderSize;
        style.WindowBorderSize = frameBorderSize;
        style.ChildBorderSize = 0.0f;
        style.FrameRounding = frameRounding;
        style.ScrollbarRounding = frameRounding;
        style.WindowRounding = popupRounding;
        style.ChildRounding = popupRounding;
        style.PopupRounding = popupRounding;
        style.GrabRounding = grabRounding;
        style.SeparatorTextBorderSize = frameBorderSize;
        style.SeparatorTextAlign = ImVec2(0.0f, 0.5f);
        style.SeparatorTextPadding = ImVec2(space2, space2);
        style.SelectableTextAlign = ImVec2(0.0f, 0.5f);
        style.DisabledAlpha = disabledOpacity;

        constexpr ImVec4 none(0.0f, 0.0f, 0.0f, 0.0f);
        auto& colors = style.Colors;
        colors[ImGuiCol_Text] = vec4(accent);
        colors[ImGuiCol_TextDisabled] = vec4(muted);
        colors[ImGuiCol_WindowBg] = none;
        colors[ImGuiCol_ChildBg] = none;
        colors[ImGuiCol_BorderShadow] = none;
        colors[ImGuiCol_Button] = none;
        colors[ImGuiCol_PopupBg] = vec4(popup);
        colors[ImGuiCol_Border] = vec4(frameBorder);
        colors[ImGuiCol_FrameBg] = vec4(track);
        colors[ImGuiCol_ScrollbarBg] = vec4(track);
        colors[ImGuiCol_FrameBgHovered] = vec4(hover);
        colors[ImGuiCol_ButtonHovered] = vec4(hover);
        colors[ImGuiCol_HeaderHovered] = vec4(hover);
        colors[ImGuiCol_FrameBgActive] = vec4(pressed);
        colors[ImGuiCol_ButtonActive] = vec4(pressed);
        colors[ImGuiCol_HeaderActive] = vec4(pressed);
        colors[ImGuiCol_TextSelectedBg] = vec4(pressed);
        colors[ImGuiCol_Header] = vec4(accent);
        colors[ImGuiCol_CheckMark] = vec4(onAccent);
        colors[ImGuiCol_SliderGrab] = vec4(accent);
        colors[ImGuiCol_ScrollbarGrabHovered] = vec4(accent);
        colors[ImGuiCol_NavCursor] = vec4(accent);
        colors[ImGuiCol_InputTextCursor] = vec4(accent);
        colors[ImGuiCol_SliderGrabActive] = vec4(glow);
        colors[ImGuiCol_ScrollbarGrabActive] = vec4(glow);
        colors[ImGuiCol_ScrollbarGrab] = vec4(frameBorder);
        colors[ImGuiCol_Separator] = vec4(rule);
        colors[ImGuiCol_ModalWindowDimBg] = vec4(scrim);
    }

    /**
     * Every field of Theme, in its order, by its name and member: what reads or sets a theme field by field, as a test's
     * probe theme. A field added to Theme and not to the table stops the build.
     */
    std::span<const ThemeField> themeFields()
    {
        return THEME_FIELDS;
    }

    /**
     * The theme as JSON, each field by its name: a color as [r, g, b, a] from 0 to 255, a number as the shortest text
     * that reads back as its float, so 0.05 is not 0.0500000007. That text is read with from_chars, which, unlike stod,
     * does not follow the C locale's decimal mark.
     */
    nlohmann::json themeJson(const Theme& theme)
    {
        auto fields = nlohmann::json::object();
        for (const auto& field : THEME_FIELDS) {
            if (field.color) {
                fields[std::string(field.name)] = (theme.*field.color).bytes();
            } else {
                const auto text = std::format("{}", theme.*field.number);
                double number = 0.0;
                std::from_chars(text.data(), text.data() + text.size(), number);
                fields[std::string(field.name)] = number;
            }
        }
        return fields;
    }

    /**
     * The theme with the given fields set, an object of names and values in themeJson's shapes. A name that is no field,
     * a value of the wrong shape, a number out of its field's range, or no object of fields is an error that names it,
     * and no field is set.
     */
    std::expected<Theme, std::string> themeWithFields(const Theme& theme, const nlohmann::json& fields)
    {
        if (!fields.is_object() || fields.empty()) {
            return std::unexpected("the fields to set must be an object of at least one field and its value");
        }
        auto result = theme;
        for (const auto& [name, value] : fields.items()) {
            const auto* field = findField(name);
            if (!field) {
                return std::unexpected(std::format("the theme has no field '{}'", name));
            }
            if (field->color) {
                const auto color = colorOf(value);
                if (!color) {
                    return std::unexpected(std::format("field '{}' must be [r, g, b, a], each an integer from 0 to 255", name));
                }
                result.*field->color = *color;
            } else {
                if (!value.is_number()) {
                    return std::unexpected(std::format("field '{}' must be a number", name));
                }
                // compared as a double, so a number past a float's range is out of it too, not infinite
                const double number = value.get<double>();
                if (!std::isfinite(number) || number < field->least || number > field->most) {
                    return std::unexpected(field->most < (std::numeric_limits<float>::max)()
                                               ? std::format("field '{}' must be a number from {} to {}", name, field->least, field->most)
                                               : std::format("field '{}' must be a number of at least {}", name, field->least));
                }
                result.*field->number = static_cast<float>(number);
            }
        }
        return result;
    }

    /**
     * The theme at another size: every size, the spacing and a panel's edge times the factor, the font sizes rounded to
     * whole pixels, which keeps their glyphs sharp. The colors and the disabled opacity stay. A canvas on the screen
     * scales its theme with its own size, so it lays out the same at any resolution.
     */
    Theme scaled(const Theme& theme, const float factor)
    {
        auto result = theme;
        for (const auto& field : THEME_FIELDS) {
            if (field.number && field.number != &Theme::disabledOpacity) {
                result.*field.number = (std::max)(field.least, theme.*field.number * factor);
            }
        }
        for (const auto font : { &Theme::titleFontSize, &Theme::bodyFontSize, &Theme::detailFontSize }) {
            result.*font = (std::max)(LEAST_PIXEL, std::round(result.*font));
        }
        return result;
    }

    /**
     * Gives a canvas the theme's look of a panel, as panelStyle gives a VR panel: the accent for its text and its edge,
     * the glass behind it, and the edge, corner and padding of the theme's vrui units at CANVAS_PIXELS_PER_UNIT.
     */
    void dressCanvas(Canvas& canvas, const Theme& theme)
    {
        canvas.setTextColor(theme.accent);
        canvas.setBackgroundColor(theme.glass);
        canvas.setBorder(theme.accent, theme.panelBorderUnits * CANVAS_PIXELS_PER_UNIT, theme.panelCornerUnits * CANVAS_PIXELS_PER_UNIT);
        canvas.setPadding(theme.panelPaddingUnits * CANVAS_PIXELS_PER_UNIT);
    }
}
