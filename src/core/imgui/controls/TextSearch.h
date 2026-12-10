#pragma once

#include <compare>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "TextRange.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace f4cf::imgui::controls
{
    /**
     * What the player typed in a search field, as the words it is matched by: folded to lower case without accents,
     * and split at spaces and punctuation. A query with no word finds nothing.
     */
    class SearchQuery
    {
    public:
        SearchQuery() = default;
        explicit SearchQuery(std::string_view text);

        [[nodiscard]] bool empty() const
        {
            return _words.empty();
        }

        [[nodiscard]] const std::vector<std::u32string>& words() const
        {
            return _words;
        }

        // the text as it was typed, as a page hands it on to an action that searches by it
        [[nodiscard]] const std::string& text() const
        {
            return _text;
        }

    private:
        std::vector<std::u32string> _words;
        std::string _text;
    };

    /**
     * A name as a search matches it, folded once, so a name matched against many queries, or many names matched
     * against one, is not folded again for each: its characters in lower case without accents, each separator a
     * space, with the byte of the name each starts at.
     */
    class FoldedName
    {
    public:
        FoldedName() = default;
        explicit FoldedName(std::string_view name);

        [[nodiscard]] std::optional<TextRange> match(const std::u32string& word) const;

        /**
         * Compares the folded text alone, so names a search can't tell apart are equal ("Café" and "cafe") and a list
         * sorts by it: by code point, not by a language's alphabet. The bytes of the name each character starts at
         * take no part.
         */
        [[nodiscard]] bool operator==(const FoldedName& other) const
        {
            return _text == other._text;
        }

        [[nodiscard]] std::strong_ordering operator<=>(const FoldedName& other) const
        {
            return _text <=> other._text;
        }

    private:
        // a query is split into its words from its folded text
        friend class SearchQuery;

        std::u32string _text;

        // the byte of the name each character of the text starts at, and then the name's size
        std::vector<std::size_t> _bytes;
    };

    bool matches(const SearchQuery& query, const FoldedName& name, std::span<const FoldedName> context = {});
    std::vector<TextRange> matchRanges(const SearchQuery& query, std::string_view name);
}
