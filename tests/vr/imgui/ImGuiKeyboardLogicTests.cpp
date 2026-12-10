#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "vr/imgui/ImGuiKeyboardLogic.h"

using f4cf::imgui::internal::EditKey;
using f4cf::imgui::internal::KeyAction;
using f4cf::imgui::internal::keyAt;
using f4cf::imgui::internal::KeyboardField;
using f4cf::imgui::internal::KeyboardKey;
using f4cf::imgui::internal::KeyboardPage;
using f4cf::imgui::internal::keyboardRows;
using f4cf::imgui::internal::KeyboardTyping;
using f4cf::imgui::internal::KeyRect;
using f4cf::imgui::internal::KeyRepeat;
using f4cf::imgui::internal::KeyStroke;
using f4cf::imgui::internal::KeyStrokeQueue;
using f4cf::imgui::internal::layoutKeys;
using f4cf::imgui::internal::nearestBoundary;
using f4cf::imgui::internal::scrollToShow;
using f4cf::imgui::internal::utf8Boundaries;

namespace
{
    // e with an acute accent: two bytes
    constexpr std::string_view E_ACUTE = "\xC3\xA9";

    constexpr KeyboardPage PAGES[] = { KeyboardPage::Letters, KeyboardPage::Symbols, KeyboardPage::Accents };

    template <typename Predicate>
    const KeyboardKey& findKey(const KeyboardPage page, Predicate predicate)
    {
        const KeyboardKey* found = nullptr;
        for (const auto row : keyboardRows(page)) {
            for (const KeyboardKey& key : row) {
                if (!found && predicate(key)) {
                    found = &key;
                }
            }
        }
        REQUIRE(found != nullptr);
        return *found;
    }

    const KeyboardKey& keyWith(const KeyboardPage page, const KeyAction action)
    {
        return findKey(page, [action](const KeyboardKey& key) {
            return key.action == action;
        });
    }

    const KeyboardKey& keyLabeled(const KeyboardPage page, const std::string_view label)
    {
        return findKey(page, [label](const KeyboardKey& key) {
            return key.label == label;
        });
    }

    bool near(const float a, const float b)
    {
        return std::abs(a - b) < 0.001f;
    }

    std::string typed(const std::vector<KeyStroke>& strokes)
    {
        return strokes.size() == 1 ? strokes.front().text : std::string("<not one stroke>");
    }
}

TEST_CASE("every page has the editing keys, and no row wider than the letters'", "[imgui][keyboard]")
{
    for (const KeyboardPage page : PAGES) {
        for (const KeyAction action :
            { KeyAction::Space, KeyAction::Backspace, KeyAction::Clear, KeyAction::Left, KeyAction::Right, KeyAction::NewLine, KeyAction::Done, KeyAction::Line }) {
            CHECK(keyWith(page, action).action == action);
        }
        for (const auto row : keyboardRows(page)) {
            float units = 0.0f;
            for (const KeyboardKey& key : row) {
                units += key.units;
            }
            CHECK(units <= 15.0f);
        }
    }
}

TEST_CASE("every page has the line with the caret keys at its right on top, Enter where a PC keyboard has it, and Done at the bottom right", "[imgui][keyboard]")
{
    for (const KeyboardPage page : PAGES) {
        const auto rows = keyboardRows(page);
        REQUIRE(rows.size() == 6);
        REQUIRE(rows[0].size() == 3);
        CHECK(rows[0][0].action == KeyAction::Line);
        CHECK(rows[0][1].action == KeyAction::Left);
        CHECK(rows[0][2].action == KeyAction::Right);
        CHECK(rows[3].back().action == KeyAction::NewLine);
        CHECK(rows[5].back().action == KeyAction::Done);
    }
}

TEST_CASE("each page key shows another page", "[imgui][keyboard]")
{
    for (const KeyboardPage page : PAGES) {
        for (const auto row : keyboardRows(page)) {
            for (const KeyboardKey& key : row) {
                if (key.action == KeyAction::ToPage) {
                    CHECK(key.page != page);
                }
            }
        }
    }
}

TEST_CASE("the keys fill the area, and a key of more units spans the gaps it covers", "[imgui][keyboard]")
{
    constexpr float width = 1150.0f;
    constexpr float height = 500.0f;
    constexpr float gap = 10.0f;
    const auto keys = layoutKeys(KeyboardPage::Letters, width, height, gap);
    REQUIRE(!keys.empty());
    for (const KeyRect& rect : keys) {
        CHECK(rect.x >= -0.01f);
        CHECK(rect.y >= -0.01f);
        CHECK(rect.x + rect.width <= width + 0.01f);
        CHECK(rect.y + rect.height <= height + 0.01f);
    }
    // the line's row and the digits' row are the widest: from one edge to the other
    CHECK(std::abs(keys.front().x) < 0.01f);
    const auto& backspace = *std::ranges::find_if(keys, [](const KeyRect& rect) {
        return rect.key->action == KeyAction::Backspace;
    });
    CHECK(std::abs(backspace.x + backspace.width - width) < 0.01f);
    // a key of 2 units is two keys and the gap between them wide
    const float unit = std::ranges::find_if(keys, [](const KeyRect& rect) {
        return rect.key->label == "1";
    })->width;
    CHECK(std::abs(backspace.width - (2.0f * unit + gap)) < 0.01f);
    // the last row reaches the bottom
    CHECK(std::abs(keys.back().y + keys.back().height - height) < 0.01f);
}

TEST_CASE("a press is on the key it is on, or on the key beside the gap it is in", "[imgui][keyboard]")
{
    constexpr float gap = 10.0f;
    const auto keys = layoutKeys(KeyboardPage::Letters, 1150.0f, 500.0f, gap);
    const KeyRect& first = keys[0];
    const KeyRect& second = keys[1];
    CHECK(keyAt(keys, first.x + first.width * 0.5f, first.y + first.height * 0.5f, gap) == &first);
    // in the gap between the first two keys, either side of its middle
    const float gapMiddle = first.x + first.width + gap * 0.5f;
    CHECK(keyAt(keys, gapMiddle - 1.0f, first.y + 1.0f, gap) == &first);
    CHECK(keyAt(keys, gapMiddle + 1.0f, first.y + 1.0f, gap) == &second);
    CHECK(keyAt(keys, -50.0f, 10.0f, gap) == nullptr);
    CHECK(keyAt(keys, 10.0f, 600.0f, gap) == nullptr);
}

TEST_CASE("a letter is typed small, and capital with Shift, for one character", "[imgui][keyboard]")
{
    KeyboardTyping typing;
    const KeyboardKey& a = keyLabeled(KeyboardPage::Letters, "a");
    CHECK(typed(typing.press(a)) == "a");
    typing.press(keyWith(KeyboardPage::Letters, KeyAction::Shift));
    CHECK(typing.shift());
    CHECK(typing.isOn(keyWith(KeyboardPage::Letters, KeyAction::Shift)));
    CHECK(typing.labelOf(a) == "A");
    CHECK(typed(typing.press(a)) == "A");
    CHECK(!typing.shift());
    CHECK(typed(typing.press(a)) == "a");
}

TEST_CASE("Caps shifts every letter until it is pressed again, and Shift with Caps types a small one", "[imgui][keyboard]")
{
    KeyboardTyping typing;
    const KeyboardKey& a = keyLabeled(KeyboardPage::Letters, "a");
    const KeyboardKey& caps = keyWith(KeyboardPage::Letters, KeyAction::Caps);
    typing.press(caps);
    CHECK(typed(typing.press(a)) == "A");
    CHECK(typed(typing.press(a)) == "A");
    typing.press(keyWith(KeyboardPage::Letters, KeyAction::Shift));
    CHECK(typed(typing.press(a)) == "a");
    typing.press(caps);
    CHECK(typed(typing.press(a)) == "a");
}

TEST_CASE("Caps does not shift a digit, and Shift types its symbol", "[imgui][keyboard]")
{
    KeyboardTyping typing;
    const KeyboardKey& one = keyLabeled(KeyboardPage::Letters, "1");
    typing.press(keyWith(KeyboardPage::Letters, KeyAction::Caps));
    CHECK(typed(typing.press(one)) == "1");
    typing.press(keyWith(KeyboardPage::Letters, KeyAction::Shift));
    CHECK(typed(typing.press(one)) == "!");
}

TEST_CASE("an accented letter is typed capital with Shift", "[imgui][keyboard]")
{
    KeyboardTyping typing;
    const KeyboardKey& eAcute = keyLabeled(KeyboardPage::Accents, "\xC3\xA9");
    CHECK(typed(typing.press(eAcute)) == "\xC3\xA9");
    typing.press(keyWith(KeyboardPage::Accents, KeyAction::Shift));
    CHECK(typed(typing.press(eAcute)) == "\xC3\x89");
}

TEST_CASE("a page key shows its page, and a space lets go of Shift", "[imgui][keyboard]")
{
    KeyboardTyping typing;
    CHECK(typing.page() == KeyboardPage::Letters);
    typing.press(keyLabeled(KeyboardPage::Letters, "?123"));
    CHECK(typing.page() == KeyboardPage::Symbols);
    typing.press(keyLabeled(KeyboardPage::Symbols, "abc"));
    CHECK(typing.page() == KeyboardPage::Letters);

    typing.press(keyWith(KeyboardPage::Letters, KeyAction::Shift));
    CHECK(typed(typing.press(keyWith(KeyboardPage::Letters, KeyAction::Space))) == " ");
    CHECK(!typing.shift());
}

TEST_CASE("the editing keys are key strokes, and Clear selects all and then deletes", "[imgui][keyboard]")
{
    KeyboardTyping typing;
    using Strokes = std::vector<KeyStroke>;
    CHECK(typing.press(keyWith(KeyboardPage::Letters, KeyAction::Backspace)) == Strokes{ { .keys = { EditKey::Backspace } } });
    CHECK(typing.press(keyWith(KeyboardPage::Letters, KeyAction::Left)) == Strokes{ { .keys = { EditKey::Left } } });
    CHECK(typing.press(keyWith(KeyboardPage::Letters, KeyAction::Right)) == Strokes{ { .keys = { EditKey::Right } } });
    CHECK(typing.press(keyWith(KeyboardPage::Letters, KeyAction::Clear)) == Strokes{ { .keys = { EditKey::Ctrl, EditKey::A } }, { .keys = { EditKey::Backspace } } });
    CHECK(typing.press(keyWith(KeyboardPage::Letters, KeyAction::Done)) == Strokes{ { .keys = { EditKey::Enter } } });
    CHECK(typing.press(keyWith(KeyboardPage::Letters, KeyAction::Line)).empty());
}

TEST_CASE("Enter does nothing on a one-line field, and Done leaves a field as ImGui's flags have it", "[imgui][keyboard]")
{
    using Strokes = std::vector<KeyStroke>;
    const KeyboardKey& enter = keyWith(KeyboardPage::Letters, KeyAction::NewLine);
    KeyboardTyping typing;
    CHECK(!typing.isEnabled(enter));
    CHECK(typing.press(enter).empty());
    CHECK(typing.done() == Strokes{ { .keys = { EditKey::Enter } } });

    typing.setField(KeyboardField{ .multiline = true });
    CHECK(typing.isEnabled(enter));
    CHECK(typing.press(enter) == Strokes{ { .keys = { EditKey::Enter } } });
    CHECK(typing.done() == Strokes{ { .keys = { EditKey::Ctrl, EditKey::Enter } } });

    typing.setField(KeyboardField{ .multiline = true, .ctrlEnterForNewLine = true });
    CHECK(typing.press(enter) == Strokes{ { .keys = { EditKey::Ctrl, EditKey::Enter } } });
    CHECK(typing.done() == Strokes{ { .keys = { EditKey::Enter } } });

    // a reset for the next field keeps the field's kind, which is set for each field
    typing.reset();
    CHECK(typing.isEnabled(enter));
}

TEST_CASE("the numeric page is a numpad's digits, 7 8 9 on top, with the editing keys at the right and the line on top", "[imgui][keyboard]")
{
    const auto rows = keyboardRows(KeyboardPage::Numeric);
    REQUIRE(rows.size() == 5);
    const auto labels = [](const std::span<const KeyboardKey> row) {
        std::vector<std::string_view> found;
        for (const KeyboardKey& key : row) {
            found.push_back(key.label);
        }
        return found;
    };
    CHECK(rows[0][0].action == KeyAction::Line);
    CHECK(rows[0][1].action == KeyAction::Left);
    CHECK(rows[0][2].action == KeyAction::Right);
    CHECK(labels(rows[1]) == std::vector<std::string_view>{ "7", "8", "9", "Backspace" });
    CHECK(labels(rows[2]) == std::vector<std::string_view>{ "4", "5", "6", "Clear" });
    CHECK(labels(rows[3]) == std::vector<std::string_view>{ "1", "2", "3", "-" });
    CHECK(labels(rows[4]) == std::vector<std::string_view>{ "0", ".", "Done" });
    // every row as wide, so the columns line up
    for (const auto row : rows) {
        float units = 0.0f;
        for (const KeyboardKey& key : row) {
            units += key.units;
        }
        CHECK(near(units, 8.0f));
    }
    // no page key: the field takes nothing the other pages type
    for (const auto row : rows) {
        for (const KeyboardKey& key : row) {
            CHECK(key.action != KeyAction::ToPage);
        }
    }
}

TEST_CASE("a field that takes a number has the numeric page, and a text field the letters", "[imgui][keyboard]")
{
    KeyboardTyping typing;
    typing.setField(KeyboardField{ .number = true });
    CHECK(typing.page() == KeyboardPage::Numeric);
    typing.reset();
    CHECK(typing.page() == KeyboardPage::Numeric);

    typing.setField(KeyboardField{});
    CHECK(typing.page() == KeyboardPage::Letters);
    // a text field keeps the page it is on
    typing.press(keyLabeled(KeyboardPage::Letters, "?123"));
    typing.setField(KeyboardField{});
    CHECK(typing.page() == KeyboardPage::Symbols);
}

TEST_CASE("the point is pressed only in a field with decimals, and the minus only where a negative is taken", "[imgui][keyboard]")
{
    const KeyboardKey& point = keyLabeled(KeyboardPage::Numeric, ".");
    const KeyboardKey& minus = keyLabeled(KeyboardPage::Numeric, "-");
    const KeyboardKey& seven = keyLabeled(KeyboardPage::Numeric, "7");
    KeyboardTyping typing;
    typing.setField(KeyboardField{ .number = true });
    CHECK(typing.isEnabled(point));
    CHECK(typing.isEnabled(minus));
    CHECK(typed(typing.press(minus)) == "-");
    CHECK(typed(typing.press(point)) == ".");
    CHECK(typed(typing.press(seven)) == "7");

    typing.setField(KeyboardField{ .number = true, .decimals = false, .negatives = false });
    CHECK_FALSE(typing.isEnabled(point));
    CHECK_FALSE(typing.isEnabled(minus));
    CHECK(typing.isEnabled(seven));
    CHECK(typing.isEnabled(keyWith(KeyboardPage::Numeric, KeyAction::Done)));
}

TEST_CASE("the numeric page's keys fill its area: four columns, the 0 two of them wide", "[imgui][keyboard]")
{
    constexpr float width = 530.0f;
    constexpr float height = 362.0f;
    constexpr float gap = 9.0f;
    const auto keys = layoutKeys(KeyboardPage::Numeric, width, height, gap);
    const auto rectOf = [&keys](const std::string_view label) {
        return *std::ranges::find_if(keys, [label](const KeyRect& rect) {
            return rect.key->label == label;
        });
    };
    const KeyRect seven = rectOf("7");
    const KeyRect zero = rectOf("0");
    const KeyRect backspace = rectOf("Backspace");
    CHECK(near(seven.x, 0.0f));
    CHECK(near(backspace.x + backspace.width, width));
    CHECK(near(zero.width, 2.0f * seven.width + gap));
    CHECK(near(rectOf("Done").x, backspace.x));
    CHECK(near(keys.back().y + keys.back().height, height));
}

TEST_CASE("Backspace and the caret keys repeat, and the others do not", "[imgui][keyboard]")
{
    CHECK(keyWith(KeyboardPage::Letters, KeyAction::Backspace).repeats());
    CHECK(keyWith(KeyboardPage::Letters, KeyAction::Left).repeats());
    CHECK(keyWith(KeyboardPage::Letters, KeyAction::Right).repeats());
    CHECK(!keyWith(KeyboardPage::Letters, KeyAction::Clear).repeats());
    CHECK(!keyLabeled(KeyboardPage::Letters, "a").repeats());
}

TEST_CASE("reset goes back to the letters with Shift and Caps off", "[imgui][keyboard]")
{
    KeyboardTyping typing;
    typing.press(keyWith(KeyboardPage::Letters, KeyAction::Caps));
    typing.press(keyWith(KeyboardPage::Letters, KeyAction::Shift));
    typing.press(keyLabeled(KeyboardPage::Letters, "?123"));
    typing.reset();
    CHECK(typing.page() == KeyboardPage::Letters);
    CHECK(!typing.shift());
    CHECK(!typing.caps());
}

TEST_CASE("a held key fires as it is pressed, then after the delay at the interval", "[imgui][keyboard]")
{
    // a binary fraction, so the delay is reached exactly
    constexpr float frame = 1.0f / 64.0f;
    KeyRepeat repeat;
    CHECK(repeat.update(true, frame) == 1);
    int fired = 0;
    // up to the frame before the delay ends
    for (int i = 0; i < 31; ++i) {
        fired += repeat.update(true, frame);
    }
    CHECK(fired == 0);
    CHECK(repeat.update(true, frame) == 1);
    // a second more: one every 50 ms
    fired = 0;
    for (int i = 0; i < 64; ++i) {
        fired += repeat.update(true, frame);
    }
    CHECK(fired >= 19);
    CHECK(fired <= 21);

    // let go and pressed again: at once, and then the delay again
    CHECK(repeat.update(false, frame) == 0);
    CHECK(repeat.update(true, frame) == 1);
    CHECK(repeat.update(true, frame) == 0);
}

TEST_CASE("the strokes are given one a frame, keys pressed in one and let go of in the next", "[imgui][keyboard]")
{
    KeyStrokeQueue queue;
    queue.push({ .text = "a" });
    queue.push({ .keys = { EditKey::Ctrl, EditKey::A } });
    queue.push({ .keys = { EditKey::Backspace } });

    auto input = queue.next();
    CHECK(input.text == "a");
    CHECK(input.pressed.empty());

    input = queue.next();
    CHECK(input.text.empty());
    CHECK(input.pressed == std::vector{ EditKey::Ctrl, EditKey::A });

    // let go of with the modifier last, and nothing else in that frame
    input = queue.next();
    CHECK(input.released == std::vector{ EditKey::A, EditKey::Ctrl });
    CHECK(input.pressed.empty());

    input = queue.next();
    CHECK(input.pressed == std::vector{ EditKey::Backspace });
    input = queue.next();
    CHECK(input.released == std::vector{ EditKey::Backspace });
    CHECK(queue.empty());
    CHECK(queue.next().empty());
}

TEST_CASE("cleared, the strokes not given are dropped, and a key down is still let go of", "[imgui][keyboard]")
{
    KeyStrokeQueue queue;
    queue.push({ .keys = { EditKey::Backspace } });
    queue.push({ .text = "a" });
    CHECK(queue.next().pressed == std::vector{ EditKey::Backspace });
    queue.clear();
    CHECK(queue.next().released == std::vector{ EditKey::Backspace });
    CHECK(queue.next().empty());
}

TEST_CASE("a caret can be before each character and at the end", "[imgui][keyboard]")
{
    const std::string text = std::string("a") + std::string(E_ACUTE) + "b";
    CHECK(utf8Boundaries(text) == std::vector<std::size_t>{ 0, 1, 3, 4 });
    CHECK(utf8Boundaries("") == std::vector<std::size_t>{ 0 });
}

TEST_CASE("a press on the text puts the caret at the nearest place", "[imgui][keyboard]")
{
    const std::vector<float> places = { 0.0f, 10.0f, 22.0f, 30.0f };
    CHECK(nearestBoundary(places, -5.0f) == 0);
    CHECK(nearestBoundary(places, 4.0f) == 0);
    CHECK(nearestBoundary(places, 6.0f) == 1);
    CHECK(nearestBoundary(places, 27.0f) == 3);
    CHECK(nearestBoundary(places, 100.0f) == 3);
    CHECK(nearestBoundary({}, 5.0f) == 0);
}

TEST_CASE("the text scrolls as little as shows the caret, and never past its end", "[imgui][keyboard]")
{
    // fits: no scroll
    CHECK(near(scrollToShow(0.0f, 50.0f, 100.0f, 80.0f), 0.0f));
    // the caret past the right edge: the view's right edge is at the caret
    CHECK(near(scrollToShow(0.0f, 150.0f, 100.0f, 200.0f), 50.0f));
    // the caret before the left edge: the view starts at the caret
    CHECK(near(scrollToShow(80.0f, 20.0f, 100.0f, 200.0f), 20.0f));
    // the caret in view: the scroll stays
    CHECK(near(scrollToShow(30.0f, 60.0f, 100.0f, 200.0f), 30.0f));
    // the text got shorter: no room is left after its end
    CHECK(near(scrollToShow(90.0f, 120.0f, 100.0f, 120.0f), 20.0f));
}
