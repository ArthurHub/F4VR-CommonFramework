#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <string>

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
    // the mod's keys it misses, and the framework's, which a translation of the mod has too
    const auto missing = Texts::get().strings().missingKeys(0);
    CHECK(std::ranges::find(missing, "footer.discard") != missing.end());
    CHECK(std::ranges::find(missing, "changes.count") != missing.end());
    CHECK(std::ranges::find(missing, "f4cf.switcher.off") != missing.end());
    CHECK(std::ranges::find(missing, "footer.save") == missing.end());
}

TEST_CASE("Texts: a regional language with no file of its own reads its language's, and one with a file its own")
{
    test_files::TempFolder folder;
    test_files::writeFile(folder.file("MyMod_es.txt"), "$footer.save\tGuardar\n");

    Texts::get().load("MyMod", MOD_ENGLISH, "esmx", folder.path);
    CHECK(Texts::get().language() == "esmx");
    CHECK(f4cf::common::text("footer.save") == "Guardar");

    test_files::writeFile(folder.file("MyMod_esmx.txt"), "$footer.save\tSalvar\n");
    Texts::get().load("MyMod", MOD_ENGLISH, "esmx", folder.path);
    CHECK(f4cf::common::text("footer.save") == "Salvar");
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

TEST_CASE("Texts: the menu's language beats the one a load gives, and a reload loads its change")
{
    test_files::TempFolder folder;
    test_files::writeFile(folder.file("MyMod_de.txt"), "$footer.save\tSpeichern\n");
    test_files::writeFile(folder.file("MyMod_fr.txt"), "$footer.save\tEnregistrer\n");

    REQUIRE(Texts::get().setMenuLanguage("DE"));
    CHECK_FALSE(Texts::get().setMenuLanguage("de"));
    Texts::get().load("MyMod", MOD_ENGLISH, "fr", folder.path);
    CHECK(Texts::get().language() == "de");
    CHECK(f4cf::common::text("footer.save") == "Speichern");

    REQUIRE(Texts::get().setMenuLanguage(""));
    Texts::get().reload();
    // with no menu's language, the language the texts are in stays
    CHECK(Texts::get().language() == "de");
    Texts::get().load("MyMod", MOD_ENGLISH, "fr", folder.path);
    CHECK(f4cf::common::text("footer.save") == "Enregistrer");

    Texts::get().load("MyMod", MOD_ENGLISH, "en", folder.path);
}

TEST_CASE("Texts: each f4cf key the framework's code shows is in its English, and each key of its English is shown")
{
    // a key is written whole in the code, as a string literal
    const auto read = [](const std::filesystem::path& path) {
        std::ostringstream text;
        text << std::ifstream(path, std::ios::binary).rdbuf();
        return text.str();
    };
    std::set<std::string> english;
    std::istringstream lines(read(F4CF_STRINGS_EN));
    for (std::string line; std::getline(lines, line);) {
        if (const auto tab = line.find('\t'); line.starts_with('$') && tab != std::string::npos) {
            english.insert(line.substr(1, tab - 1));
        }
    }
    static const std::regex literal(R"re("(f4cf(\.[A-Za-z][A-Za-z0-9]*)+)")re");
    std::set<std::string> code;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(F4CF_SOURCE_DIR)) {
        if (const auto extension = entry.path().extension(); extension != ".cpp" && extension != ".h") {
            continue;
        }
        const auto text = read(entry.path());
        for (std::sregex_iterator it(text.begin(), text.end(), literal), end; it != end; ++it) {
            code.insert((*it)[1]);
        }
    }
    REQUIRE_FALSE(code.empty());
    for (const auto& key : code) {
        INFO(key);
        CHECK(english.contains(key));
    }
    for (const auto& key : english) {
        INFO(key);
        CHECK((code.contains(key) || (key.ends_with(".flat") && code.contains(key.substr(0, key.size() - 5)))));
    }
}
