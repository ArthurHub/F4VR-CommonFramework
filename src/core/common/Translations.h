#pragma once

#include <cstddef>
#include <string>
#include <unordered_map>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace f4cf::common
{
    /**
     * The texts of a language, by their tokens, as the game's translation files have them: a token is a text that
     * starts with `$`, and the whole text. A loader gives it every text, as `game::loadGameTranslations()` the game's
     * own table, and a text that is a token becomes the text of the language.
     */
    class Translations
    {
    public:
        void add(std::string token, std::string text);

        [[nodiscard]] std::size_t size() const
        {
            return _texts.size();
        }

        [[nodiscard]] std::string translate(std::string text, std::string fallback = {}) const;

        // whether the language has a text for a token
        [[nodiscard]] bool has(const std::string& token) const
        {
            return _texts.contains(token);
        }

    private:
        // a token is kept as it is written, with its `$`
        std::unordered_map<std::string, std::string> _texts;
    };
}
