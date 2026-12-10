#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <string>
#include <vector>

#include "TestFiles.h"
#include "TextsChecks.h"

using namespace f4cf;

namespace
{
    constexpr std::string_view ENGLISH =
        "; The English texts of a test mod\r\n"
        "$panel.title\tTEST MOD\r\n"
        "$panel.count\t{} of {}\r\n"
        "$panel.version\t<font color='#AAAAAA'>Version: {clientState:modVersion}</font>\r\n"
        "$panel.path\tSaved in Data\\Test; see [the log]\r\n"
        "$panel.lines\tFirst line,\\nsecond line\r\n";

    // the framework's English, which every translation has too
    constexpr std::string_view FRAMEWORK_KEYS =
        "$f4cf.switcher.off\tAus\r\n"
        "$f4cf.switcher.on\tAn\r\n"
        "$f4cf.keyboard.space\tLeertaste\r\n"
        "$f4cf.keyboard.clear\tLeeren\r\n"
        "$f4cf.keyboard.done\tFertig\r\n"
        "$f4cf.wrist.restore\tANZEIGEN\r\n"
        "$f4cf.wrist.exit\tBEENDEN\r\n";

    bool has(const std::vector<std::string>& problems, const std::string_view line)
    {
        return std::ranges::any_of(problems, [line](const std::string& problem) {
            return problem.starts_with(line);
        });
    }

    /**
     * ASCII and UTF-8 text as a UTF-16 LE file with its byte order mark, as the game's translation files are. Only
     * ASCII is widened by byte, which the test's text is.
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

TEST_CASE("TextsChecks: a translation that reorders its values and has ; [ ] \\ and CJK passes, beside another set's English")
{
    const test_files::TempFolder folder;
    test_files::writeFile(folder.file("TestMod_en.txt"), std::string(ENGLISH));
    test_files::writeFile(folder.file("TestMod_Other_en.txt"), "$other.title\tOTHER\r\n");
    test_files::writeFile(folder.file("TestMod_de.txt"),
        "; A test translation\r\n"
        "$panel.title\tTEST-MOD\r\n"
        "$panel.count\t{1} von {0}\r\n"
        "$panel.version\t<font color='#AAAAAA'>Version: {clientState:modVersion}</font>\r\n"
        "$panel.path\tGespeichert in Data\\Test; siehe [das Log] \xE6\x97\xA5\xE6\x9C\xAC\r\n"
        "$panel.lines\tErste Zeile,\\nzweite Zeile\r\n" +
            std::string(FRAMEWORK_KEYS));

    CHECK(f4cf::test::translationFiles(folder.path / "TestMod_en.txt") == std::vector{ folder.path / "TestMod_de.txt" });
    CHECK(f4cf::test::translationProblems(folder.path / "TestMod_en.txt").empty());
}

TEST_CASE("TextsChecks: a translation with one problem of each kind has each reported, and its title's [ is none")
{
    const test_files::TempFolder folder;
    test_files::writeFile(folder.file("TestMod_en.txt"), std::string(ENGLISH));
    test_files::writeFile(folder.file("TestMod_de.txt"),
        "$panel.title\tTEST-MOD [\r\n"
        "$panel.count\t{} von\r\n"
        "$panel.version\tVersion: {clientState:modVersion}\r\n"
        "$panel.path\t \r\n"
        "$panel.extra\tNOT IN THE ENGLISH\r\n" +
            std::string(FRAMEWORK_KEYS));

    const auto problems = f4cf::test::translationProblems(folder.path / "TestMod_en.txt");

    CHECK(problems.size() == 5);
    CHECK(has(problems, "TestMod_de.txt: panel.count does not keep the English text's values and tags"));
    CHECK(has(problems, "TestMod_de.txt: panel.version does not keep the English text's values and tags"));
    CHECK(has(problems, "TestMod_de.txt: panel.path is empty"));
    CHECK(has(problems, "TestMod_de.txt: misses panel.lines"));
    CHECK(has(problems, "TestMod_de.txt: panel.extra is no key of the English"));
}

TEST_CASE("TextsChecks: a UTF-16 translation is checked as the game reads it")
{
    const test_files::TempFolder folder;
    test_files::writeFile(folder.file("TestMod_en.txt"), "$panel.count\t{} of {}\r\n");
    test_files::writeFile(folder.file("TestMod_fr.txt"), asUtf16Le("$panel.count\t{} sur\r\n" + std::string(FRAMEWORK_KEYS)));

    const auto problems = f4cf::test::translationProblems(folder.path / "TestMod_en.txt");

    REQUIRE(problems.size() == 1);
    CHECK(has(problems, "TestMod_fr.txt: panel.count does not keep"));
}

TEST_CASE("TextsChecks: a missing English file is a problem")
{
    const test_files::TempFolder folder;

    CHECK(f4cf::test::translationProblems(folder.path / "TestMod_en.txt").size() == 1);
}

TEST_CASE("TextsChecks: the keys the code shows against the English, both ways, with plurals, flat keys and $ tokens")
{
    const test_files::TempFolder folder;
    test_files::writeFile(folder.file("TestMod_en.txt"),
        "$panel.title\tTitle\r\n"
        "$panel.title.flat\tTitle on flat\r\n"
        "$changes.count.one\t{} change\r\n"
        "$changes.count.other\t{} changes\r\n"
        "$panel.unused\tNever shown\r\n");
    std::filesystem::create_directories(folder.path / "src" / "ui");
    test_files::writeFile(folder.file("src/ui/Panel.cpp"),
        "text(\"panel.title\"); pluralText(\"changes.count\", n);\n"
        "text(\"panel.missing\"); log(\"other.area.key\"); open(\"file.txt\");\n");
    test_files::writeFile(folder.file("src/spec.json"), R"({ "text": "$panel.token" })");
    test_files::writeFile(folder.file("src/notes.md"), "\"panel.inNotes\"");

    const auto files = f4cf::test::filesUnder(folder.path / "src", { ".cpp", ".h", "spec.json" });
    REQUIRE(files.size() == 2);
    const auto problems = f4cf::test::codeKeyProblems(folder.path / "TestMod_en.txt", files, { .pluralFunctions = { "pluralText" } });

    CHECK(problems.size() == 3);
    CHECK(has(problems, "panel.missing is shown, and not in the English"));
    CHECK(has(problems, "panel.token is shown, and not in the English"));
    CHECK(has(problems, "panel.unused is in the English, and not shown"));
}

TEST_CASE("TextsChecks: a key built at run time is shown by the literal it starts from, and the ids its places take are no keys")
{
    const test_files::TempFolder folder;
    test_files::writeFile(folder.file("TestMod_en.txt"),
        "$action.items.add\tAdd\r\n"
        "$action.items.add.help\tAdds the item.\r\n"
        "$action.player.god.mode\tGod mode\r\n"
        "$world.month.1\tJanuary\r\n"
        "$world.month.2\tFebruary\r\n"
        "$page.player.cheats\tCheats\r\n"
        "$items.section.help.one\t{} item\r\n"
        "$items.section.help.other\t{} items\r\n"
        "$items.add.done\tAdded.\r\n"
        "$player.cheat.on\t{} on.\r\n"
        "$panel.title\tTitle\r\n"
        "$panel.close\tClose\r\n"
        "$panel.close.help\tCloses the panel.\r\n"
        "$panel.unused\tNever shown\r\n");
    test_files::writeFile(folder.file("Panel.cpp"),
        "constexpr auto CLOSE_KEY = \"panel.close\"; text(CLOSE_KEY); text(std::string(CLOSE_KEY) + \".help\");\n"
        "text(\"action.\" + id); text(\"action.\" + id + \".help\");\n"
        "text(std::format(\"world.month.{}\", month)); text(std::format(\"page.{}.{}\", area, page));\n"
        "list.headingHelp = \"items.section\"; pluralText(help + \".help\", n, n);\n"
        "registry.add({ .id = \"items.add\" }); registry.add({ .id = \"player.god.mode\" }); registry.add({ .id = \"player.noClip\" });\n"
        "text(\"items.add.done\"); text(\"player.cheat.on\"); text(\"panel.title\"); text(\"panel.titel\"); text(std::format(\"other.{}\", n));\n");

    const auto problems = f4cf::test::codeKeyProblems(folder.path / "TestMod_en.txt", { folder.path / "Panel.cpp" });

    CHECK(problems.size() == 3);
    // a typo and an id of no English key are still shown keys, and an English key nothing shows is still unused
    CHECK(has(problems, "panel.titel is shown, and not in the English"));
    CHECK(has(problems, "player.noClip is shown, and not in the English"));
    CHECK(has(problems, "panel.unused is in the English, and not shown"));
}

TEST_CASE("TextsChecks: a plural function's key needs both forms")
{
    const test_files::TempFolder folder;
    test_files::writeFile(folder.file("TestMod_en.txt"), "$changes.count.one\t{} change\r\n");
    test_files::writeFile(folder.file("Panel.cpp"), "pluralText(\"changes.count\", n);\n");

    const auto problems = f4cf::test::codeKeyProblems(folder.path / "TestMod_en.txt", { folder.path / "Panel.cpp" }, { .pluralFunctions = { "pluralText" } });

    REQUIRE(problems.size() == 1);
    CHECK(has(problems, "changes.count.other is shown, and not in the English"));
}
