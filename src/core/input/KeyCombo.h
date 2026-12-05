#pragma once

#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <vector>

// A key a mod reads on flat, as Mods Config's `keyBinding` row of `valueType` string writes it: `Ctrl+Shift+45`, the
// modifiers' words, then the codes held before the key, then the key's code, each an F4SE code (a key's virtual-key code,
// a mouse button from 256, a gamepad button from 266). Plain std, so it is unit tested. A config reads it with
// `getKeyComboValue`, and flat's `game::GameInput::wasPressed(combo)` matches it. `keyComboText` writes it back, and
// `keyName`, `keyComboName` and `keysHeldName` name it as the menu shows it.

namespace f4cf::input
{
    // the Shift, Ctrl and Alt held with a key, as MCM's bits, which `game::GameInput::KeyPress::modifiers` has too
    inline constexpr std::uint32_t MODIFIER_SHIFT = 1 << 0;
    inline constexpr std::uint32_t MODIFIER_CONTROL = 1 << 1;
    inline constexpr std::uint32_t MODIFIER_ALT = 1 << 2;

    /**
     * A key with the modifiers held as it goes down and the codes held before it, a gamepad's chord. A key of 0 is none.
     */
    struct KeyCombo
    {
        std::uint32_t modifiers = 0;
        std::vector<std::uint32_t> held;
        std::uint32_t key = 0;

        bool operator==(const KeyCombo&) const = default;
    };

    std::expected<KeyCombo, std::string> parseKeyCombo(std::string_view text);
    std::string keyComboText(const KeyCombo& combo);
    std::string keyName(std::uint32_t code);
    std::string keyComboName(const KeyCombo& combo);
    std::string keysHeldName(std::uint32_t modifiers, const std::vector<std::uint32_t>& held);
}
