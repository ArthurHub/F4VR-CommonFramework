#include <catch2/catch_test_macros.hpp>

#include "core/common/Translations.h"

using f4cf::common::Translations;

TEST_CASE("Translations: a token becomes the text of the language")
{
    Translations translations;
    translations.add("$NotFound", "\"Not Found\" notifications");
    translations.add("$Empty", "");

    CHECK(translations.size() == 2);
    CHECK(translations.translate("$NotFound") == "\"Not Found\" notifications");
    // a token's text can be empty
    CHECK(translations.translate("$Empty").empty());
}

TEST_CASE("Translations: a text that is not a token of the language stays as it is written")
{
    Translations translations;
    translations.add("$NotFound", "Not found");
    // a file's line that has no `$` is never looked up
    translations.add("Enabled", "On");

    CHECK(translations.translate("Enabled") == "Enabled");
    CHECK(translations.translate("").empty());
    CHECK(translations.translate("$Missing") == "$Missing");
    // a token is the whole text
    CHECK(translations.translate("$NotFound now") == "$NotFound now");
    CHECK(translations.translate("See $NotFound") == "See $NotFound");
    CHECK(Translations().translate("$NotFound") == "$NotFound");
}

TEST_CASE("Translations: the first text of a token is kept")
{
    Translations translations;
    translations.add("$Name", "First");
    translations.add("$Name", "Second");

    CHECK(translations.size() == 1);
    CHECK(translations.has("$Name"));
    CHECK_FALSE(translations.has("Name"));
    CHECK(translations.translate("$Name") == "First");
}

TEST_CASE("Translations: a token the language has no text for is its fallback, where it has one")
{
    Translations translations;
    translations.add("$Height", "Hauteur");

    CHECK(translations.translate("$Height", "Height") == "Hauteur");
    CHECK(translations.translate("$Width", "Width") == "Width");
    CHECK(translations.translate("$Width", "") == "$Width");
    // a text that is no token is never its fallback
    CHECK(translations.translate("Depth", "Fallback") == "Depth");
}
