#include "KeyCombo.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <format>
#include <optional>
#include <ranges>
#include <utility>

namespace
{
    using f4cf::input::MODIFIER_ALT;
    using f4cf::input::MODIFIER_CONTROL;
    using f4cf::input::MODIFIER_SHIFT;

    using KeyName = std::pair<std::uint32_t, std::string_view>;

    // the keys Mods Config's menu names, as MCM's does, beside the letters, the digits, the function keys and the digits of
    // the number pad; a gamepad's are an Xbox pad's, as Fallout 4 shows them on a PC
    constexpr std::array KEY_NAMES{
        KeyName{ 8, "Backspace" },
        KeyName{ 9, "Tab" },
        KeyName{ 13, "Enter" },
        KeyName{ 16, "Shift" },
        KeyName{ 17, "Ctrl" },
        KeyName{ 18, "Alt" },
        KeyName{ 19, "Pause" },
        KeyName{ 20, "Caps Lock" },
        KeyName{ 27, "Escape" },
        KeyName{ 32, "Space" },
        KeyName{ 33, "PgUp" },
        KeyName{ 34, "PgDn" },
        KeyName{ 35, "End" },
        KeyName{ 36, "Home" },
        KeyName{ 37, "Left" },
        KeyName{ 38, "Up" },
        KeyName{ 39, "Right" },
        KeyName{ 40, "Down" },
        KeyName{ 45, "Insert" },
        KeyName{ 46, "Delete" },
        KeyName{ 106, "NumPad*" },
        KeyName{ 107, "NumPad+" },
        KeyName{ 109, "NumPad-" },
        KeyName{ 110, "NumPad." },
        KeyName{ 111, "NumPad/" },
        KeyName{ 144, "Num Lock" },
        KeyName{ 145, "Scroll Lock" },
        KeyName{ 160, "L Shift" },
        KeyName{ 161, "R Shift" },
        KeyName{ 162, "L Ctrl" },
        KeyName{ 163, "R Ctrl" },
        KeyName{ 164, "L Alt" },
        KeyName{ 165, "R Alt" },
        KeyName{ 186, ";" },
        KeyName{ 187, "=" },
        KeyName{ 188, "," },
        KeyName{ 189, "-" },
        KeyName{ 190, "." },
        KeyName{ 191, "/" },
        KeyName{ 192, "`" },
        KeyName{ 219, "[" },
        KeyName{ 220, "\\" },
        KeyName{ 221, "]" },
        KeyName{ 222, "'" },
        KeyName{ 256, "Left click" },
        KeyName{ 257, "Right click" },
        KeyName{ 258, "Mouse3" },
        KeyName{ 259, "Mouse4" },
        KeyName{ 260, "Mouse5" },
        KeyName{ 261, "Mouse6" },
        KeyName{ 262, "Mouse7" },
        KeyName{ 263, "Mouse8" },
        KeyName{ 266, "Pad DPad Up" },
        KeyName{ 267, "Pad DPad Down" },
        KeyName{ 268, "Pad DPad Left" },
        KeyName{ 269, "Pad DPad Right" },
        KeyName{ 270, "Pad Start" },
        KeyName{ 271, "Pad Back" },
        KeyName{ 272, "Pad LS" },
        KeyName{ 273, "Pad RS" },
        KeyName{ 274, "Pad LB" },
        KeyName{ 275, "Pad RB" },
        KeyName{ 276, "Pad A" },
        KeyName{ 277, "Pad B" },
        KeyName{ 278, "Pad X" },
        KeyName{ 279, "Pad Y" },
        KeyName{ 280, "Pad LT" },
        KeyName{ 281, "Pad RT" },
    };

    // the word before a gamepad button's name, so its A is not taken for the A key; left out after another pad button
    constexpr std::string_view PAD_PREFIX = "Pad ";
    constexpr std::uint32_t FIRST_GAMEPAD_BUTTON = 266;
    constexpr std::uint32_t LAST_GAMEPAD_BUTTON = 281;

    constexpr std::array<std::pair<std::uint32_t, std::string_view>, 3> MODIFIER_WORDS{ { { MODIFIER_CONTROL, "Ctrl" }, { MODIFIER_ALT, "Alt" }, { MODIFIER_SHIFT, "Shift" } } };

    /**
     * The words of the modifiers, then the names of the codes, joined by "-": a gamepad's button after another says "Pad"
     * once, as "Pad LB-A".
     */
    std::string joinedKeyNames(const std::uint32_t modifiers, const std::vector<std::uint32_t>& codes)
    {
        std::string name;
        const auto add = [&name](const std::string_view part) {
            name += name.empty() ? std::string(part) : std::format("-{}", part);
        };
        for (const auto& [bit, word] : MODIFIER_WORDS) {
            if (modifiers & bit) {
                add(word);
            }
        }
        bool afterPad = false;
        for (const auto code : codes) {
            const bool pad = code >= FIRST_GAMEPAD_BUTTON && code <= LAST_GAMEPAD_BUTTON;
            auto part = f4cf::input::keyName(code);
            if (pad && afterPad && part.starts_with(PAD_PREFIX)) {
                part.erase(0, PAD_PREFIX.size());
            }
            afterPad = pad;
            add(part);
        }
        return name;
    }

    /**
     * A text without the spaces around it.
     */
    std::string_view trimmed(std::string_view text)
    {
        while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front()))) {
            text.remove_prefix(1);
        }
        while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) {
            text.remove_suffix(1);
        }
        return text;
    }

    /**
     * The bit of a modifier's word, in any letter case; none for any other text.
     */
    std::optional<std::uint32_t> modifierOf(const std::string_view word)
    {
        for (const auto& [bit, name] : MODIFIER_WORDS) {
            if (std::ranges::equal(word, name, [](const char a, const char b) {
                    return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
                })) {
                return bit;
            }
        }
        return std::nullopt;
    }

    /**
     * A part that is a code: digits alone; none for any other.
     */
    std::optional<std::uint32_t> codeOf(const std::string_view part)
    {
        std::uint32_t code = 0;
        const auto* end = part.data() + part.size();
        const auto [read, error] = std::from_chars(part.data(), end, code);
        return !part.empty() && error == std::errc() && read == end ? std::optional(code) : std::nullopt;
    }
}

namespace f4cf::input
{
    /**
     * Reads a key binding's text as Mods Config writes it, `Ctrl+Alt+Shift+45`: words in any case, spaces ignored, the last
     * part the key's code and the codes before it held. An empty text and "0" are no key. Else why it is no key binding.
     */
    std::expected<KeyCombo, std::string> parseKeyCombo(const std::string_view text)
    {
        KeyCombo combo;
        const auto whole = trimmed(text);
        if (whole.empty()) {
            return combo;
        }
        std::vector<std::string_view> parts;
        for (const auto part : std::views::split(whole, '+')) {
            parts.push_back(trimmed(std::string_view(part.begin(), part.end())));
        }
        for (std::size_t i = 0; i < parts.size(); ++i) {
            const bool last = i + 1 == parts.size();
            if (const auto bit = modifierOf(parts[i]); bit && !last) {
                combo.modifiers |= *bit;
                continue;
            }
            const auto code = codeOf(parts[i]);
            if (!code) {
                return std::unexpected(
                    last ? std::format("it ends with \"{}\", which is no key's code", parts[i]) : std::format("\"{}\" is not Ctrl, Alt, Shift or a code", parts[i]));
            }
            if (last) {
                combo.key = *code;
            } else {
                combo.held.push_back(*code);
            }
        }
        if (combo.key == 0) {
            return KeyCombo{};
        }
        return combo;
    }

    /**
     * A key binding as its text, as Mods Config's menu writes it, so two texts of one key are the same text: the modifiers
     * first, in the order `Ctrl+Alt+Shift`, then the codes held and the key's code, with no spaces. Empty for no key.
     */
    std::string keyComboText(const KeyCombo& combo)
    {
        if (combo.key == 0) {
            return {};
        }
        std::string text;
        for (const auto& [bit, word] : MODIFIER_WORDS) {
            if (combo.modifiers & bit) {
                text += std::format("{}+", word);
            }
        }
        for (const auto held : combo.held) {
            text += std::format("{}+", held);
        }
        return text + std::format("{}", combo.key);
    }

    /**
     * The name of one key by its F4SE code, as Mods Config's menu names it, after MCM's names; a key it has no name for is
     * "Key <code>".
     */
    std::string keyName(const std::uint32_t code)
    {
        if ((code >= 'A' && code <= 'Z') || (code >= '0' && code <= '9')) {
            return std::string(1, static_cast<char>(code));
        }
        if (code >= 112 && code <= 123) {
            return std::format("F{}", code - 111);
        }
        if (code >= 96 && code <= 105) {
            return std::format("NumPad{}", code - 96);
        }
        const auto named = std::ranges::find(KEY_NAMES, code, &KeyName::first);
        return named != KEY_NAMES.end() ? std::string(named->second) : std::format("Key {}", code);
    }

    /**
     * A key binding as Mods Config's menu names it, its modifiers, the codes held and the key joined by "-": "Ctrl-Insert",
     * "Pad LB-A". Empty for no key.
     */
    std::string keyComboName(const KeyCombo& combo)
    {
        if (combo.key == 0) {
            return {};
        }
        std::vector<std::uint32_t> codes = combo.held;
        codes.push_back(combo.key);
        return joinedKeyNames(combo.modifiers, codes);
    }

    /**
     * What a box that waits for a key says of the keys held so far, before the key: "Ctrl-Shift-...", "Pad LB-...". Empty
     * while none is held.
     */
    std::string keysHeldName(const std::uint32_t modifiers, const std::vector<std::uint32_t>& held)
    {
        if (modifiers == 0 && held.empty()) {
            return {};
        }
        return joinedKeyNames(modifiers, held) + "-...";
    }
}
