#include <catch2/catch_test_macros.hpp>

#include "TestFiles.h"
#include "core/common/Texts.h"

using f4cf::common::Texts;

// Texts is one instance: each test loads what it reads, and the last puts English back.

namespace
{
    constexpr std::string_view MOD_ENGLISH = "$footer.save\tSave\n$footer.discard\tDiscard\n$changes.count\t{} changes\n";

    /**
     * ASCII text as a UTF-16 LE file with its byte order mark, as the game's translation files are.
     */
    std::string asUtf16Le(const std::string_view text)
    {
        std::string bytes = "\xFF\xFE";
        for (const auto c : text) {
            bytes += c;
            bytes += '\0';
        }
        return bytes;
    }
}

TEST_CASE("Texts: a language's file on disk comes before the mod's English, and a key it misses is English")
{
    test_files::TempFolder folder;
    test_files::writeFile(folder.file("MyMod_de.txt"), asUtf16Le("$footer.save\tSpeichern\r\n"));

    Texts::get().load("MyMod", MOD_ENGLISH, "DE", folder.path);

    CHECK(Texts::get().language() == "de");
    CHECK(f4cf::common::text("footer.save") == "Speichern");
    CHECK(f4cf::common::text("footer.discard") == "Discard");
    CHECK(f4cf::common::formatText("changes.count", 3) == "3 changes");
    CHECK(Texts::get().strings().missingKeys(0).size() == 2);
}

TEST_CASE("Texts: an English file on disk rewords the embedded English, and a language with no file is English")
{
    test_files::TempFolder folder;
    test_files::writeFile(folder.file("MyMod_en.txt"), "$footer.save\tSave all\n");

    Texts::get().load("MyMod", MOD_ENGLISH, "fr", folder.path);

    CHECK(Texts::get().language() == "fr");
    CHECK(f4cf::common::text("footer.save") == "Save all");
    CHECK(f4cf::common::text("footer.discard") == "Discard");
    CHECK(f4cf::common::text("footer.none") == "$footer.none");
}

TEST_CASE("Texts: a load takes the place of the one before, and no language is English")
{
    test_files::TempFolder folder;
    test_files::writeFile(folder.file("MyMod_de.txt"), "$footer.save\tSpeichern\n");
    Texts::get().load("MyMod", MOD_ENGLISH, "de", folder.path);
    REQUIRE(f4cf::common::text("footer.save") == "Speichern");

    Texts::get().load("MyMod", MOD_ENGLISH, "", folder.path);

    CHECK(Texts::get().language() == "en");
    CHECK(f4cf::common::text("footer.save") == "Save");
    // the mod's English, then the framework's
    CHECK(Texts::get().strings().layers() == 2);
}
