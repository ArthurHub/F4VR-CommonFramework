#include "TextsChecks.h"

#include <algorithm>
#include <cstdint>
#include <format>
#include <fstream>
#include <map>
#include <ranges>
#include <regex>
#include <set>
#include <sstream>

#include "core/common/Strings.h"

namespace f4cf::common::internal
{
    extern const std::uint8_t FRAMEWORK_STRINGS_EN[];
    extern const std::size_t FRAMEWORK_STRINGS_EN_SIZE;
}

namespace f4cf::test
{
    namespace
    {
        std::string readFile(const std::filesystem::path& path)
        {
            std::ostringstream text;
            text << std::ifstream(path, std::ios::binary).rdbuf();
            return text.str();
        }

        /**
         * A texts file's texts by key, read as the game's Texts reads them.
         */
        std::map<std::string, std::string> textsOf(const std::string_view bytes)
        {
            std::map<std::string, std::string> texts;
            for (auto& [key, text] : common::readTextsFile(bytes)) {
                texts.emplace(std::move(key), std::move(text));
            }
            return texts;
        }

        /**
         * The parts of a text a translation keeps, sorted: each value the code puts in, `{}` by its place so a
         * translation may write `{1} {0}` to reorder them, a named one as `{clientState:modVersion}` with its format,
         * and each HTML tag.
         */
        std::string keptParts(const std::string& text)
        {
            static const std::regex part(R"re(\{([0-9]*|[A-Za-z]+)(:[^{}]*)?\}|<[^<>]+>)re");
            std::vector<std::string> parts;
            std::size_t next = 0;
            for (std::sregex_iterator it(text.begin(), text.end(), part), end; it != end; ++it) {
                if (it->str().starts_with('<')) {
                    parts.push_back(it->str());
                    continue;
                }
                std::string place = (*it)[1];
                if (place.empty()) {
                    place = std::to_string(next++);
                }
                parts.push_back("{" + place + std::string((*it)[2]) + "}");
            }
            std::ranges::sort(parts);
            std::string joined;
            for (const auto& item : parts) {
                joined += joined.empty() ? item : " " + item;
            }
            return joined;
        }

        /**
         * The first part of a key, before its first dot: the area of the mod it is of.
         */
        std::string areaOf(const std::string& key)
        {
            return key.substr(0, key.find('.'));
        }
    }

    /**
     * The translations beside a mod's English file `<Name>_en.txt`: each `<Name>_<language>.txt` of a language of
     * letters alone, sorted, as the build writes them into the game. `<Name>_Other_en.txt` is another set's file.
     */
    std::vector<std::filesystem::path> translationFiles(const std::filesystem::path& modEnglish)
    {
        const auto englishName = modEnglish.filename().string();
        if (!englishName.ends_with("_en.txt")) {
            return {};
        }
        const auto prefix = englishName.substr(0, englishName.size() - 6);
        static const std::regex language("[A-Za-z]+");
        std::vector<std::filesystem::path> files;
        std::error_code error;
        for (const auto& entry : std::filesystem::directory_iterator(modEnglish.parent_path(), error)) {
            const auto name = entry.path().filename().string();
            if (!entry.is_regular_file() || !name.starts_with(prefix) || !name.ends_with(".txt")) {
                continue;
            }
            const auto code = name.substr(prefix.size(), name.size() - prefix.size() - 4);
            if (code != "en" && std::regex_match(code, language)) {
                files.push_back(entry.path());
            }
        }
        std::ranges::sort(files);
        return files;
    }

    /**
     * Each translation beside a mod's English file (translationFiles) against the English of the mod and of the
     * framework: every key is in it with a text, it has no other key, and each text keeps the English one's values and
     * HTML tags (`{}`, `{1}`, `{clientState:...}`, `<b>`). A file is read as the game reads it, UTF-8 or UTF-16.
     */
    std::vector<std::string> translationProblems(const std::filesystem::path& modEnglish)
    {
        std::vector<std::string> problems;
        if (!std::filesystem::is_regular_file(modEnglish)) {
            problems.push_back(std::format("{}: no such file", modEnglish.string()));
            return problems;
        }
        auto english = textsOf(readFile(modEnglish));
        english.merge(textsOf({ reinterpret_cast<const char*>(common::internal::FRAMEWORK_STRINGS_EN), common::internal::FRAMEWORK_STRINGS_EN_SIZE }));

        for (const auto& path : translationFiles(modEnglish)) {
            const auto file = path.filename().string();
            const auto translated = textsOf(readFile(path));
            for (const auto& [key, text] : english) {
                const auto found = translated.find(key);
                if (found == translated.end()) {
                    problems.push_back(std::format("{}: misses {}", file, key));
                } else if (found->second.find_first_not_of(" \t") == std::string::npos) {
                    problems.push_back(std::format("{}: {} is empty", file, key));
                } else if (const auto parts = keptParts(text); keptParts(found->second) != parts) {
                    problems.push_back(std::format("{}: {} does not keep the English text's values and tags: {}", file, key, parts));
                }
            }
            for (const auto& key : translated | std::views::keys) {
                if (!english.contains(key)) {
                    problems.push_back(std::format("{}: {} is no key of the English", file, key));
                }
            }
        }
        return problems;
    }

    /**
     * The files under a folder, at any depth, whose name ends with one of the endings (`.cpp`, `.h`, `spec.json`),
     * sorted.
     */
    std::vector<std::filesystem::path> filesUnder(const std::filesystem::path& folder, const std::initializer_list<std::string_view> endings)
    {
        std::vector<std::filesystem::path> files;
        for (const auto& entry : std::filesystem::recursive_directory_iterator(folder)) {
            const auto name = entry.path().filename().string();
            if (entry.is_regular_file() && std::ranges::any_of(endings, [&name](const std::string_view ending) {
                    return name.ends_with(ending);
                })) {
                files.push_back(entry.path());
            }
        }
        std::ranges::sort(files);
        return files;
    }

    /**
     * The keys the files show against the mod's English (not the framework's), both ways: a key the code shows is in
     * the English, and each key of the English is shown. A key is written whole in a file, as a string literal of an
     * area the English has (`"footer.save"`, `"$footer.save"` as a `$` token). A plural function's key needs `.one` and
     * `.other`, and an English `<key>.flat` is shown where its key is.
     */
    std::vector<std::string> codeKeyProblems(const std::filesystem::path& modEnglish, const std::vector<std::filesystem::path>& files, const CodeKeysOptions& options)
    {
        std::vector<std::string> problems;
        std::set<std::string> english;
        std::set<std::string> areas;
        for (const auto& key : textsOf(readFile(modEnglish)) | std::views::keys) {
            english.insert(key);
            areas.insert(areaOf(key));
        }
        if (english.empty()) {
            problems.push_back(std::format("{}: no texts", modEnglish.string()));
            return problems;
        }

        static const std::regex literal(R"re("\$?([a-z][A-Za-z0-9]*(\.[A-Za-z][A-Za-z0-9]*)+)")re");
        std::vector<std::regex> pluralCalls;
        for (const auto& function : options.pluralFunctions) {
            pluralCalls.emplace_back(function + R"re(\(\s*"([A-Za-z0-9.]+)")re");
        }
        std::set<std::string> keys;
        std::set<std::string> plurals;
        for (const auto& file : files) {
            const auto text = readFile(file);
            for (const auto& call : pluralCalls) {
                for (std::sregex_iterator it(text.begin(), text.end(), call), end; it != end; ++it) {
                    plurals.insert((*it)[1]);
                }
            }
            for (std::sregex_iterator it(text.begin(), text.end(), literal), end; it != end; ++it) {
                if (const std::string key = (*it)[1]; areas.contains(areaOf(key))) {
                    keys.insert(key);
                }
            }
        }
        for (const auto& key : plurals) {
            keys.erase(key);
        }
        if (keys.empty() && plurals.empty()) {
            problems.push_back("the files show no key of the English");
            return problems;
        }

        for (const auto& key : keys) {
            if (!english.contains(key)) {
                problems.push_back(std::format("{} is shown, and not in the English", key));
            }
        }
        for (const auto& key : plurals) {
            for (const auto* form : { ".one", ".other" }) {
                if (!english.contains(key + form)) {
                    problems.push_back(std::format("{}{} is shown, and not in the English", key, form));
                }
            }
        }
        const auto shown = [&](const std::string& key) {
            if (keys.contains(key)) {
                return true;
            }
            const auto base = key.substr(0, key.rfind('.'));
            if (key.ends_with(".flat")) {
                return keys.contains(base) || plurals.contains(base.substr(0, base.rfind('.')));
            }
            return (key.ends_with(".one") || key.ends_with(".other")) && plurals.contains(base);
        };
        for (const auto& key : english) {
            if (!shown(key)) {
                problems.push_back(std::format("{} is in the English, and not shown", key));
            }
        }
        return problems;
    }
}
