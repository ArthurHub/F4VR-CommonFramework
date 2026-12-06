#include "LineBreaks.h"

#include <algorithm>
#include <array>

namespace
{
    // What may not start a line, as kinsoku has it: closing brackets and quotes, the marks that end or split a clause,
    // the iteration marks, the long vowel mark and the small kana. A common subset of UAX #14's CL, CP, EX, IS, NS and
    // CJ classes, with the closing quotes, as Japanese and Chinese set them.
    constexpr auto NO_LINE_START = std::to_array<char32_t>({ U'!',
        U'%',
        U')',
        U',',
        U'.',
        U':',
        U';',
        U'?',
        U']',
        U'}',
        U'’',
        U'”',
        U'‼',
        U'⁇',
        U'⁈',
        U'⁉',
        U'、',
        U'。',
        U'々',
        U'〉',
        U'》',
        U'」',
        U'』',
        U'】',
        U'〕',
        U'〗',
        U'〙',
        U'〛',
        U'〜',
        U'〻',
        U'ぁ',
        U'ぃ',
        U'ぅ',
        U'ぇ',
        U'ぉ',
        U'っ',
        U'ゃ',
        U'ゅ',
        U'ょ',
        U'ゎ',
        U'ゕ',
        U'ゖ',
        U'ゝ',
        U'ゞ',
        U'゠',
        U'ァ',
        U'ィ',
        U'ゥ',
        U'ェ',
        U'ォ',
        U'ッ',
        U'ャ',
        U'ュ',
        U'ョ',
        U'ヮ',
        U'ヵ',
        U'ヶ',
        U'・',
        U'ー',
        U'ヽ',
        U'ヾ',
        U'！',
        U'）',
        U'，',
        U'．',
        U'：',
        U'；',
        U'？',
        U'］',
        U'｝',
        U'｡',
        U'｣',
        U'､',
        U'･',
        U'ｧ',
        U'ｨ',
        U'ｩ',
        U'ｪ',
        U'ｫ',
        U'ｬ',
        U'ｭ',
        U'ｮ',
        U'ｯ',
        U'ｰ' });

    // What may not end a line: opening brackets and quotes, UAX #14's OP with the opening quotes.
    constexpr auto NO_LINE_END =
        std::to_array<char32_t>({ U'(', U'[', U'{', U'‘', U'“', U'〈', U'《', U'「', U'『', U'【', U'〔', U'〖', U'〘', U'〚', U'（', U'［', U'｛', U'｢' });

    bool contains(const auto& sorted, const char32_t c)
    {
        return std::ranges::binary_search(sorted, c);
    }

    static_assert(std::ranges::is_sorted(NO_LINE_START) && std::ranges::is_sorted(NO_LINE_END));

    /**
     * The character of UTF-8 at a place of a text, and moves the place past it. A byte that starts no character, and
     * a character that is cut short, are U+FFFD, one byte each.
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
}

namespace f4cf::common
{
    /**
     * Whether a character is of a script that writes no space between its words, Chinese and Japanese, or of
     * Korean's syllables: kana, the CJK ideographs, Hangul and half-width katakana.
     */
    bool isCjk(const char32_t c)
    {
        return (c >= 0x3040 && c <= 0x30FF) || (c >= 0x3400 && c <= 0x4DBF) || (c >= 0x4E00 && c <= 0x9FFF) || (c >= 0xAC00 && c <= 0xD7AF) || (c >= 0xF900 && c <= 0xFAFF) ||
               (c >= 0xFF66 && c <= 0xFF9F);
    }

    /**
     * Whether a UTF-8 text has a character of isCjk.
     */
    bool containsCjk(const std::string_view text)
    {
        for (std::size_t place = 0; place < text.size();) {
            if (isCjk(decode(text, place))) {
                return true;
            }
        }
        return false;
    }

    /**
     * Whether a line may break on either side of a character with no space there: the ideographs, kana, bopomofo,
     * CJK punctuation and full-width forms. Hangul isn't, as Korean breaks at its spaces.
     */
    bool breaksBetweenCharacters(const char32_t c)
    {
        return (c >= 0x3000 && c <= 0x30FF) || (c >= 0x3100 && c <= 0x312F) || (c >= 0x31F0 && c <= 0x31FF) || (c >= 0x3400 && c <= 0x4DBF) || (c >= 0x4E00 && c <= 0x9FFF) ||
               (c >= 0xF900 && c <= 0xFAFF) || (c >= 0xFE30 && c <= 0xFE4F) || (c >= 0xFF00 && c <= 0xFF9F) || (c >= 0x20000 && c <= 0x3FFFF);
    }

    /**
     * Where the piece of text that starts at start ends, which a line may break after: at the end of a run of spaces,
     * or between two characters of which one breaks between characters (Chinese, Japanese), unless kinsoku keeps them
     * together, a closing mark that may not start a line, or an opening one that may not end it. The spaces before
     * the break are the piece's. A piece of no break is the rest of the text. Korean and Latin break at spaces only.
     */
    std::size_t nextLineBreak(const std::string_view text, const std::size_t start)
    {
        std::size_t place = start;
        char32_t previous = 0;
        bool spaces = false;
        while (place < text.size()) {
            const std::size_t at = place;
            const char32_t c = decode(text, place);
            if (c == U' ') {
                spaces = true;
                previous = c;
                continue;
            }
            if (at > start) {
                if (spaces) {
                    return at;
                }
                const bool between = breaksBetweenCharacters(previous) || breaksBetweenCharacters(c);
                if (between && !contains(NO_LINE_START, c) && !contains(NO_LINE_END, previous)) {
                    return at;
                }
            }
            previous = c;
        }
        return text.size();
    }
}
