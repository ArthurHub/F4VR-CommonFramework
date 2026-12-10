#include "GameTranslations.h"

#include "GameUtils.h"

namespace
{
    /**
     * A translation table string as UTF-8, by the width its pool entry has: a plugin can add a narrow string to the
     * table (Fallout 4 Cheat Menu's keys are), which is read as the UTF-8 it was written in, not as UTF-16.
     */
    std::optional<std::string> toUtf8(const RE::BSFixedStringWCS& a_string)
    {
        const auto entry = a_string.entry() ? a_string.entry()->leaf() : nullptr;
        if (!entry) {
            return std::string();
        }
        if (entry->wide()) {
            return F4SE::stl::utf16_to_utf8({ entry->u16(), entry->length() });
        }
        return std::string(entry->u8(), entry->length());
    }
}

namespace f4cf::game
{
    /**
     * A copy of the game's translation table, which its menus translate a `$` token with: the game's own texts, and the
     * translation file F4SE adds for every enabled plugin, in the language the game is set to. It is not kept up to date.
     * Trap: a mod without a plugin can add its own file on F4SE's kGameLoaded, which F4SE sends to the plugins in their
     * load order, so a copy taken in `onGameLoaded` can miss them: take it in the first `onFrameUpdate` after it.
     */
    common::Translations loadGameTranslations()
    {
        common::Translations translations;
        const auto manager = RE::BSScaleformManager::GetSingleton();
        const auto state = manager && manager->loader ? manager->loader->GetStateAddRef(RE::Scaleform::GFx::State::StateType::kTranslator) : nullptr;
        if (!state) {
            logger::warn("The game's translation table is not found: '$' texts are shown as they are written");
            return translations;
        }

        for (const auto& entry : static_cast<RE::BSScaleformTranslator*>(state)->translator.translationMap) {
            auto token = toUtf8(entry.first);
            auto text = toUtf8(entry.second);
            if (token && text) {
                translations.add(std::move(*token), std::move(*text));
            }
        }
        state->Release();

        logger::info("Loaded {} texts of the game's translation table", translations.size());
        return translations;
    }

    /**
     * The game's language, as its translation files are named: `sLanguage` of the game's INI, lower case ("en", "fr",
     * "ptbr"), and "en" where the game has none.
     */
    std::string gameLanguage()
    {
        const auto setting = getIniSetting("sLanguage:General");
        if (!setting || setting->GetType() != RE::Setting::SETTING_TYPE::kString) {
            return "en";
        }
        std::string language;
        for (const auto c : setting->GetString()) {
            language += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        return language.empty() ? "en" : language;
    }
}
