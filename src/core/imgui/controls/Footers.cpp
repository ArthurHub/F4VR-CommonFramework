#include "Footers.h"

#include <algorithm>

#include "Controls.h"
#include "Frames.h"

namespace
{
    // the lines a help line has room for in a footer: in the body size, and in the detail size for a text that needs more
    constexpr int HELP_BODY_LINES = 2;
    constexpr int HELP_DETAIL_LINES = 3;
}

namespace f4cf::imgui::controls
{
    /**
     * A footer from its top left, as wide as the room left: a rule in the theme's `rule` over it, and its buttons at the
     * right in their order, the last `space2` inside the right edge, `space3` apart, in the middle of its height. A
     * disabled button is drawn and not pressed. It takes its room, and gives the room at the left of the buttons, from
     * `space4` in to `space3` before the first, for a help line. Each button is a `button` target by its label.
     */
    FooterDrawn footer(const ImVec2& pos, const std::span<const FooterButton> buttons, const float height, const float buttonWidth)
    {
        const auto& theme = get().theme();
        ImGui::SetCursorScreenPos(pos);
        const float width = ImGui::GetContentRegionAvail().x;
        ImGui::GetWindowDrawList()->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + theme.frameBorderSize), ImGui::GetColorU32(get().colors().rule));

        FooterDrawn drawn;
        const float top = pos.y + (height - theme.controlHeight) * 0.5f;
        // each button's left from the right edge, each from the one at its right
        const auto leftOf = [&](const std::size_t place) {
            float left = pos.x + width - theme.space2 - buttonWidth;
            for (std::size_t after = buttons.size() - 1; after > place; --after) {
                left = left - theme.space3 - buttonWidth;
            }
            return left;
        };
        for (std::size_t place = 0; place < buttons.size(); ++place) {
            const auto& button = buttons[place];
            ImGui::BeginDisabled(button.disabled);
            if (controls::button(button.label, controlBox(leftOf(place), top, buttonWidth), button.look)) {
                drawn.pressed = static_cast<int>(place);
            }
            ImGui::EndDisabled();
        }

        const float buttonsLeft = buttons.empty() ? pos.x + width : leftOf(0);
        drawn.left = ImRect(pos.x + theme.space4, pos.y, buttonsLeft - theme.space3, pos.y + height);
        ImGui::SetCursorScreenPos(pos);
        ImGui::Dummy(ImVec2(width, height));
        return drawn;
    }

    /**
     * A help line's text in a room, as a footer's `left`: wrapped to the room's width in up to two lines of the current
     * size, the body's, or, for a text that needs more, in up to three of the theme's detail size, the last cut with an
     * ellipsis, and in the middle of the room's height. Gives the box the text takes, empty for a text with no words.
     */
    ImRect drawHelpText(const std::span<const TextPiece> pieces, const ImRect& room)
    {
        const float width = room.GetWidth();
        int lines = countTextLines(pieces, width);
        if (lines == 0) {
            return {};
        }
        const bool detail = lines > HELP_BODY_LINES;
        if (detail) {
            ImGui::PushFont(nullptr, get().theme().detailFontSize);
            lines = (std::min)(countTextLines(pieces, width), HELP_DETAIL_LINES);
        }
        const float height = static_cast<float>(lines) * ImGui::GetFontSize();
        const ImVec2 pos(room.Min.x, room.Min.y + (room.GetHeight() - height) * 0.5f);
        drawTextPieces(pieces, pos, width, lines);
        if (detail) {
            ImGui::PopFont();
        }
        return { pos, ImVec2(pos.x + width, pos.y + height) };
    }
}
