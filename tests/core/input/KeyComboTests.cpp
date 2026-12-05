#include <catch2/catch_test_macros.hpp>

#include "core/input/KeyCombo.h"

using namespace f4cf::input;

TEST_CASE("KeyCombo: a key alone and with its modifiers")
{
    CHECK(parseKeyCombo("45") == KeyCombo{ .modifiers = 0, .held = {}, .key = 45 });
    CHECK(parseKeyCombo("Ctrl+45") == KeyCombo{ .modifiers = MODIFIER_CONTROL, .held = {}, .key = 45 });
    CHECK(parseKeyCombo("Ctrl+Alt+Shift+121") == KeyCombo{ .modifiers = MODIFIER_CONTROL | MODIFIER_ALT | MODIFIER_SHIFT, .held = {}, .key = 121 });
}

TEST_CASE("KeyCombo: words in any case, spaces ignored")
{
    CHECK(parseKeyCombo(" ctrl + SHIFT+ 45 ") == KeyCombo{ .modifiers = MODIFIER_CONTROL | MODIFIER_SHIFT, .held = {}, .key = 45 });
}

TEST_CASE("KeyCombo: the codes before the key are held, a gamepad's chord")
{
    CHECK(parseKeyCombo("274+276") == KeyCombo{ .modifiers = 0, .held = { 274 }, .key = 276 });
}

TEST_CASE("KeyCombo: an empty text and 0 are no key")
{
    CHECK(parseKeyCombo("") == KeyCombo{});
    CHECK(parseKeyCombo("  ") == KeyCombo{});
    CHECK(parseKeyCombo("0") == KeyCombo{});
}

TEST_CASE("KeyCombo: a text that is no key binding says why")
{
    CHECK_FALSE(parseKeyCombo("Ctrl").has_value());
    CHECK_FALSE(parseKeyCombo("Ctrl+").has_value());
    CHECK_FALSE(parseKeyCombo("Win+45").has_value());
    CHECK_FALSE(parseKeyCombo("Insert").has_value());
    CHECK_FALSE(parseKeyCombo("-45").has_value());
}

TEST_CASE("KeyCombo: named as Mods Config names it")
{
    CHECK(keyComboName({ .modifiers = MODIFIER_CONTROL, .held = {}, .key = 45 }) == "Ctrl-Insert");
    CHECK(keyComboName({ .modifiers = MODIFIER_SHIFT | MODIFIER_CONTROL | MODIFIER_ALT, .held = {}, .key = 121 }) == "Ctrl-Alt-Shift-F10");
    CHECK(keyComboName({ .modifiers = 0, .held = { 274 }, .key = 276 }) == "Pad LB-A");
    CHECK(keyComboName({ .modifiers = 0, .held = {}, .key = 'K' }) == "K");
    CHECK(keyComboName({ .modifiers = 0, .held = {}, .key = 999 }) == "Key 999");
    CHECK(keyComboName({}).empty());
}
