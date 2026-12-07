#pragma once

#include <filesystem>
#include <string>
#include <string_view>

#include "core/common/Strings.h"

namespace f4cf::common
{
    /**
     * The texts the player sees of the mod and of the framework, which exist once, in the language loaded:
     *
     *     common::Texts::get().load(Version::PROJECT, game::gameLanguage());
     *     controls::text(common::text("footer.save"));
     *     common::formatText("changes.count", count);
     *
     * Before a load it has the framework's English only. Where Mods Config FO4 VR is installed, its menu's language beats
     * the one a load gives, which the framework's client of it sets, and loads again as the player picks another.
     * Loaded and read on the game thread.
     */
    class Texts
    {
    public:
        static Texts& get();

        static std::filesystem::path translationsFolder()
        {
            return std::filesystem::path("Data") / "Interface" / "Translations";
        }

        void load(std::string_view name, std::string_view language, const std::filesystem::path& folder = translationsFolder());
        void reload();

        // whether a load was made: before it, the framework's English only
        [[nodiscard]] bool isLoaded() const
        {
            return _loaded;
        }

        // Internal: the framework's client of Mods Config FO4 VR calls it, and the menu for its own texts.
        bool setMenuLanguage(std::string_view language);

        // the language loaded, lower case: "en" before a load
        [[nodiscard]] const std::string& language() const
        {
            return _language;
        }

        [[nodiscard]] const Strings& strings() const
        {
            return _strings;
        }

        [[nodiscard]] bool has(const std::string_view key) const
        {
            return _strings.has(key);
        }

        [[nodiscard]] std::string text(const std::string_view key) const
        {
            return _strings.get(key);
        }

        template <typename... Args>
        [[nodiscard]] std::string format(const std::string_view key, const Args&... args) const
        {
            return _strings.format(key, args...);
        }

    private:
        Texts();

        Strings _strings;
        std::string _language = "en";

        // what the last load was given, which a reload loads again
        std::string _name;
        std::filesystem::path _folder;
        bool _loaded = false;

        // Mods Config FO4 VR's menu's language, lower case, which a load takes over the one it is given: empty for none
        std::string _menuLanguage;
    };

    /**
     * The text of a key in the language loaded: the facade of Texts::text.
     */
    inline std::string text(const std::string_view key)
    {
        return Texts::get().text(key);
    }

    /**
     * The text of a key with the arguments put in its placeholders: the facade of Texts::format.
     */
    template <typename... Args>
    std::string formatText(const std::string_view key, const Args&... args)
    {
        return Texts::get().format(key, args...);
    }

    /**
     * The text of a plural by a count: `<key>.one` for 1 and `<key>.other` for any other count, with the arguments put
     * in, the count among them where the text shows it: `pluralText(key, n, n)`. The texts check
     * (F4CF::test_texts) reads `pluralText("<key>"` as a use of both keys, so the key is written whole there.
     */
    template <typename... Args>
    std::string pluralText(const std::string_view key, const std::size_t count, const Args&... args)
    {
        return Texts::get().format(std::string(key) + (count == 1 ? ".one" : ".other"), args...);
    }
}
