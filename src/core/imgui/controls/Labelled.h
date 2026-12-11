#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include <imgui.h>

#include "Choices.h"
#include "Controls.h"
#include "Icons.h"
#include "Marks.h"
#include "Sliders.h"
#include "TextInputs.h"
#include "TextRange.h"

// The controls with their label in a row: one call adds the row, edits the value and draws both, for a plain page.
namespace f4cf::imgui::controls
{
    // the room of a control at the right of its row
    constexpr float CONTROL_COLUMN_WIDTH = 392.0f;

    /**
     * How a labelled row looks: a mark after its label, the tone of its value, disabled, the ranges of its label a
     * search found, which are underlined, the amber dot after its label while its value is changed, a tag after them,
     * the room of a slot at its right, and its key.
     */
    struct Labelled
    {
        Mark mark = Mark::None;
        Tone tone = Tone::Normal;
        bool disabled = false;
        std::span<const TextRange> found;
        bool dot = false;

        // a short word in a tag after the label, its mark and its dot, as "Not discovered": the label is cut before it,
        // so it always shows; none where empty
        std::string_view tag;

        // room kept at the row's right, its control standing before it, for a mod's own control there (a reset, a
        // favorite's star): a press that starts in it is not the row's, and the ray on it does not point the control
        float slot = 0.0f;

        // the row's ID in ImGui's ID stack and its target's key, as a setting's id; its label where empty
        std::string_view key;
    };

    /**
     * How a labelled slider says its value: with this many decimals, and its unit after the number as it is given, as
     * "%" or " cm"; or as `format` writes it, as a time "21:14", the decimals and the unit then unused.
     */
    struct SliderText
    {
        int decimals = 0;
        std::string_view unit;

        // the value's whole text, written each frame from the value shown, which follows a drag before it is let go
        std::function<std::string(float value)> format;

        // a press on the box of the value types one, with its decimals; never for a value that `format` writes
        bool typed = true;
    };

    // the seconds a press is held on an action's button before it types an exact amount
    constexpr float LONG_PRESS_SECONDS = 0.5f;

    // the most digits of an exact amount
    constexpr int EXACT_MAX_LENGTH = 7;

    /**
     * An action's amount: the round stops its slider moves over, none or one for a plain button, the button's text for
     * an amount, as "Add 25", whether a long press on the button types an exact amount off the stops, a second
     * button's text, as "Discover" before "Go", none where empty, and whether a press anywhere on the row is the
     * button's: the last two for a plain button's row only.
     */
    struct ActionAmount
    {
        std::span<const int> stops;
        std::function<std::string(int amount)> buttonText;
        bool exact = false;
        std::string_view secondText;

        // a plain button's row is pressed anywhere, its slot and its second button aside; false, only on the button
        bool wholeRow = true;

        // the second button is pressed, pointed and drawn as enabled while the row is disabled, as Remove on a row whose
        // Go cannot run
        bool secondWhileDisabled = false;

        // only the main button is disabled, dimmed and pressed by nothing, while the row's label, its second button and
        // its slot stay enabled, as Attach on the mod attached now beside its Add loose
        bool mainDisabled = false;

        // only the second button is disabled, dimmed and pressed by nothing, while the row's label, its main button and
        // its slot stay enabled, as Stop beside Start on a quest that does not run
        bool secondDisabled = false;

        // a short text before the buttons, or the slider, in the muted color and the detail size, as when a save was made
        // ("6 Dec 09:41"): the label is cut before it, so it always shows; none where empty
        std::string_view detail;
    };

    /**
     * What an action's row gave in a frame: the amount a press runs the action with, whether its second button was
     * pressed, whether the ray is on that button, and whether its exact amount is typed, while the caller draws its row
     * wherever it is, as a text input needs.
     */
    struct ActionPressed
    {
        std::optional<int> amount;
        bool second = false;
        bool onSecond = false;
        bool typing = false;
    };

    bool labelledSwitcher(std::string_view label, bool& on, const Labelled& row = {}, const char* offLabel = nullptr, const char* onLabel = nullptr);
    bool labelledSlider(std::string_view label, float& value, const SliderRange& range, const SliderText& text = {}, const Labelled& row = {});
    bool labelledStepper(std::string_view label, std::size_t& chosen, std::span<const std::string_view> options, const Labelled& row = {});
    bool labelledDropdown(std::string_view label, std::size_t& chosen, std::span<const std::string_view> options, const Labelled& row = {}, const ListExtras& extras = {},
        std::optional<std::size_t>* pointed = nullptr);
    bool labelledText(std::string_view label, std::string& text, const TextOptions& options = {}, const Labelled& row = {});
    ActionPressed labelledAction(std::string_view label, std::size_t& stop, const ActionAmount& amount, const Labelled& row = {});
    bool labelledButton(std::string_view label, std::string_view buttonText, const Labelled& row = {}, Icon icon = Icon::None);
    void labelledValue(std::string_view label, std::string_view value, const Labelled& row = {});
    float drawRowLabel(const ImVec2& pos, float right, std::string_view text, Mark mark = Mark::None, std::span<const TextRange> found = {});
}
