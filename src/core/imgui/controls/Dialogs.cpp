#include "Dialogs.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "Frames.h"
#include "Marks.h"
#include "Text.h"

namespace
{
    using namespace f4cf::imgui::controls;

    // the room inside a dialog, around its content
    float dialogPadding()
    {
        return get().theme().space6;
    }

    // the spacing of a dialog's window, across and down
    ImVec2 dialogItemSpacing()
    {
        const auto& theme = get().theme();
        return { theme.space2, theme.space4 };
    }

    // between the buttons of a dialog, and how much further they are from its text than its text is from its title
    float dialogButtonGap()
    {
        return get().theme().space2;
    }

    // the room on each side of a dialog button's label
    float dialogButtonPadding()
    {
        return get().theme().space4;
    }
}

namespace f4cf::imgui::controls
{
    /**
     * Begins a dialog: a modal popup of ImGui in the middle of the display, which dims what is behind it and takes every
     * press, with a border in its tone's color, in the theme's popup look. It is opened while it is asked, and closed as
     * it is not, as after Back: ImGui opens and closes a popup inside a frame. Returns whether its content is drawn,
     * which ends with `ImGui::EndPopup`.
     */
    bool beginDialog(const char* id, const bool asked, const Tone tone, const float width)
    {
        const auto popup = ImGui::GetID(id);
        if (asked && !ImGui::IsPopupOpen(popup, ImGuiPopupFlags_None)) {
            ImGui::OpenPopupEx(popup);
        }
        if (!ImGui::IsPopupOpen(popup, ImGuiPopupFlags_None)) {
            return false;
        }

        const auto& theme = get().theme();
        const auto& colors = get().colors();
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(width, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(dialogPadding(), dialogPadding()));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, dialogItemSpacing());
        ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, theme.popupRounding);
        ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, theme.frameBorderSize);
        ImGui::PushStyleColor(ImGuiCol_Border, get().tone(tone).color);
        ImGui::PushStyleColor(ImGuiCol_PopupBg, colors.popup);
        ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, colors.scrim);
        const bool shown = ImGui::BeginPopupModal(id,
            nullptr,
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize);
        ImGui::PopStyleColor(3);
        ImGui::PopStyleVar(4);
        if (!shown) {
            return false;
        }
        if (!asked) {
            ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
            return false;
        }
        return true;
    }

    /**
     * A dialog's title, in the title's size: after its tone's mark where it warns, the warning mark for `Warning` and the
     * error mark for `Error`, as the dialog's frame is in that tone, so a dialog that warns is told by more than its color.
     */
    void dialogTitle(const std::string_view title, const Tone tone)
    {
        const auto mark = tone == Tone::Warning ? Mark::Warning : tone == Tone::Error ? Mark::Error : Mark::None;
        ImGui::PushFont(nullptr, get().theme().titleFontSize);
        if (mark != Mark::None) {
            const auto pos = ImGui::GetCursorScreenPos();
            drawMark(mark, ImVec2(pos.x + MARK_WIDTH * 0.5f, pos.y + ImGui::GetTextLineHeight() * 0.5f));
            ImGui::SetCursorScreenPos(ImVec2(pos.x + MARK_WIDTH + get().theme().space2, pos.y));
        }
        ImGui::TextUnformatted(title.data(), title.data() + title.size());
        ImGui::PopFont();
    }

    /**
     * A line of a dialog's text, wrapped in its width.
     */
    void dialogText(const std::string_view text)
    {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(text.data(), text.data() + text.size());
        ImGui::PopTextWrapPos();
    }

    /**
     * What a dialog's text names, on a line of its own, set in by `space4` and in its tone's color, as the game control
     * or the mod a warning is about: the frame's tone, so it reads as what the dialog warns of. Wrapped in its width.
     */
    void dialogHighlight(const std::string_view text, const Tone tone)
    {
        ImGui::Indent(get().theme().space4);
        ImGui::PushStyleColor(ImGuiCol_Text, get().tone(tone).color);
        dialogText(text);
        ImGui::PopStyleColor();
        ImGui::Unindent(get().theme().space4);
    }

    /**
     * The buttons of a dialog, from its right in their order, a little further from its text than that is from its
     * title. A button is as wide as its label with its padding, and no less than `DIALOG_BUTTON_MIN_WIDTH`. Each one's
     * box is put in `boxes`, where it has room. Returns the place of the one that was pressed, and -1 for none.
     */
    int dialogButtons(const std::span<const DialogButton> buttons, const std::span<ImRect> boxes)
    {
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + dialogButtonGap());
        const auto pos = ImGui::GetCursorScreenPos();
        float right = pos.x + ImGui::GetContentRegionAvail().x;
        int pressed = -1;
        for (std::size_t place = 0; place < buttons.size(); ++place) {
            const auto& dialogButton = buttons[place];
            const float width = (std::max)(DIALOG_BUTTON_MIN_WIDTH, std::ceil(textWidth(dialogButton.label) + dialogButtonPadding() * 2.0f));
            const auto box = controlBox(right - width, pos.y, width);
            if (place < boxes.size()) {
                boxes[place] = box;
            }
            right -= width + dialogButtonGap();
            ImGui::BeginDisabled(dialogButton.disabled);
            if (button(std::string(dialogButton.label).c_str(), box, dialogButton.look)) {
                pressed = static_cast<int>(place);
            }
            ImGui::EndDisabled();
        }
        ImGui::SetCursorScreenPos(pos);
        ImGui::Dummy(ImVec2(ImGui::GetContentRegionAvail().x, get().theme().controlHeight));
        return pressed;
    }

    /**
     * Begins the popup of a row, as an editor that opens on it: of a width and a height, centered on the row as far as
     * the window it is drawn in lets it, under or over the row as `popupTop` places it, padded `space4` and outlined in
     * the accent. The caller opens it with `ImGui::OpenPopupEx(id)`. Returns whether its content is drawn, which ends
     * with `ImGui::EndPopup`.
     */
    bool beginRowPopup(const ImGuiID id, const ImRect& row, const float width, const float height)
    {
        const auto& window = ImGui::GetCurrentWindow()->InnerRect;
        const float left = std::clamp(std::floor(row.GetCenter().x - width * 0.5f), window.Min.x, (std::max)(window.Min.x, window.Max.x - width));
        const float space = get().theme().space4;
        ImGui::SetNextWindowPos(ImVec2(left, popupTop(row, height, window)));
        ImGui::SetNextWindowSize(ImVec2(width, height));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(space, space));
        ImGui::PushStyleColor(ImGuiCol_Border, get().colors().accent);
        const bool shown = ImGui::BeginPopupEx(id,
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar |
                ImGuiWindowFlags_NoScrollWithMouse);
        ImGui::PopStyleColor();
        ImGui::PopStyleVar();
        return shown;
    }
}
