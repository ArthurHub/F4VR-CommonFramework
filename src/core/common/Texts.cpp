#include "Texts.h"

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <optional>
#include <sstream>

#include "core/render/CjkFonts.h"

namespace f4cf::common::internal
{
    // data/strings/f4cf_en.txt, embedded by the build (cmake/embed-binary.cmake)
    extern const std::uint8_t FRAMEWORK_STRINGS_EN[];
    extern const std::size_t FRAMEWORK_STRINGS_EN_SIZE;
}

namespace f4cf::common
{
    namespace
    {
#ifdef ENABLE_FALLOUT_VR
        constexpr bool FLAT = false;
#else
        constexpr bool FLAT = true;
#endif

        std::string_view frameworkEnglish()
        {
            return { reinterpret_cast<const char*>(internal::FRAMEWORK_STRINGS_EN), internal::FRAMEWORK_STRINGS_EN_SIZE };
        }

        /**
         * A file's bytes, or none when it cannot be read.
         */
        std::optional<std::string> readFile(const std::filesystem::path& path)
        {
            std::error_code error;
            if (!std::filesystem::is_regular_file(path, error)) {
                return std::nullopt;
            }
            std::ifstream file(path, std::ios::binary);
            if (!file) {
                return std::nullopt;
            }
            std::ostringstream bytes;
            bytes << file.rdbuf();
            return bytes.str();
        }

        /**
         * A language as its files are named: lower case, and "en" for none.
         */
        std::string normalizedLanguage(const std::string_view language)
        {
            std::string normalized;
            for (const auto c : language) {
                normalized += static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
            }
            return normalized.empty() ? "en" : normalized;
        }
    }

    Texts& Texts::get()
    {
        static Texts instance;
        return instance;
    }

    /**
     * The framework's English only, so the framework's controls have their texts in a mod that loads none.
     */
    Texts::Texts()
        : _strings(FLAT)
    {
        _strings.addFile(frameworkEnglish());
    }

    /**
     * Loads the texts of a language in place of the ones loaded, each file a layer looked up before the next:
     * `<name>_<language>.txt` and `<name>_en.txt` of the folder, where they are, then the framework's embedded English.
     * The mod's English is that `<name>_en.txt` alone, which its build writes into the game: a key no file has shows as
     * its token. A regional language with no file of its own, as `esmx`, reads the file of its first two letters. A file
     * on disk logs the keys it misses against the ones after it, for a translator. The language is Mods Config FO4 VR's
     * menu's, where the framework's client of it set one, and else the one given.
     */
    void Texts::load(const std::string_view name, const std::string_view language, const std::filesystem::path& folder)
    {
        const auto normalized = normalizedLanguage(_menuLanguage.empty() ? language : std::string_view(_menuLanguage));
        Strings strings(FLAT);
        std::vector<std::filesystem::path> diskFiles;
        const auto addDiskFile = [&](const std::string_view fileLanguage) {
            const auto path = folder / std::format("{}_{}.txt", name, fileLanguage);
            const auto bytes = readFile(path);
            if (bytes) {
                strings.addFile(*bytes);
                diskFiles.push_back(path);
            } else if (fileLanguage != "en") {
                logger::info("No translation file '{}'", path.string());
            }
            return bytes.has_value();
        };
        if (normalized != "en" && !addDiskFile(normalized)) {
            // a regional language with no file of its own reads its language's, as the game's esmx reads es
            if (const auto base = normalized.substr(0, 2); normalized.size() > 2 && base != "en") {
                addDiskFile(base);
            }
        }
        if (!addDiskFile("en")) {
            logger::warn("No English texts '{}': the mod's texts show as their keys", (folder / std::format("{}_en.txt", name)).string());
        }
        strings.addFile(frameworkEnglish());

        for (std::size_t layer = 0; layer < diskFiles.size(); ++layer) {
            const auto missing = strings.missingKeys(layer);
            if (missing.empty()) {
                logger::info("Loaded the texts of '{}'", diskFiles[layer].string());
                continue;
            }
            logger::info("Loaded the texts of '{}', which misses {} keys: they are shown from the next file", diskFiles[layer].string(), missing.size());
            if (logger::isDebugEnabled()) {
                for (const auto& key : missing) {
                    logger::debug("  missing: {}", key);
                }
            }
        }

        _strings = std::move(strings);
        _language = normalized;
        // the CJK fonts the text falls back to put the language's Han shapes first
        render::internal::CjkFonts::get().setLanguage(_language);
        logger::info("Texts of '{}' loaded in '{}': {} texts in {} files", name, _language, _strings.size(), _strings.layers());
        _name = name;
        _folder = folder;
        _loaded = true;
    }

    /**
     * Loads again what the last load was given, in the menu's language as it is now. Nothing before a load.
     */
    void Texts::reload()
    {
        if (!_loaded) {
            return;
        }
        // load() writes what it is given into these, so it is given copies
        const std::string name = _name;
        const std::filesystem::path folder = _folder;
        load(name, _language, folder);
    }

    /**
     * Sets Mods Config FO4 VR's menu's language, which each load takes from now on over the one it is given: empty for
     * none. Returns whether it changed it, which the caller loads the texts again for.
     */
    bool Texts::setMenuLanguage(const std::string_view language)
    {
        const auto normalized = language.empty() ? std::string() : normalizedLanguage(language);
        if (normalized == _menuLanguage) {
            return false;
        }
        _menuLanguage = normalized;
        return true;
    }
}
