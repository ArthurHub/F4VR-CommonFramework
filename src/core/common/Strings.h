#pragma once

#include <cstddef>
#include <format>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace f4cf::common
{
    std::string decodeTextFile(std::string_view bytes);
    std::vector<std::pair<std::string, std::string>> readTextsFile(std::string_view bytes);

    /**
     * A mod's texts by key, from its translation files: each line a `$` token, a tab and the text, as the game's
     * translation files are, with `\n` in a text for a line break. A key is the token without its `$` (`footer.save`).
     * Each file added is a layer, looked up after the ones added before it: the player's language first, English last. In the flat game's build a layer
     * is asked for `<key>.flat` before `<key>`, so a text worded otherwise on flat is a second key in the same file,
     * and a translation without it still shows its language. A key no layer has shows as its token, so it is seen.
     */
    class Strings
    {
    public:
        explicit Strings(const bool flat = false)
            : _flat(flat)
        {}

        std::size_t addFile(std::string_view bytes);

        // the texts of all the layers, a key of two layers counted twice
        [[nodiscard]] std::size_t size() const;

        [[nodiscard]] std::size_t layers() const
        {
            return _layers.size();
        }

        [[nodiscard]] bool has(std::string_view key) const
        {
            return find(key) != nullptr;
        }

        [[nodiscard]] std::string get(std::string_view key) const;

        /**
         * The text of the key with the arguments put in its `{}` (or `{0}`, `{1}` for a translation that orders them
         * otherwise). A text whose pattern does not fit the arguments shows as it is written.
         */
        template <typename... Args>
        [[nodiscard]] std::string format(const std::string_view key, const Args&... args) const
        {
            const auto text = get(key);
            try {
                return std::vformat(text, std::make_format_args(args...));
            } catch (const std::format_error&) {
                return text;
            }
        }

        [[nodiscard]] std::vector<std::string> missingKeys(std::size_t layer) const;

    private:
        // finds a key's text by a string_view, without making a string of it
        struct KeyHash
        {
            using is_transparent = void;

            std::size_t operator()(const std::string_view key) const noexcept
            {
                return std::hash<std::string_view>{}(key);
            }
        };

        using Layer = std::unordered_map<std::string, std::string, KeyHash, std::equal_to<>>;

        const std::string* find(std::string_view key) const;

        bool _flat;
        std::vector<Layer> _layers;
    };
}
