#pragma once

#include "core/imgui/ImGuiTheme.h"

// declared only, as their headers bring in Windows.h with its min and max, which the controls' code does not take
namespace f4cf::vrui
{
    struct UIPanelStyle;
}

// The theme's look of VR's own parts: a vrui panel's edge and the VR keyboard.
namespace f4cf::imgui
{
    struct KeyboardStyle;

    vrui::UIPanelStyle panelStyle(const Theme& theme);
    KeyboardStyle keyboardStyle(const Theme& theme, const KeyboardStyle& base);
}
