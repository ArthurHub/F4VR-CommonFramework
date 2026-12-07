#pragma once

#include <filesystem>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

// The checks of a mod's texts files (core/common/Texts.h) for its unit tests, from F4CF::test_texts
// (docs/mod-tests.md). Each returns its problems, one line each, so a test fails on each with FAIL_CHECK.

namespace f4cf::test
{
    /**
     * The options of codeKeyProblems: the functions that take a plural key, whose `<key>.one` and `<key>.other` the
     * English has, as `pluralText` in `pluralText("changes.count", n)`.
     */
    struct CodeKeysOptions
    {
        std::vector<std::string> pluralFunctions;
    };

    std::vector<std::filesystem::path> translationFiles(const std::filesystem::path& modEnglish);
    std::vector<std::string> translationProblems(const std::filesystem::path& modEnglish);
    std::vector<std::filesystem::path> filesUnder(const std::filesystem::path& folder, std::initializer_list<std::string_view> endings);
    std::vector<std::string> codeKeyProblems(const std::filesystem::path& modEnglish, const std::vector<std::filesystem::path>& files, const CodeKeysOptions& options = {});
}
