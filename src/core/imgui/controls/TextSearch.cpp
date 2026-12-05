#include "TextSearch.h"

#include <algorithm>
#include <utility>

namespace
{
    // the letter each character of Latin-1's upper half folds to, from U+00C0: `*` for a letter with no other,
    // which is only put in lower case, and `-` for the two signs that are no letter
    constexpr std::string_view LATIN_1 = "aaaaaa*ceeeeiiii*nooooo-ouuuuy**aaaaaa*ceeeeiiii*nooooo-ouuuuy*y";

    // the same of Latin Extended-A, from U+0100: a `*` there is a pair of an upper case and a lower case letter
    constexpr std::string_view LATIN_EXTENDED_A =
        "aaaaaaccccccccddddeeeeeeeeeegggggggghhhhiiiiiiiiii**jjkkkllllllllllnnnnnnnnnoooooo**rrrrrrssssssssttttttuuuuuuuuuuuuwwyyyzzzzzzs";
    static_assert(LATIN_1.size() == 0x40 && LATIN_EXTENDED_A.size() == 0x80);

    /**
     * The character of UTF-8 at a place of a text, and moves the place past it. A byte that starts no character,
     * and a character that is cut short, are U+FFFD, one byte each.
     */
    char32_t decode(const std::string_view text, std::size_t& place)
    {
        const auto lead = static_cast<unsigned char>(text[place++]);
        if (lead < 0x80) {
            return lead;
        }
        const int more = lead >= 0xF0 ? 3 : lead >= 0xE0 ? 2 : lead >= 0xC0 ? 1 : -1;
        if (more < 0 || place + more > text.size()) {
            return U'�';
        }
        char32_t c = lead & (0x3F >> more);
        for (int i = 0; i < more; ++i) {
            const auto next = static_cast<unsigned char>(text[place]);
            if ((next & 0xC0) != 0x80) {
                return U'�';
            }
            c = (c << 6) | (next & 0x3F);
            ++place;
        }
        return c;
    }

    /**
     * Whether a character splits the words of a name: a space, a punctuation mark or a sign. Every other character
     * of a script is a letter.
     */
    bool isSeparator(const char32_t c)
    {
        if (c < 0x80) {
            return !((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'));
        }
        return (c >= 0xA0 && c <= 0xBF) || c == 0xD7 || c == 0xF7 || (c >= 0x2000 && c <= 0x206F) || (c >= 0x3000 && c <= 0x303F) || (c >= 0xFF01 && c <= 0xFF0F) ||
               (c >= 0xFF1A && c <= 0xFF20) || (c >= 0xFF3B && c <= 0xFF40) || (c >= 0xFF5B && c <= 0xFF65);
    }

    /**
     * Whether a character is of a script that writes no space between its words: Chinese, Japanese and Korean.
     */
    bool isCjk(const char32_t c)
    {
        return (c >= 0x3040 && c <= 0x30FF) || (c >= 0x3400 && c <= 0x4DBF) || (c >= 0x4E00 && c <= 0x9FFF) || (c >= 0xAC00 && c <= 0xD7AF) || (c >= 0xF900 && c <= 0xFAFF) ||
               (c >= 0xFF66 && c <= 0xFF9F);
    }

    /**
     * A character in lower case and without its accent, for Latin, Greek and Cyrillic: one character for one, so a
     * match in the folded name is a match of the same characters of the name. Any other character is as it is.
     */
    char32_t foldChar(const char32_t c)
    {
        if (c < 0x80) {
            return c >= 'A' && c <= 'Z' ? c + 0x20 : c;
        }
        if (c >= 0xC0 && c <= 0xFF) {
            const char letter = LATIN_1[c - 0xC0];
            if (letter == '-') {
                return c;
            }
            // ß is in the upper half and has no upper case
            return letter == '*' ? (c < 0xDF ? c + 0x20 : c) : static_cast<char32_t>(letter);
        }
        if (c >= 0x100 && c <= 0x17F) {
            const char letter = LATIN_EXTENDED_A[c - 0x100];
            return letter == '*' ? (c | 1) : static_cast<char32_t>(letter);
        }
        if (c >= 0x218 && c <= 0x21B) {
            // Romanian's s and t with a comma
            return c < 0x21A ? U's' : U't';
        }
        switch (c) {
        case 0x386:
        case 0x3AC:
            return 0x3B1;
        case 0x388:
        case 0x3AD:
            return 0x3B5;
        case 0x389:
        case 0x3AE:
            return 0x3B7;
        case 0x38A:
        case 0x3AA:
        case 0x3AF:
        case 0x390:
        case 0x3CA:
            return 0x3B9;
        case 0x38C:
        case 0x3CC:
            return 0x3BF;
        case 0x38E:
        case 0x3AB:
        case 0x3B0:
        case 0x3CB:
        case 0x3CD:
            return 0x3C5;
        case 0x38F:
        case 0x3CE:
            return 0x3C9;
        case 0x3C2:
            // the final sigma
            return 0x3C3;
        case 0x401:
        case 0x451:
            // Ё and ё are searched as Е
            return 0x435;
        default:
            break;
        }
        if (c >= 0x391 && c <= 0x3A9) {
            return c + 0x20;
        }
        if (c >= 0x410 && c <= 0x42F) {
            return c + 0x20;
        }
        if (c >= 0x400 && c <= 0x40F) {
            return c + 0x50;
        }
        return c;
    }
}

namespace f4cf::imgui::controls
{
    /**
     * The words of a query, folded as a name is, split at its spaces and its punctuation.
     */
    SearchQuery::SearchQuery(const std::string_view text)
        : _text(text)
    {
        const FoldedName folded(text);
        std::u32string word;
        for (const char32_t c : folded._text) {
            if (c != U' ') {
                word.push_back(c);
            } else if (!word.empty()) {
                _words.push_back(std::move(word));
                word.clear();
            }
        }
        if (!word.empty()) {
            _words.push_back(std::move(word));
        }
    }

    /**
     * Folds a name: each character in lower case without its accent, and each separator a space. An accent that is a
     * character of its own is left out, so it belongs to the character before it.
     */
    FoldedName::FoldedName(const std::string_view name)
    {
        std::size_t place = 0;
        while (place < name.size()) {
            const auto start = place;
            const char32_t c = decode(name, place);
            if (c >= 0x300 && c <= 0x36F) {
                continue;
            }
            _text.push_back(isSeparator(c) ? U' ' : foldChar(c));
            _bytes.push_back(start);
        }
        _bytes.push_back(name.size());
    }

    /**
     * Where a word of a query matches the name, as the name's own bytes: at the start of the first word of the name it
     * starts, or, for a word of a script with no spaces, where it first is in the name. None where it does not.
     */
    std::optional<TextRange> FoldedName::match(const std::u32string& word) const
    {
        std::optional<std::size_t> at;
        if (std::ranges::any_of(word, isCjk)) {
            if (const auto found = _text.find(word); found != std::u32string::npos) {
                at = found;
            }
        } else {
            for (std::size_t place = 0; place + word.size() <= _text.size(); ++place) {
                if ((place == 0 || _text[place - 1] == U' ') && _text.compare(place, word.size(), word) == 0) {
                    at = place;
                    break;
                }
            }
        }
        if (!at) {
            return std::nullopt;
        }
        return TextRange{ .begin = _bytes[*at], .end = _bytes[*at + word.size()] };
    }

    /**
     * Whether a name matches a query: every word of the query matches the name or a name of its context, the names it
     * is under (a mod's, a page's, a section's), and at least one matches the name itself. An empty query matches
     * nothing.
     */
    bool matches(const SearchQuery& query, const FoldedName& name, const std::span<const FoldedName> context)
    {
        bool inName = false;
        for (const auto& word : query.words()) {
            if (name.match(word)) {
                inName = true;
            } else if (std::ranges::none_of(context, [&word](const FoldedName& above) {
                           return above.match(word).has_value();
                       })) {
                return false;
            }
        }
        return inName;
    }

    /**
     * Where the words of a query match a name, as its bytes, in their order: each word at the start of the first word
     * of the name it starts, or where it is in the name for a word of Chinese, Japanese or Korean, which the search
     * field's caller underlines. A word that matches only a name of the context has no range in it.
     */
    std::vector<TextRange> matchRanges(const SearchQuery& query, const std::string_view name)
    {
        const FoldedName folded(name);
        std::vector<TextRange> ranges;
        for (const auto& word : query.words()) {
            if (const auto range = folded.match(word)) {
                ranges.push_back(*range);
            }
        }
        std::ranges::sort(ranges, {}, &TextRange::begin);
        return ranges;
    }
}
