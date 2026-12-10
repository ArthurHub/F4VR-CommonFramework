#include "ImGuiThemeVR.h"

#include "ImGuiKeyboard.h"
#include "vr/vrui/UIPanelStyle.h"

namespace f4cf::imgui
{
    /**
     * A panel's look in the theme: its content and edge in the accent, its background the glass, and the theme's edge,
     * corner and padding.
     */
    vrui::UIPanelStyle panelStyle(const Theme& theme)
    {
        return { .color = theme.accent,
            .background = theme.glass,
            .borderColor = theme.accent,
            .borderThicknessUnits = theme.panelBorderUnits,
            .cornerRadiusUnits = theme.panelCornerUnits,
            .padding = vrui::UIPadding::all(theme.panelPaddingUnits) };
    }

    /**
     * A keyboard style in the theme's colors: the glass behind it, the accent for its edge, a held key and the caret,
     * the text on the accent, the accent at alpha 90 for a selection, and a disabled row's opacity for a key that does
     * nothing in the field. Its key grays, size and tilt stay as the given one has them.
     */
    KeyboardStyle keyboardStyle(const Theme& theme, const KeyboardStyle& base)
    {
        auto style = base;
        style.background = theme.glass;
        style.border = theme.accent;
        style.accent = theme.accent;
        style.accentText = theme.onAccent;
        style.selection = render::Color{ theme.accent.r, theme.accent.g, theme.accent.b, 90.0f / 255.0f };
        style.disabledOpacity = theme.disabledOpacity;
        return style;
    }
}
