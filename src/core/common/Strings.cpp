#include "Strings.h"

#include <algorithm>
#include <cstdint>
#include <ranges>

namespace f4cf::common
{
    namespace
    {
        // what the flat game's build looks up before a key
        constexpr std::string_view FLAT_SUFFIX = ".flat";

        /**
         * A file's text with each two-character `\n` made a line break, as a text is one line of the file. Any other
         * backslash stays as it is.
         */
        std::string withLineBreaks(const std::string_view text)
        {
            const auto first = text.find('\\');
            if (first == std::string_view::npos) {
                return std::string(text);
            }
            std::string out(text.substr(0, first));
            out.reserve(text.size());
            for (std::size_t i = first; i < text.size(); ++i) {
                if (text[i] == '\\' && i + 1 < text.size() && text[i + 1] == 'n') {
                    out += '\n';
                    ++i;
                } else {
                    out += text[i];
                }
            }
            return out;
        }

        /**
         * Appends a code point as UTF-8.
         */
        void appendUtf8(std::string& out, const std::uint32_t cp)
        {
            if (cp < 0x80) {
                out += static_cast<char>(cp);
            } else if (cp < 0x800) {
                out += static_cast<char>(0xC0 | (cp >> 6));
                out += static_cast<char>(0x80 | (cp & 0x3F));
            } else if (cp < 0x10000) {
                out += static_cast<char>(0xE0 | (cp >> 12));
                out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
                out += static_cast<char>(0x80 | (cp & 0x3F));
            } else {
                out += static_cast<char>(0xF0 | (cp >> 18));
                out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
                out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
                out += static_cast<char>(0x80 | (cp & 0x3F));
            }
        }

        /**
         * UTF-16 bytes as UTF-8, little or big endian. A lone surrogate becomes U+FFFD, and an odd last byte is dropped.
         */
        std::string utf16ToUtf8(const std::string_view bytes, const bool bigEndian)
        {
            std::string out;
            out.reserve(bytes.size());
            const auto unitAt = [&](const std::size_t i) {
                const auto first = static_cast<std::uint8_t>(bytes[i]);
                const auto second = static_cast<std::uint8_t>(bytes[i + 1]);
                return static_cast<std::uint16_t>(bigEndian ? (first << 8) | second : first | (second << 8));
            };
            for (std::size_t i = 0; i + 1 < bytes.size(); i += 2) {
                const std::uint32_t unit = unitAt(i);
                if (unit >= 0xD800 && unit <= 0xDBFF && i + 3 < bytes.size()) {
                    const std::uint32_t low = unitAt(i + 2);
                    if (low >= 0xDC00 && low <= 0xDFFF) {
                        appendUtf8(out, 0x10000 + ((unit - 0xD800) << 10) + (low - 0xDC00));
                        i += 2;
                        continue;
                    }
                }
                appendUtf8(out, unit >= 0xD800 && unit <= 0xDFFF ? 0xFFFD : unit);
            }
            return out;
        }
    }

    /**
     * A text file's bytes as UTF-8: UTF-16 after its byte order mark, little endian as the game's translation files
     * are or big endian, else UTF-8 with or without its byte order mark, as a mod's embedded English is kept.
     */
    std::string decodeTextFile(const std::string_view bytes)
    {
        if (bytes.starts_with("\xFF\xFE")) {
            return utf16ToUtf8(bytes.substr(2), false);
        }
        if (bytes.starts_with("\xFE\xFF")) {
            return utf16ToUtf8(bytes.substr(2), true);
        }
        if (bytes.starts_with("\xEF\xBB\xBF")) {
            return std::string(bytes.substr(3));
        }
        return std::string(bytes);
    }

    /**
     * A translation file's texts by key, in the file's order: each line a `$` token, a tab and the text. A line that is
     * not one, as an empty line or a comment, is skipped, and the first text of a token in the file is kept. A `\n` in
     * a text is a line break.
     */
    std::vector<std::pair<std::string, std::string>> readTextsFile(const std::string_view bytes)
    {
        const auto text = decodeTextFile(bytes);
        std::vector<std::pair<std::string, std::string>> texts;
        std::unordered_map<std::string_view, bool> seen;
        std::string_view rest = text;
        while (!rest.empty()) {
            const auto end = rest.find('\n');
            auto line = rest.substr(0, end);
            rest = end == std::string_view::npos ? std::string_view{} : rest.substr(end + 1);
            if (line.ends_with('\r')) {
                line.remove_suffix(1);
            }
            const auto tab = line.find('\t');
            if (!line.starts_with('$') || tab == std::string_view::npos || tab == 1) {
                continue;
            }
            if (seen.try_emplace(line.substr(1, tab - 1), true).second) {
                texts.emplace_back(std::string(line.substr(1, tab - 1)), withLineBreaks(line.substr(tab + 1)));
            }
        }
        return texts;
    }

    /**
     * Adds a translation file as the next layer (readTextsFile). Returns the number of texts the file has.
     */
    std::size_t Strings::addFile(const std::string_view bytes)
    {
        Layer layer;
        for (auto& [key, text] : readTextsFile(bytes)) {
            layer.emplace(std::move(key), std::move(text));
        }
        const auto count = layer.size();
        _layers.push_back(std::move(layer));
        return count;
    }

    std::size_t Strings::size() const
    {
        std::size_t count = 0;
        for (const auto& layer : _layers) {
            count += layer.size();
        }
        return count;
    }

    /**
     * The text of a key, from the first layer that has it; on flat a layer's `<key>.flat` comes before its `<key>`.
     * Null when no layer has it.
     */
    const std::string* Strings::find(const std::string_view key) const
    {
        const auto flatKey = _flat ? std::string(key) + std::string(FLAT_SUFFIX) : std::string();
        for (const auto& layer : _layers) {
            if (_flat) {
                if (const auto found = layer.find(std::string_view(flatKey)); found != layer.end()) {
                    return &found->second;
                }
            }
            if (const auto found = layer.find(key); found != layer.end()) {
                return &found->second;
            }
        }
        return nullptr;
    }

    /**
     * The text of a key in the first layer that has it, else its token (`$footer.save`), so a missing text is seen.
     */
    std::string Strings::get(const std::string_view key) const
    {
        if (const auto text = find(key)) {
            return *text;
        }
        return "$" + std::string(key);
    }

    /**
     * The keys the layers after one have and it has not, sorted: what a translation file misses against the English
     * after it. A `.flat` key counts only where the layer lacks its key as well, as the key's text stands in for it.
     */
    std::vector<std::string> Strings::missingKeys(const std::size_t layer) const
    {
        std::vector<std::string> missing;
        if (layer >= _layers.size()) {
            return missing;
        }
        const auto& own = _layers[layer];
        for (auto later = _layers.begin() + static_cast<std::ptrdiff_t>(layer) + 1; later != _layers.end(); ++later) {
            for (const auto& key : *later | std::views::keys) {
                if (own.contains(key)) {
                    continue;
                }
                if (key.ends_with(FLAT_SUFFIX) && own.contains(std::string_view(key).substr(0, key.size() - FLAT_SUFFIX.size()))) {
                    continue;
                }
                missing.push_back(key);
            }
        }
        std::ranges::sort(missing);
        const auto [first, last] = std::ranges::unique(missing);
        missing.erase(first, last);
        return missing;
    }
}
