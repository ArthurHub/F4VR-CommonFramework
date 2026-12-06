#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>
#include <vector>

#include "core/common/LineBreaks.h"

using namespace f4cf::common;

namespace
{
    /**
     * A text cut into the pieces a line may break after.
     */
    std::vector<std::string> pieces(const std::string_view text)
    {
        std::vector<std::string> out;
        for (std::size_t start = 0; start < text.size();) {
            const auto end = nextLineBreak(text, start);
            out.emplace_back(text.substr(start, end - start));
            start = end;
        }
        return out;
    }

    using Pieces = std::vector<std::string>;
}

TEST_CASE("LineBreaks: Latin breaks after its spaces, which stay with the word before them")
{
    CHECK(pieces("Holster size") == Pieces{ "Holster ", "size" });
    CHECK(pieces("a  b ") == Pieces{ "a  ", "b " });
    CHECK(pieces("  lead") == Pieces{ "  ", "lead" });
    CHECK(pieces("word") == Pieces{ "word" });
    CHECK(pieces("").empty());
}

TEST_CASE("LineBreaks: Chinese and Japanese break between any two characters, and beside the text around them")
{
    CHECK(pieces("设置枪套") == Pieces{ "设", "置", "枪", "套" });
    CHECK(pieces("Press 扳机键") == Pieces{ "Press ", "扳", "机", "键" });
    CHECK(pieces("键Trigger 键") == Pieces{ "键", "Trigger ", "键" });
    CHECK(pieces("ホルスター") == Pieces{ "ホ", "ル", "ス", "ター" });
}

TEST_CASE("LineBreaks: kinsoku keeps a closing mark off a line's start, and an opening one off its end")
{
    CHECK(pieces("保存しました。次へ") == Pieces{ "保", "存", "し", "ま", "し", "た。", "次", "へ" });
    CHECK(pieces("「設定」を") == Pieces{ "「設", "定」", "を" });
    CHECK(pieces("ちょっと") == Pieces{ "ちょっ", "と" });
    CHECK(pieces("设置，完成！") == Pieces{ "设", "置，", "完", "成！" });
    CHECK(pieces("(设置)") == Pieces{ "(设", "置)" });
    CHECK(pieces("佐々木") == Pieces{ "佐々", "木" });
}

TEST_CASE("LineBreaks: Korean breaks at its spaces only")
{
    CHECK(pieces("설정이 저장되었습니다") == Pieces{ "설정이 ", "저장되었습니다" });
    // a Han character beside Hangul breaks between them, as Chinese does
    CHECK(pieces("설정設定") == Pieces{ "설정", "設", "定" });
}

TEST_CASE("LineBreaks: a broken UTF-8 byte is a character of its own, and the text still breaks")
{
    const std::string text = std::string("a\xFF") + " b";
    CHECK(pieces(text) == Pieces{ "a\xFF ", "b" });
}

TEST_CASE("LineBreaks: the scripts the search matches inside a word")
{
    CHECK(isCjk(U'设'));
    CHECK(isCjk(U'ホ'));
    CHECK(isCjk(U'설'));
    CHECK_FALSE(isCjk(U'a'));
    CHECK_FALSE(isCjk(U'Ж'));
    CHECK(containsCjk("Holster 설정"));
    CHECK_FALSE(containsCjk("Holster size"));

    CHECK(breaksBetweenCharacters(U'设'));
    CHECK(breaksBetweenCharacters(U'。'));
    CHECK_FALSE(breaksBetweenCharacters(U'설'));
    CHECK_FALSE(breaksBetweenCharacters(U'a'));
}
