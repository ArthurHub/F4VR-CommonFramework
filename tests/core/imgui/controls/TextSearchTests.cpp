#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "core/imgui/controls/TextSearch.h"

using f4cf::imgui::controls::FoldedName;
using f4cf::imgui::controls::matches;
using f4cf::imgui::controls::matchRanges;
using f4cf::imgui::controls::SearchQuery;
using f4cf::imgui::controls::TextRange;

TEST_CASE("TextSearch: a query is its words, in lower case without accents, split at spaces and punctuation")
{
    const SearchQuery query("  Hol, SIZ-Écran ");
    CHECK(query.words() == std::vector<std::u32string>{ U"hol", U"siz", U"ecran" });
    CHECK(query.text() == "  Hol, SIZ-Écran ");
    CHECK(SearchQuery(" ,. ").empty());
    CHECK(SearchQuery().empty());
}

TEST_CASE("TextSearch: each word of the query starts a word of the name, in any order, and its letters are underlined")
{
    CHECK(matchRanges(SearchQuery("hol siz"), "Holster size") == std::vector<TextRange>{ { 0, 3 }, { 8, 11 } });
    CHECK(matchRanges(SearchQuery("siz hol"), "Holster size") == std::vector<TextRange>{ { 0, 3 }, { 8, 11 } });
    CHECK(matchRanges(SearchQuery("ster"), "Holster size").empty());

    // a word starts after punctuation
    CHECK(matchRanges(SearchQuery("hand"), "Two-handed hold") == std::vector<TextRange>{ { 4, 8 } });
    CHECK(matchRanges(SearchQuery("s"), "FRIK's") == std::vector<TextRange>{ { 5, 6 } });
}

TEST_CASE("TextSearch: case and accents are ignored in Latin, Greek and Cyrillic, and the range is the name's own bytes")
{
    CHECK(matchRanges(SearchQuery("ecran"), "Écran") == std::vector<TextRange>{ { 0, 6 } });
    CHECK(matchRanges(SearchQuery("LUMIERE"), "Réglage de la lumière") == std::vector<TextRange>{ { 15, 23 } });
    CHECK(matchRanges(SearchQuery("zolc"), "Żółć") == std::vector<TextRange>{ { 0, 8 } });
    CHECK(matchRanges(SearchQuery("φως"), "ΦΩΣ") == std::vector<TextRange>{ { 0, 6 } });
    CHECK(matchRanges(SearchQuery("мир прив"), "ПРИВЕТ мир") == std::vector<TextRange>{ { 0, 8 }, { 13, 19 } });
    CHECK(matchRanges(SearchQuery("елк"), "Ёлка") == std::vector<TextRange>{ { 0, 6 } });

    // an accent that is a character of its own belongs to the letter before it
    CHECK(matchRanges(SearchQuery("ecran"),
              "e\xCC\x81"
              "cran") == std::vector<TextRange>{ { 0, 7 } });
}

TEST_CASE("TextSearch: a word of Chinese, Japanese or Korean matches anywhere in the name")
{
    CHECK(matchRanges(SearchQuery("設定"), "画面設定") == std::vector<TextRange>{ { 6, 12 } });
    CHECK(matchRanges(SearchQuery("音量"), "画面設定").empty());
}

TEST_CASE("TextSearch: a name matches with every word in it or in a name it is under, and one word of its own")
{
    const FoldedName fade("Fade");
    const std::vector context{ FoldedName("Immersive Flashlight"), FoldedName("Advanced") };

    CHECK(matches(SearchQuery("fade"), fade));
    CHECK(matches(SearchQuery("flash adv fade"), fade, context));
    CHECK_FALSE(matches(SearchQuery("flash fade"), fade));
    CHECK_FALSE(matches(SearchQuery("flash adv"), fade, context));
    CHECK_FALSE(matches(SearchQuery("fade beam"), fade, context));
    CHECK_FALSE(matches(SearchQuery(), fade, context));

    CHECK(fade.match(U"fa") == TextRange{ 0, 2 });
    CHECK_FALSE(fade.match(U"ade"));
}

TEST_CASE("TextSearch: folded names compare by their folded text, so names a search can't tell apart are equal")
{
    CHECK(FoldedName("Café Table") == FoldedName("cafe-table"));
    CHECK(FoldedName("Écran") == FoldedName("e\xCC\x81"
                                            "cran"));
    CHECK(FoldedName("Fade") != FoldedName("Fades"));

    CHECK(FoldedName("apple") < FoldedName("Banana"));
    CHECK(FoldedName("Zed") > FoldedName("alpha"));
    CHECK(FoldedName("Fade") < FoldedName("fades"));
}
