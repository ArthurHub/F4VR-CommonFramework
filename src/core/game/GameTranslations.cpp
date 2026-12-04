#include "GameTranslations.h"

namespace f4cf::game
{
    /**
     * A copy of the game's translation table, which its menus translate a `$` token with: the game's own texts, and the
     * translation file F4SE adds for every enabled plugin, in the language the game is set to. The table is filled as
     * the game starts, so a copy taken from `onGameLoaded` on has every text; it is not kept up to date after.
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
            auto token = F4SE::stl::utf16_to_utf8(entry.first);
            auto text = F4SE::stl::utf16_to_utf8(entry.second);
            if (token && text) {
                translations.add(std::move(*token), std::move(*text));
            }
        }
        state->Release();

        logger::info("Loaded {} texts of the game's translation table", translations.size());
        return translations;
    }
}
