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
     *     common::Texts::get().load("MyMod", *common::getEmbeddedResourceAsStringIfExists(IDR_STRINGS), game::gameLanguage());
     *     controls::text(common::text("footer.save"));
     *     common::formatText("changes.count", count);
     *
     * Before a load it has the framework's English only. Loaded and read on the game thread.
     */
    class Texts
    {
    public:
        static Texts& get();

        static std::filesystem::path translationsFolder()
        {
            return std::filesystem::path("Data") / "Interface" / "Translations";
        }

        void load(std::string_view name, std::string_view modEnglish, std::string_view language, const std::filesystem::path& folder = translationsFolder());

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
}
