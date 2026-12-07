#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "core/common/Strings.h"

using f4cf::common::decodeTextFile;
using f4cf::common::Strings;

namespace
{
    /**
     * UTF-16 text as a file with its byte order mark, little or big endian.
     */
    std::string asUtf16(const std::u16string& text, const bool bigEndian = false)
    {
        std::string bytes = bigEndian ? "\xFE\xFF" : "\xFF\xFE";
        for (const auto unit : text) {
            const auto low = static_cast<char>(unit & 0xFF);
            const auto high = static_cast<char>(unit >> 8);
            bytes += bigEndian ? high : low;
            bytes += bigEndian ? low : high;
        }
        return bytes;
    }
}

TEST_CASE("Strings: a key gives its text, and a missing key shows as its token")
{
    Strings strings;
    CHECK(strings.addFile("$panel.title\tCHEATS & TOOLS\r\n$frontPage.resetAll\tReset all\n") == 2);

    CHECK(strings.size() == 2);
    CHECK(strings.get("panel.title") == "CHEATS & TOOLS");
    CHECK(strings.get("frontPage.resetAll") == "Reset all");
    CHECK(strings.has("panel.title"));
    CHECK_FALSE(strings.has("panel.none"));
    CHECK(strings.get("panel.none") == "$panel.none");
}

TEST_CASE("Strings: lines that are not a token and a text are skipped, and the first text of a token in a file is kept")
{
    Strings strings;
    strings.addFile(
        "; a comment\n"
        "\n"
        "no token\there\n"
        "$noTab\n"
        "$\tno name\n"
        "$kept\tfirst\n"
        "$kept\tsecond\n"
        "$empty\t\n"
        "$last\tno newline");

    CHECK(strings.size() == 3);
    CHECK(strings.get("kept") == "first");
    CHECK(strings.get("empty").empty());
    CHECK(strings.get("last") == "no newline");
}

TEST_CASE("Strings: a \\n in a text is a line break, and any other backslash stays")
{
    Strings strings;
    strings.addFile(
        "$two\tFirst line,\\nsecond line\n"
        "$path\tData\\Interface\\Translations\n"
        "$end\tends with \\\n");

    CHECK(strings.get("two") == "First line,\nsecond line");
    CHECK(strings.get("path") == "Data\\Interface\\Translations");
    CHECK(strings.get("end") == "ends with \\");
}

TEST_CASE("Strings: a UTF-16 file of either byte order and a UTF-8 one with its BOM read the same")
{
    Strings little;
    little.addFile(asUtf16(u"$items.added\tAdded 25 × Stimpak\r\n$test.pair\t\U0001F600\r\n"));
    Strings big;
    big.addFile(asUtf16(u"$items.added\tAdded 25 × Stimpak\r\n", true));
    Strings utf8;
    utf8.addFile("\xEF\xBB\xBF$items.added\tAdded 25 \xC3\x97 Stimpak\n");

    CHECK(little.get("items.added") == "Added 25 \xC3\x97 Stimpak");
    CHECK(little.get("test.pair") == "\xF0\x9F\x98\x80");
    CHECK(big.get("items.added") == "Added 25 \xC3\x97 Stimpak");
    CHECK(utf8.get("items.added") == "Added 25 \xC3\x97 Stimpak");
}

TEST_CASE("Strings: a lone surrogate becomes the replacement character")
{
    CHECK(decodeTextFile(asUtf16(std::u16string(1, u'\xD800') + u"a")) ==
          "\xEF\xBF\xBD"
          "a");
}

TEST_CASE("Strings: format puts the arguments in, and shows a text that does not fit them as written")
{
    Strings strings;
    strings.addFile(
        "$items.added\tAdded {} \xC3\x97 {}.\n"
        "$items.reordered\t{1}: {0} added.\n"
        "$items.broken\tAdded {} of {.\n");

    CHECK(strings.format("items.added", 25, "Stimpak") == "Added 25 \xC3\x97 Stimpak.");
    CHECK(strings.format("items.reordered", 25, "Stimpak") == "Stimpak: 25 added.");
    CHECK(strings.format("items.broken", 25) == "Added {} of {.");
    CHECK(strings.format("items.none", 25) == "$items.none");
}

TEST_CASE("Strings: a key is looked up in the files in the order they are added")
{
    Strings strings;
    strings.addFile("$footer.save\tSpeichern\n");
    strings.addFile("$footer.save\tSave\n$footer.discard\tDiscard\n");

    CHECK(strings.layers() == 2);
    CHECK(strings.get("footer.save") == "Speichern");
    // a key the translation has not is the next file's
    CHECK(strings.get("footer.discard") == "Discard");
}

TEST_CASE("Strings: on flat, a file's .flat key comes before its key, and a translation without it keeps its language")
{
    const std::string translation = "$hint.move\tStick bewegen\n";
    const std::string english = "$hint.move\tMove the thumbstick\n$hint.move.flat\tMove the mouse\n$hint.back\tBack\n$hint.back.flat\tEsc\n";

    Strings vr(false);
    vr.addFile(translation);
    vr.addFile(english);
    CHECK(vr.get("hint.move") == "Stick bewegen");
    CHECK(vr.get("hint.back") == "Back");

    Strings flat(true);
    flat.addFile(translation);
    flat.addFile(english);
    CHECK(flat.get("hint.move") == "Stick bewegen");
    CHECK(flat.get("hint.back") == "Esc");
}

TEST_CASE("Strings: the missing keys of a file are the later files' keys it has not")
{
    Strings strings;
    strings.addFile("$footer.save\tSpeichern\n$hint.move\tStick bewegen\n$old.key\tAlt\n");
    strings.addFile("$footer.save\tSave\n$footer.discard\tDiscard\n");
    strings.addFile("$f4cf.keyboard.done\tDone\n$hint.move.flat\tMove the mouse\n$hint.back.flat\tEsc\n");

    // a .flat key is missing only where its key is too
    CHECK(strings.missingKeys(0) == std::vector<std::string>{ "f4cf.keyboard.done", "footer.discard", "hint.back.flat" });
    CHECK(strings.missingKeys(2).empty());
    CHECK(strings.missingKeys(3).empty());
}
