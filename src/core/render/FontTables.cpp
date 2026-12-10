#include "FontTables.h"

#include <cstddef>
#include <string_view>

namespace
{
    // the sizes of an sfnt's table directory header and of each table record after it
    constexpr std::size_t OFFSET_TABLE_SIZE = 12;
    constexpr std::size_t TABLE_RECORD_SIZE = 16;

    // where the fields read sit in their tables
    constexpr std::size_t HEAD_UNITS_PER_EM = 18;
    constexpr std::size_t HHEA_ASCENT = 4;
    constexpr std::size_t HHEA_DESCENT = 6;

    std::uint16_t readU16(const std::span<const std::uint8_t> bytes, const std::size_t at)
    {
        return static_cast<std::uint16_t>(bytes[at] << 8 | bytes[at + 1]);
    }

    std::uint32_t readU32(const std::span<const std::uint8_t> bytes, const std::size_t at)
    {
        return static_cast<std::uint32_t>(bytes[at]) << 24 | static_cast<std::uint32_t>(bytes[at + 1]) << 16 | static_cast<std::uint32_t>(bytes[at + 2]) << 8 |
               static_cast<std::uint32_t>(bytes[at + 3]);
    }

    bool fits(const std::span<const std::uint8_t> bytes, const std::size_t at, const std::size_t size)
    {
        return at <= bytes.size() && size <= bytes.size() - at;
    }

    /**
     * Where a table starts, when the face has it and it holds at least size bytes inside the file.
     */
    std::optional<std::size_t> findTable(const std::span<const std::uint8_t> bytes, const std::uint32_t faceOffset, const std::string_view tag, const std::size_t size)
    {
        const std::uint16_t tables = readU16(bytes, faceOffset + 4);
        for (std::size_t i = 0; i < tables; ++i) {
            const std::size_t record = faceOffset + OFFSET_TABLE_SIZE + i * TABLE_RECORD_SIZE;
            if (!fits(bytes, record, TABLE_RECORD_SIZE)) {
                return std::nullopt;
            }
            if (std::string_view(reinterpret_cast<const char*>(bytes.data() + record), 4) != tag) {
                continue;
            }
            const std::uint32_t offset = readU32(bytes, record + 8);
            const std::uint32_t length = readU32(bytes, record + 12);
            if (length < size || !fits(bytes, offset, length)) {
                return std::nullopt;
            }
            return offset;
        }
        return std::nullopt;
    }
}

namespace f4cf::render::internal
{
    /**
     * The tables of a TrueType or OpenType file's first face, or of a collection's (.ttc) first face, checked against
     * the file's size so a damaged file gives none rather than a read past its end. None when the bytes are not a font
     * or lack the head or hhea table.
     */
    std::optional<FontTables> readFontTables(const std::span<const std::uint8_t> bytes)
    {
        if (!fits(bytes, 0, OFFSET_TABLE_SIZE)) {
            return std::nullopt;
        }

        FontTables tables;
        if (std::string_view(reinterpret_cast<const char*>(bytes.data()), 4) == "ttcf") {
            // a collection: its header counts the faces at 8 and lists their offsets from 12
            if (!fits(bytes, 12, 4) || readU32(bytes, 8) == 0) {
                return std::nullopt;
            }
            tables.faceOffset = readU32(bytes, 12);
        }
        if (!fits(bytes, tables.faceOffset, OFFSET_TABLE_SIZE)) {
            return std::nullopt;
        }

        const auto head = findTable(bytes, tables.faceOffset, "head", HEAD_UNITS_PER_EM + 2);
        const auto hhea = findTable(bytes, tables.faceOffset, "hhea", HHEA_DESCENT + 2);
        if (!head || !hhea) {
            return std::nullopt;
        }
        tables.unitsPerEm = readU16(bytes, *head + HEAD_UNITS_PER_EM);
        tables.ascent = static_cast<std::int16_t>(readU16(bytes, *hhea + HHEA_ASCENT));
        tables.descent = static_cast<std::int16_t>(readU16(bytes, *hhea + HHEA_DESCENT));
        tables.trueTypeOutlines = findTable(bytes, tables.faceOffset, "glyf", 0).has_value();
        if (tables.unitsPerEm == 0 || tables.ascent <= tables.descent) {
            return std::nullopt;
        }
        return tables;
    }
}
