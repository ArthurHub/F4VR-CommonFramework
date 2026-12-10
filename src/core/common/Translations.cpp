#include "Translations.h"

#include <utility>

namespace f4cf::common
{
    /**
     * Adds the text of a token. The first text of a token is kept.
     */
    void Translations::add(std::string token, std::string text)
    {
        _texts.try_emplace(std::move(token), std::move(text));
    }

    /**
     * The text to show for a text: one that starts with `$` is a token, which becomes the text of the language. With
     * none it is the fallback, where one is given, and else stays as it is written, as the game's menus and MCM show it.
     */
    std::string Translations::translate(std::string text, std::string fallback) const
    {
        if (!text.starts_with('$')) {
            return text;
        }
        if (const auto found = _texts.find(text); found != _texts.end()) {
            return found->second;
        }
        return fallback.empty() ? text : fallback;
    }
}
