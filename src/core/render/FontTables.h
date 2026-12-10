#pragma once

#include <cstdint>
#include <optional>
#include <span>

namespace f4cf::render::internal
{
    /**
     * What the framework reads of a font file's first face before handing it to a rasterizer: where the face starts,
     * the units of its em, its line's ascent and descent, and how its outlines are stored.
     */
    struct FontTables
    {
        // the byte offset of the face's table directory: 0 for a single font, the first face's for a collection
        std::uint32_t faceOffset = 0;

        // font units per em (head), and the line's ascent and descent in them (hhea, descent below 0)
        std::uint16_t unitsPerEm = 0;
        std::int16_t ascent = 0;
        std::int16_t descent = 0;

        // TrueType outlines (glyf), which every rasterizer of the framework draws; CFF ones the overlay text draws wrong
        bool trueTypeOutlines = false;
    };

    std::optional<FontTables> readFontTables(std::span<const std::uint8_t> bytes);
}
