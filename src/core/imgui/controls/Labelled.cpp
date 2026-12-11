#include "Labelled.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <limits>
#include <optional>

#include <imgui_internal.h>

#include "Buttons.h"
#include "Choices.h"
#include "Frames.h"
#include "Marks.h"
#include "Rows.h"
#include "Sliders.h"
#include "Targets.h"
#include "Text.h"
#include "TextInputs.h"

namespace
{
    using namespace f4cf::imgui::controls;

    /**
     * A labelled row while its control is edited and drawn: it pushes the label's ID, adds the row at the cursor, and is
     * disabled as it is told. Its control's right edge is the row's, or its slot's left: a press that starts in the slot
     * is not the row's, and the ray there does not point it. Its ID and its target's key are its key, its label where it
     * has none. As it ends, a row that is shown is a `row` target, the slot included, and the row is ImGui's last item
     * again, so the caller asks ImGui whether the ray is on it. `pressedWhileDisabled` keeps a disabled row's presses,
     * for a part of it that stays enabled; `enabled` is still false.
     */
    class LabelledRow
    {
    public:
        LabelledRow(const std::string_view label, const Labelled& look, const bool pressable, const bool pressedWhileDisabled = false)
            : _label(label),
              _key(look.key.empty() ? label : look.key),
              _look(look)
        {
            ImGui::PushID(_key.data(), _key.data() + _key.size());
            pos = ImGui::GetCursorScreenPos();
            _rowRight = pos.x + rowWidth();
            right = _rowRight - (std::max)(look.slot, 0.0f);
            row = addRow(pressable && (!look.disabled || pressedWhileDisabled));
            if (right < _rowRight) {
                const ImRect slot(ImVec2(right, pos.y), ImVec2(_rowRight, pos.y + get().theme().controlHeight));
                const auto& io = ImGui::GetIO();
                if (slot.Contains(io.MouseClickedPos[ImGuiMouseButton_Left])) {
                    row.started = false;
                    row.held = false;
                    row.pressed = false;
                }
                if (slot.Contains(io.MousePos)) {
                    row.pointed = false;
                }
            }
            enabled = !look.disabled;
            _item = ImGui::GetCurrentContext()->LastItemData;
            ImGui::BeginDisabled(look.disabled);
        }

        LabelledRow(const LabelledRow&) = delete;
        LabelledRow& operator=(const LabelledRow&) = delete;

        ~LabelledRow()
        {
            ImGui::EndDisabled();
            if (row.shown) {
                targets().add(target::ROW, _key, ImRect(pos, ImVec2(_rowRight, pos.y + get().theme().controlHeight)));
            }
            ImGui::GetCurrentContext()->LastItemData = _item;
            ImGui::PopID();
        }

        /**
         * The label, from the row's left to `space3` before its control, the amber dot `space2` after it and its
         * mark where the row has one, and its tag `space2` after those, the label cut so the dot and the tag show.
         */
        void drawLabel(const float controlLeft) const
        {
            const auto& theme = get().theme();
            const float dotRoom = _look.dot ? DOT_WIDTH + theme.space2 : 0.0f;
            const float tagRoom = _look.tag.empty() ? 0.0f : tagWidth(_look.tag) + theme.space2;
            const float width = drawRowLabel(pos, controlLeft - theme.space3 - dotRoom - tagRoom, _label, _look.mark, _look.found);
            const float middle = pos.y + theme.controlHeight * 0.5f;
            float after = pos.x + headingTextInset() + width;
            if (_look.dot) {
                const float dotLeft = after + theme.space2;
                drawDot(ImVec2(dotLeft + DOT_WIDTH * 0.5f, middle), get().colors().warning);
                after = dotLeft + DOT_WIDTH;
            }
            if (!_look.tag.empty()) {
                drawTag(after + (width > 0.0f || _look.dot ? theme.space2 : 0.0f), middle, _look.tag);
            }
        }

        ImVec2 pos;
        float right = 0.0f;
        Row row;

        // the row is pressed, pointed and held only while it is enabled
        bool enabled = true;

    private:
        std::string_view _label;
        std::string_view _key;
        const Labelled& _look;
        ImGuiLastItemData _item;
        float _rowRight = 0.0f;
    };

    /**
     * The box of a control that fills the column, at the right of its row.
     */
    ImRect columnBox(const LabelledRow& labelled)
    {
        return controlBox(labelled.right - CONTROL_COLUMN_WIDTH, labelled.pos.y, CONTROL_COLUMN_WIDTH);
    }

    /**
     * The widths of a slider with its value's box that fills the column.
     */
    SliderLayout columnSlider()
    {
        constexpr SliderLayout DEFAULT;
        return { .trackWidth = CONTROL_COLUMN_WIDTH - get().theme().space2 - DEFAULT.valueWidth, .valueWidth = DEFAULT.valueWidth };
    }

    /**
     * The width of a stepper's box of its option, so the stepper with its buttons fills the column.
     */
    StepperLayout columnStepper()
    {
        const auto& theme = get().theme();
        return { .optionWidth = CONTROL_COLUMN_WIDTH - (theme.controlHeight + theme.space2) * 2.0f };
    }

    // the action row whose button a press started on, and whether its long press opened the keyboard, so letting go
    // runs nothing; one press is held at a time
    ImGuiID g_pressedAction = 0;
    bool g_longPressed = false;

    /**
     * The option a place among options is, none for one that is past them.
     */
    std::optional<std::size_t> optionAt(const std::size_t chosen, const std::size_t count)
    {
        return chosen < count ? std::optional(chosen) : std::nullopt;
    }
}

namespace f4cf::imgui::controls
{
    /**
     * A row's label alone, for a mod's own row: its text `headingTextInset()` in from the row's left in the accent, cut
     * with an ellipsis before its mark, which follows it `space2` after, so the mark always shows. The ranges a search
     * found are underlined. Returns the width it drew, from the inset to the end of the mark.
     */
    float drawRowLabel(const ImVec2& pos, const float right, const std::string_view text, const Mark mark, const std::span<const TextRange> found)
    {
        const auto& theme = get().theme();
        const auto color = get().colors().accent;
        const float left = pos.x + headingTextInset();
        const float textRight = mark != Mark::None ? right - theme.space2 - MARK_WIDTH : right;
        drawText(left, textRight, pos.y, theme.controlHeight, color, text);
        drawUnderlines(left, textRight, pos.y, theme.controlHeight, color, text, found);
        float width = text.empty() ? 0.0f : (std::max)((std::min)(textWidth(text), textRight - left), 0.0f);
        if (mark != Mark::None) {
            const float markLeft = left + width + (width > 0.0f ? theme.space2 : 0.0f);
            drawMark(mark, ImVec2(markLeft + MARK_WIDTH * 0.5f, pos.y + theme.controlHeight * 0.5f));
            width = markLeft + MARK_WIDTH - left;
        }
        return width;
    }

    /**
     * A row of a switcher at the cursor, its label at the left and the switcher at its right: a press anywhere on the
     * row turns it, with its pulse. Returns whether it changed, which it has written.
     */
    bool labelledSwitcher(const std::string_view label, bool& on, const Labelled& row, const char* offLabel, const char* onLabel)
    {
        const LabelledRow labelled(label, row, true);
        const bool changed = labelled.row.pressed;
        if (changed) {
            on = !on;
            get().pulse();
        }
        if (labelled.row.shown) {
            labelled.drawLabel(drawSwitcher(labelled.right, labelled.pos.y, on, row.tone, offLabel, onLabel));
        }
        return changed;
    }

    /**
     * A row of a slider at the cursor, with the box of its value, filling the column at its right: `sliderEdit` and
     * `drawSlider` in one. A drag is written as it is let go, and a step of an arrow or the thumbstick at once, each
     * on a step of the range. The value's text has its decimals and its unit, or is the text's `format`'s, in the
     * detail size where it is too wide. A press on the box of the value types one, rounded to its decimals, unless the
     * text has a `format`. Returns whether it changed, which it has written.
     */
    bool labelledSlider(const std::string_view label, float& value, const SliderRange& range, const SliderText& text, const Labelled& row)
    {
        const LabelledRow labelled(label, row, true);
        const auto layout = columnSlider();
        const auto id = ImGui::GetID("slider");
        const SliderRow sliderRow{ .pointed = labelled.enabled && labelled.row.pointed,
            .started = labelled.row.started,
            .held = labelled.row.held,
            .pressed = labelled.row.pressed };
        const int decimals = (std::max)(text.decimals, 0);
        SliderTyping typing{ .enabled = text.typed && !text.format, .number = { .decimals = decimals > 0, .min = range.min, .max = range.max } };
        if (typing.enabled) {
            typing.text = std::format("{:.{}f}", value, decimals);
            typing.value = [decimals](const std::string_view typed) -> std::optional<float> {
                float number = 0.0f;
                const auto* end = typed.data() + typed.size();
                const auto [read, error] = std::from_chars(typed.data(), end, number);
                if (error != std::errc() || read != end || typed.empty()) {
                    return std::nullopt;
                }
                const double scale = std::pow(10.0, decimals);
                return static_cast<float>(std::round(number * scale) / scale);
            };
        }
        const auto edit = sliderEdit(id, labelled.right, labelled.pos.y, sliderRow, value, range, layout, typing);
        if (edit.pulse) {
            get().pulse();
        }
        if (edit.write) {
            value = edit.value;
        }
        if (labelled.row.shown) {
            auto number = text.format ? text.format(edit.value) : std::format("{:.{}f}", edit.value, (std::max)(text.decimals, 0));
            auto withUnit = text.format ? number : number + std::string(text.unit);
            const auto shown = fitValueText(std::move(withUnit), std::move(number), layout);
            labelled.drawLabel(drawSlider(id, labelled.right, labelled.pos.y, sliderRow, edit.value, range, row.tone, shown, layout));
        }
        return edit.write;
    }

    /**
     * A row of a stepper at the cursor, filling the column at its right: its buttons go to the option before and after,
     * a press elsewhere on the row to the option after, and the thumbstick steps it, each with its pulse. Returns
     * whether it changed, which it has written.
     */
    bool labelledStepper(const std::string_view label, std::size_t& chosen, const std::span<const std::string_view> options, const Labelled& row)
    {
        const LabelledRow labelled(label, row, true);
        const auto layout = columnStepper();
        const ChoiceRow choiceRow{ .pointed = labelled.enabled && labelled.row.pointed, .held = labelled.row.held, .pressed = labelled.row.pressed };
        const auto current = optionAt(chosen, options.size());
        const auto picked = stepperEdit(labelled.right, labelled.pos.y, choiceRow, current, options.size(), false, layout);
        const bool changed = picked && picked != current;
        if (changed) {
            chosen = *picked;
            get().pulse();
        }
        if (labelled.row.shown) {
            const auto now = optionAt(chosen, options.size());
            const auto text = now ? options[*now] : std::string_view();
            labelled.drawLabel(drawStepper(labelled.right, labelled.pos.y, choiceRow, text, row.tone, now, options.size(), false, layout));
        }
        return changed;
    }

    /**
     * A row of a dropdown at the cursor, filling the column at its right: a press on the row opens the list of the
     * options, and picking one writes it, with its pulse. The list has the `extras` given, as each option's count in
     * its `details` and its `leads`; the closed box shows the chosen option's detail at its right, and its text without
     * the leading spaces that indent it in the list. `pointed`, where given, is the option the ray is on in the open
     * list, for a help line. Returns whether it changed, which it has written.
     */
    bool labelledDropdown(const std::string_view label, std::size_t& chosen, const std::span<const std::string_view> options, const Labelled& row, const ListExtras& extras,
        std::optional<std::size_t>* pointed)
    {
        const LabelledRow labelled(label, row, true);
        const auto box = columnBox(labelled);
        const auto id = ImGui::GetID("list");
        if (labelled.row.pressed) {
            ImGui::OpenPopupEx(id);
            get().pulse();
        }
        const auto current = optionAt(chosen, options.size());
        const auto drawn = drawList(id, box, options, current, {}, extras);
        if (pointed) {
            *pointed = drawn.pointed;
        }
        const bool changed = drawn.picked && drawn.picked != current;
        if (changed) {
            chosen = *drawn.picked;
            get().pulse();
        }
        if (labelled.row.shown) {
            const auto now = optionAt(chosen, options.size());
            auto text = now ? options[*now] : std::string_view();
            text.remove_prefix((std::min)(text.find_first_not_of(' '), text.size()));
            const auto detail = now && *now < extras.details.size() ? extras.details[*now] : std::string_view();
            drawDropdown(box, text, {}, row.tone, ImGui::IsPopupOpen(id, ImGuiPopupFlags_None), detail);
            labelled.drawLabel(box.Min.x);
        }
        return changed;
    }

    /**
     * A row of an action at the cursor, as an "Add 25": with stops, a slider over them fills the column with the action's
     * button in its value's place, the button saying the amount; with none, the button stands alone in the value's place,
     * and a press anywhere on the row is the button's. A press on the button returns the amount the slider shows, with
     * its pulse; with `exact`, a press held on it `LONG_PRESS_SECONDS` types an exact amount instead, on the framework's
     * keyboard, the button a whole-number field until Done, which returns the typed amount, or Back. `stop` is the
     * slider's place among the stops, written as a drag is let go or a step moves it. The button's frame and text are in
     * the row's tone (an error tone for a destructive action), its text in the detail size where the body size does not
     * fit. A plain button's row is pressed anywhere, or with `wholeRow` off only on its button. It may have a second
     * button, as wide, `space2` before it: a press that starts and ends on it is its own and not the row's, with its
     * pulse; the ray on it points it, not the main button. It is a `button` target, `<the row's key>/<its text>`. With
     * `secondWhileDisabled`, it stays enabled on a disabled row, drawn undimmed, while the rest runs nothing. With
     * `mainDisabled`, only the main button is dimmed and pressed by nothing, the row's press included; with
     * `secondDisabled`, only the second button is, the row's press the main button's as ever. A `detail` is
     * drawn muted in the detail size `space3` before the controls, the label cut before it.
     */
    ActionPressed labelledAction(const std::string_view label, std::size_t& stop, const ActionAmount& amount, const Labelled& row)
    {
        ActionPressed pressed;
        const bool hasSlider = amount.stops.size() > 1;
        // a plain button's row may have a second button before it, whose presses are its own
        const bool hasSecond = !hasSlider && !amount.secondText.empty();
        const bool secondEnabled = hasSecond && !amount.secondDisabled && (!row.disabled || amount.secondWhileDisabled);
        const LabelledRow labelled(label, row, true, secondEnabled);
        const auto& theme = get().theme();
        const auto& io = ImGui::GetIO();
        const auto layout = columnSlider();
        const auto button = controlBox(labelled.right - layout.valueWidth, labelled.pos.y, layout.valueWidth);
        const auto second = controlBox(button.Min.x - theme.space2 - layout.valueWidth, labelled.pos.y, layout.valueWidth);
        const bool onSecond = secondEnabled && labelled.row.pointed && second.Contains(io.MousePos);
        const bool startedOnSecond = hasSecond && second.Contains(io.MouseClickedPos[ImGuiMouseButton_Left]);
        // a row with a slider is pressed on its button, and so is a plain one that is not pressed on the whole row; a
        // plain one anywhere, its slot and its second button aside
        const bool onButtonOnly = hasSlider || !amount.wholeRow;
        const bool mainEnabled = labelled.enabled && !amount.mainDisabled;
        // the second button's box is never the row's, a disabled one's included, so a press on it runs nothing
        const bool onSecondBox = hasSecond && second.Contains(io.MousePos);
        const bool onButton = mainEnabled && labelled.row.pointed && !onSecondBox && (!onButtonOnly || button.Contains(io.MousePos));
        const bool startedOnButton = onButtonOnly ? button.Contains(io.MouseClickedPos[ImGuiMouseButton_Left]) : !startedOnSecond;
        const auto id = ImGui::GetID("action");
        if (labelled.row.started) {
            g_pressedAction = startedOnButton ? id : 0;
            g_longPressed = false;
        }
        const bool pressingButton = labelled.row.held && g_pressedAction == id;

        const auto last = amount.stops.empty() ? 0 : amount.stops.size() - 1;
        auto shownStop = (std::min)(stop, last);
        const SliderRow sliderRow{ .pointed = labelled.enabled && labelled.row.pointed,
            .started = labelled.row.started && !startedOnButton,
            .held = labelled.row.held && g_pressedAction != id };
        const auto sliderId = ImGui::GetID("amount");
        const SliderRange range{ .min = 0.0f, .max = static_cast<float>(last), .step = 1.0f };
        float sliderValue = static_cast<float>(shownStop);
        if (hasSlider) {
            // the box of the value is the action's button, which a press runs
            const auto edit = sliderEdit(sliderId, labelled.right, labelled.pos.y, sliderRow, sliderValue, range, layout, { .enabled = false });
            sliderValue = edit.value;
            shownStop = std::clamp<std::size_t>(static_cast<std::size_t>(std::lround(edit.value)), 0, last);
            if (edit.write) {
                stop = shownStop;
            }
            if (edit.pulse) {
                get().pulse();
            }
        }
        const int value = amount.stops.empty() ? 1 : amount.stops[shownStop];

        // a long press on the button types an exact amount; letting go of a short one runs the shown amount
        const auto typedId = ImGui::GetID("exact");
        bool startTyping = false;
        if (amount.exact && pressingButton && onButton && !g_longPressed && io.MouseDownDuration[ImGuiMouseButton_Left] >= LONG_PRESS_SECONDS) {
            g_longPressed = true;
            startTyping = true;
            get().pulse();
        }
        if (labelled.row.pressed && g_pressedAction == id && onButton && !g_longPressed) {
            pressed.amount = value;
            get().pulse();
        }
        if (labelled.row.pressed && startedOnSecond && onSecond) {
            pressed.second = true;
            get().pulse();
        }
        pressed.onSecond = onSecond;
        if (startTyping || get().isTextEdited(typedId)) {
            const auto typed = textEdit(typedId,
                button,
                startTyping,
                "",
                { .number = NumberField{ .decimals = false, .min = 1.0, .max = (std::numeric_limits<double>::max)() }, .maxLength = EXACT_MAX_LENGTH });
            pressed.typing = startTyping || get().isTextEdited(typedId);
            int exact = 0;
            if (typed.write && std::from_chars(typed.write->data(), typed.write->data() + typed.write->size(), exact).ec == std::errc() && exact > 0) {
                pressed.amount = exact;
                pressed.typing = false;
            }
        }

        if (labelled.row.shown) {
            const float controlLeft = hasSlider ? drawSlider(sliderId, labelled.right, labelled.pos.y, sliderRow, sliderValue, range, Tone::Normal, {}, layout) : button.Min.x;
            if (!pressed.typing) {
                // a main button disabled alone is dimmed as a disabled row is, the row around it not
                const bool dimmed = amount.mainDisabled && labelled.enabled;
                if (dimmed) {
                    ImGui::BeginDisabled();
                }
                const auto textColor = drawButtonFrame(button, onButton, pressingButton && onButton, row.tone);
                const auto text = amount.buttonText ? amount.buttonText(value) : std::string();
                const float fontSize = textWidth(text) + theme.space2 * 2.0f > button.GetWidth() ? theme.detailFontSize : theme.bodyFontSize;
                ImGui::PushFont(nullptr, fontSize);
                const float left = button.Min.x + (std::max)(0.0f, (button.GetWidth() - textWidth(text)) * 0.5f);
                drawText(left, button.Max.x, button.Min.y, button.GetHeight(), textColor, text);
                ImGui::PopFont();
                if (dimmed) {
                    ImGui::EndDisabled();
                }
            }
            if (hasSecond) {
                // a second button enabled on a disabled row is drawn at the alpha from before the row's dimming, and one
                // disabled alone is dimmed as a disabled row is, the row around it not
                const bool undimmed = secondEnabled && !labelled.enabled;
                const bool secondDimmed = amount.secondDisabled && labelled.enabled;
                if (undimmed) {
                    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetCurrentContext()->DisabledAlphaBackup);
                }
                if (secondDimmed) {
                    ImGui::BeginDisabled();
                }
                const auto secondColor = drawButtonFrame(second, onSecond, labelled.row.held && onSecond && startedOnSecond, row.tone);
                drawTextIn(second, amount.secondText, secondColor, 0.5f);
                if (secondDimmed) {
                    ImGui::EndDisabled();
                }
                if (undimmed) {
                    ImGui::PopStyleVar();
                }
                const auto key = row.key.empty() ? label : row.key;
                targets().add(target::BUTTON, std::format("{}/{}", key, amount.secondText), second);
            }
            float labelRight = hasSecond ? second.Min.x : controlLeft;
            if (!amount.detail.empty()) {
                ImGui::PushFont(nullptr, theme.detailFontSize);
                const float detailRight = labelRight - theme.space3;
                const float detailLeft = detailRight - textWidth(amount.detail);
                drawText(detailLeft, detailRight, labelled.pos.y, theme.controlHeight, ImGui::GetColorU32(get().colors().muted), amount.detail);
                ImGui::PopFont();
                labelRight = detailLeft;
            }
            labelled.drawLabel(labelRight);
        }
        return pressed;
    }

    /**
     * A row of a text input at the cursor, filling the column at its right: a press on the row starts its edit, with
     * its pulse, and the framework's keyboard types it. It is called for the row scrolled out too, as an edit lasts
     * there. Returns whether it changed, which it has written: as the edit ends, or as it is typed for a live one.
     */
    bool labelledText(const std::string_view label, std::string& text, const TextOptions& options, const Labelled& row)
    {
        ImGui::PushID(label.data(), label.data() + label.size());
        const auto id = ImGui::GetID("text");
        ImGui::PopID();
        // while it is edited the field is drawn by its edit, and a press on the row is the field's
        const bool edited = get().isTextEdited(id);
        const LabelledRow labelled(label, row, !edited);
        const auto box = columnBox(labelled);
        const auto edit = textEdit(id, box, labelled.row.pressed, text, options);
        if (edit.pulse) {
            get().pulse();
        }
        const bool changed = edit.write.has_value();
        if (changed) {
            text = *edit.write;
        }
        if (labelled.row.shown) {
            if (!edited) {
                drawTextInput(box, text, row.tone);
            }
            labelled.drawLabel(box.Min.x);
        }
        return changed;
    }

    /**
     * A row of a button at the cursor: the button at its right, as wide as its icon and its text, its frame and text in
     * the tone's color (an error tone for a destructive action). The whole row is pressed, with its pulse. Returns
     * whether it was pressed.
     */
    bool labelledButton(const std::string_view label, const std::string_view buttonText, const Labelled& row, const Icon icon)
    {
        const LabelledRow labelled(label, row, true);
        const bool pressed = labelled.row.pressed;
        if (pressed) {
            get().pulse();
        }
        if (labelled.row.shown) {
            const auto& theme = get().theme();
            const float iconRoom = icon != Icon::None ? ICON_SIZE + theme.space2 : 0.0f;
            const float width = std::ceil(iconRoom + textWidth(buttonText) + theme.space4 * 2.0f);
            const auto box = controlBox(labelled.right - width, labelled.pos.y, width);
            const auto color = drawButtonFrame(box, labelled.enabled && labelled.row.pointed, labelled.enabled && labelled.row.held, row.tone);
            const float left = box.Min.x + theme.space4;
            if (icon != Icon::None) {
                drawIcon(icon, ImVec2(left + ICON_SIZE * 0.5f, box.GetCenter().y), color);
            }
            drawText(left + iconRoom, box.Max.x - theme.space4, box.Min.y, box.GetHeight(), color, buttonText);
            labelled.drawLabel(box.Min.x);
        }
        return pressed;
    }

    /**
     * A row of a value that is only shown at the cursor: its text at the right of the row in the tone's color, cut with
     * an ellipsis where it is wider than the column.
     */
    void labelledValue(const std::string_view label, const std::string_view value, const Labelled& row)
    {
        const LabelledRow labelled(label, row, false);
        if (!labelled.row.shown) {
            return;
        }
        const auto& theme = get().theme();
        const float width = (std::min)(textWidth(value) + theme.space3, CONTROL_COLUMN_WIDTH);
        const auto box = controlBox(labelled.right - width, labelled.pos.y, width);
        drawText(box.Min.x, box.Max.x - theme.space3, box.Min.y, box.GetHeight(), get().tone(row.tone).color, value);
        labelled.drawLabel(box.Min.x);
    }
}
