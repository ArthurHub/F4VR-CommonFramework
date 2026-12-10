#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <string>

#include "TestFiles.h"
#include "TextsChecks.h"
#include "core/common/Texts.h"

using f4cf::common::Texts;

// Texts is one instance: each test loads what it reads, and the last puts English back.

namespace
{
    constexpr std::string_view MOD_ENGLISH = "$footer.save\tSave\n$footer.discard\tDiscard\n$changes.count\t{} changes\n";

    /**
     * Writes the mod's English file, MyMod_en.txt, into the folder, as the mod's build writes it into the game.
     */
    void writeModEnglish(const test_files::TempFolder& folder)
    {
        test_files::writeFile(folder.file("MyMod_en.txt"), std::string(MOD_ENGLISH));
    }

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
    writeModEnglish(folder);
    test_files::writeFile(folder.file("MyMod_de.txt"), asUtf16Le("$footer.save\tSpeichern\r\n"));

    Texts::get().load("MyMod", "DE", folder.path);

    CHECK(Texts::get().language() == "de");
    CHECK(f4cf::common::text("footer.save") == "Speichern");
    CHECK(f4cf::common::text("footer.discard") == "Discard");
    CHECK(f4cf::common::formatText("changes.count", 3) == "3 changes");
    // the mod's keys it misses, and the framework's, which a translation of the mod has too
    const auto missing = Texts::get().strings().missingKeys(0);
    CHECK(std::ranges::find(missing, "footer.discard") != missing.end());
    CHECK(std::ranges::find(missing, "changes.count") != missing.end());
    CHECK(std::ranges::find(missing, "f4cf.switcher.off") != missing.end());
    CHECK(std::ranges::find(missing, "footer.save") == missing.end());
}

TEST_CASE("Texts: a plural's text is its .one key for 1 and its .other key for any other count")
{
    test_files::TempFolder folder;
    test_files::writeFile(folder.file("MyMod_en.txt"), "$changes.count.one\tOne change\n$changes.count.other\t{} changes\n");

    Texts::get().load("MyMod", "en", folder.path);

    CHECK(f4cf::common::pluralText("changes.count", 1, 1) == "One change");
    CHECK(f4cf::common::pluralText("changes.count", 0, 0) == "0 changes");
    CHECK(f4cf::common::pluralText("changes.count", 5, 5) == "5 changes");
}

TEST_CASE("Texts: a regional language with no file of its own reads its language's, and one with a file its own")
{
    test_files::TempFolder folder;
    writeModEnglish(folder);
    test_files::writeFile(folder.file("MyMod_es.txt"), "$footer.save\tGuardar\n");

    Texts::get().load("MyMod", "esmx", folder.path);
    CHECK(Texts::get().language() == "esmx");
    CHECK(f4cf::common::text("footer.save") == "Guardar");

    test_files::writeFile(folder.file("MyMod_esmx.txt"), "$footer.save\tSalvar\n");
    Texts::get().load("MyMod", "esmx", folder.path);
    CHECK(f4cf::common::text("footer.save") == "Salvar");
}

TEST_CASE("Texts: a language with no file is English, and a key no file has is its token")
{
    test_files::TempFolder folder;
    writeModEnglish(folder);

    Texts::get().load("MyMod", "fr", folder.path);

    CHECK(Texts::get().language() == "fr");
    CHECK(f4cf::common::text("footer.save") == "Save");
    CHECK(f4cf::common::text("footer.none") == "$footer.none");
}

TEST_CASE("Texts: with no English file the mod's keys are their tokens, and the framework's are English")
{
    test_files::TempFolder folder;

    Texts::get().load("MyMod", "en", folder.path);

    CHECK(f4cf::common::text("footer.save") == "$footer.save");
    CHECK(f4cf::common::text("f4cf.switcher.off") != "$f4cf.switcher.off");
    CHECK(Texts::get().strings().layers() == 1);
}

TEST_CASE("Texts: a load takes the place of the one before, and no language is English")
{
    test_files::TempFolder folder;
    writeModEnglish(folder);
    test_files::writeFile(folder.file("MyMod_de.txt"), "$footer.save\tSpeichern\n");
    Texts::get().load("MyMod", "de", folder.path);
    REQUIRE(f4cf::common::text("footer.save") == "Speichern");

    Texts::get().load("MyMod", "", folder.path);

    CHECK(Texts::get().language() == "en");
    CHECK(f4cf::common::text("footer.save") == "Save");
    // the mod's English file, then the framework's embedded English
    CHECK(Texts::get().strings().layers() == 2);
}

TEST_CASE("Texts: the menu's language beats the one a load gives, and a reload loads its change")
{
    test_files::TempFolder folder;
    writeModEnglish(folder);
    test_files::writeFile(folder.file("MyMod_de.txt"), "$footer.save\tSpeichern\n");
    test_files::writeFile(folder.file("MyMod_fr.txt"), "$footer.save\tEnregistrer\n");

    REQUIRE(Texts::get().setMenuLanguage("DE"));
    CHECK_FALSE(Texts::get().setMenuLanguage("de"));
    Texts::get().load("MyMod", "fr", folder.path);
    CHECK(Texts::get().language() == "de");
    CHECK(f4cf::common::text("footer.save") == "Speichern");

    REQUIRE(Texts::get().setMenuLanguage(""));
    Texts::get().reload();
    // with no menu's language, the language the texts are in stays
    CHECK(Texts::get().language() == "de");
    Texts::get().load("MyMod", "fr", folder.path);
    CHECK(f4cf::common::text("footer.save") == "Enregistrer");

    Texts::get().load("MyMod", "en", folder.path);
}

TEST_CASE("Texts: each f4cf key the framework's code shows is in its English, and each key of its English is shown")
{
    for (const auto& problem : f4cf::test::codeKeyProblems(F4CF_STRINGS_EN, f4cf::test::filesUnder(F4CF_SOURCE_DIR, { ".cpp", ".h" }))) {
        FAIL_CHECK(problem);
    }
}
