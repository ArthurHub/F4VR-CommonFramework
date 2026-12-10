#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <string_view>
#include <vector>

#include "core/render/FontTables.h"

using f4cf::render::internal::readFontTables;

namespace
{
    void putU16(std::vector<std::uint8_t>& bytes, const std::size_t at, const std::uint16_t value)
    {
        bytes[at] = static_cast<std::uint8_t>(value >> 8);
        bytes[at + 1] = static_cast<std::uint8_t>(value);
    }

    void putU32(std::vector<std::uint8_t>& bytes, const std::size_t at, const std::uint32_t value)
    {
        putU16(bytes, at, static_cast<std::uint16_t>(value >> 16));
        putU16(bytes, at + 2, static_cast<std::uint16_t>(value));
    }

    void putTag(std::vector<std::uint8_t>& bytes, const std::size_t at, const std::string_view tag)
    {
        for (std::size_t i = 0; i < 4; ++i) {
            bytes[at + i] = static_cast<std::uint8_t>(tag[i]);
        }
    }

    /**
     * A font face at offset in bytes, grown to fit: a table directory of head, hhea and the outline table, then the
     * tables, each 64 bytes, with head's units per em and hhea's ascent and descent set.
     */
    void addFace(std::vector<std::uint8_t>& bytes, const std::size_t offset, const std::string_view outlines, const std::uint16_t unitsPerEm, const std::int16_t ascent,
        const std::int16_t descent)
    {
        constexpr std::size_t tableSize = 64;
        const std::string_view tags[] = { "head", "hhea", outlines };
        const std::size_t directory = 12 + 16 * std::size(tags);
        bytes.resize(offset + directory + tableSize * std::size(tags));
        putU32(bytes, offset, 0x00010000);
        putU16(bytes, offset + 4, static_cast<std::uint16_t>(std::size(tags)));
        for (std::size_t i = 0; i < std::size(tags); ++i) {
            const std::size_t record = offset + 12 + 16 * i;
            putTag(bytes, record, tags[i]);
            putU32(bytes, record + 8, static_cast<std::uint32_t>(offset + directory + tableSize * i));
            putU32(bytes, record + 12, tableSize);
        }
        putU16(bytes, offset + directory + 18, unitsPerEm);
        putU16(bytes, offset + directory + tableSize + 4, static_cast<std::uint16_t>(ascent));
        putU16(bytes, offset + directory + tableSize + 6, static_cast<std::uint16_t>(descent));
    }
}

TEST_CASE("FontTables: a font's units per em, ascent and descent, and whether its outlines are TrueType")
{
    std::vector<std::uint8_t> bytes;
    addFace(bytes, 0, "glyf", 2048, 1900, -500);

    const auto tables = readFontTables(bytes);
    REQUIRE(tables);
    CHECK(tables->faceOffset == 0);
    CHECK(tables->unitsPerEm == 2048);
    CHECK(tables->ascent == 1900);
    CHECK(tables->descent == -500);
    CHECK(tables->trueTypeOutlines);
}

TEST_CASE("FontTables: a font of CFF outlines is read, and not TrueType")
{
    std::vector<std::uint8_t> bytes;
    addFace(bytes, 0, "CFF ", 1000, 880, -120);

    const auto tables = readFontTables(bytes);
    REQUIRE(tables);
    CHECK(tables->unitsPerEm == 1000);
    CHECK_FALSE(tables->trueTypeOutlines);
}

TEST_CASE("FontTables: a collection's first face is read where its header points")
{
    std::vector<std::uint8_t> bytes(32);
    putTag(bytes, 0, "ttcf");
    putU32(bytes, 4, 0x00010000);
    putU32(bytes, 8, 1);
    putU32(bytes, 12, 32);
    addFace(bytes, 32, "glyf", 2048, 2100, -400);

    const auto tables = readFontTables(bytes);
    REQUIRE(tables);
    CHECK(tables->faceOffset == 32);
    CHECK(tables->ascent == 2100);
    CHECK(tables->trueTypeOutlines);
}

TEST_CASE("FontTables: what is no font, or is cut short, gives none rather than a read past its end")
{
    CHECK_FALSE(readFontTables({}));

    std::vector<std::uint8_t> bytes;
    addFace(bytes, 0, "glyf", 2048, 1900, -500);
    auto cut = bytes;
    // into the hhea table, the outline table after it gone
    cut.resize(cut.size() - 100);
    CHECK_FALSE(readFontTables(cut));

    // a collection whose face lies past the file's end
    std::vector<std::uint8_t> collection(16);
    putTag(collection, 0, "ttcf");
    putU32(collection, 8, 1);
    putU32(collection, 12, 4096);
    CHECK_FALSE(readFontTables(collection));

    // no units per em, which nothing can be scaled by
    std::vector<std::uint8_t> noEm;
    addFace(noEm, 0, "glyf", 0, 1900, -500);
    CHECK_FALSE(readFontTables(noEm));
}
