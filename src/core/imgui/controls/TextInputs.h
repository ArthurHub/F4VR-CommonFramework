#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include <imgui.h>
#include <imgui_internal.h>

#include "Controls.h"
#include "core/imgui/NumberField.h"

// The text input of the controls: ImGui's field in a box, typed on the framework's keyboard.
namespace f4cf::imgui::controls
{
    /**
     * What a text input takes, and when its text is written.
     */
    struct TextOptions
    {
        // a number, as the field tells the VR keyboard, which shows its numeric page: the field keeps the digits, a point
        // where it takes decimals, and a minus where its range takes a negative; none for any text
        std::optional<NumberField> number;

        // the most characters of UTF-8 it takes, with their count at the right of its box; 0 for no most
        int maxLength = 0;

        // each change is written as it is typed, as a search's query, and not only as the field is left
        bool live = false;

        // the edit starts with all its text selected, so the first key replaces it, and not with the caret at its end
        bool selectAll = false;
    };

    float textInputPadding();

    /**
     * How a text input that is edited looks: in a control's frame with an accent outline, or bare in a box its caller
     * draws, and the room between its box and its text.
     */
    struct TextLook
    {
        bool framed = true;
        float padding = textInputPadding();
    };

    /**
     * What an edit of a text input gave in this frame: a text to write, and whether the hand gets its pulse.
     */
    struct TextEdit
    {
        std::optional<std::string> write;
        bool pulse = false;
    };

    TextEdit textEdit(ImGuiID id, const ImRect& box, bool pressed, std::string_view text, const TextOptions& options = {}, const TextLook& look = {});
    void drawTextInput(const ImRect& box, std::string_view text, Tone tone);
}
