#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "SdfEncoding.h"

namespace f4cf::render
{
    /**
     * Where a mod can ship a font to replace the framework's own, relative to the game folder, with
     * {0} the mod's name: Data\Interface\<ModName>\<ModName>.ttf. The primitive renderer and the
     * ImGui panels both draw from it, so every panel keeps one typeface.
     *
     * TrueType, or OpenType of TrueType outlines: the overlay text draws CFF outlines wrong. It is mapped
     * once, the first time any text needs the font, so replacing it takes a restart. A file that will not
     * load, or has no 'H' to size capitals by, is logged and the embedded Roboto Medium used instead.
     * Both take a CJK character the font lacks from Windows' CJK fonts, so a font of the mod's own with
     * CJK glyphs beats them; any other character it lacks draws as '?'. The parser
     * does not bounds-check the file, so a damaged one can crash the game rather than be rejected.
     */
    inline constexpr std::string_view CUSTOM_TEXT_FONT_PATH = "Data\\Interface\\{0}\\{0}.ttf";

    /**
     * Where a mod can ship the bold and the italic face of its font, beside CUSTOM_TEXT_FONT_PATH. Only
     * the ImGui canvases draw them (imgui::canvasFont). A face the mod does not ship is the embedded
     * one: Roboto Black, and Roboto Medium Italic.
     */
    inline constexpr std::string_view CUSTOM_BOLD_FONT_PATH = "Data\\Interface\\{0}\\{0}-Bold.ttf";
    inline constexpr std::string_view CUSTOM_ITALIC_FONT_PATH = "Data\\Interface\\{0}\\{0}-Italic.ttf";

    /**
     * Width of a run of text in the framework's font, in the unit textHeight is given in: from the
     * left edge of the first letter's ink to the right edge of the last, the extent a reader sees
     * and the one the renderer aligns.
     *
     * textHeight is the height of a capital letter - the size every text call in the framework
     * takes. Lowercase ascenders reach a little above it, and descenders below the baseline by
     * textDescent.
     */
    float measureText(std::string_view text, float textHeight);

    /**
     * How many bytes from the start of text fit within maxWidth at textHeight, cut after a whole
     * character: the length to truncate a row to rather than let it spill.
     */
    std::size_t fitText(std::string_view text, float textHeight, float maxWidth);

    /**
     * How far the deepest descender (g, p, y...) reaches below the baseline at textHeight: the room
     * a row needs beneath its capitals.
     */
    float textDescent(float textHeight);

    /**
     * Where a run of text puts its ink and moves the pen, in the unit textHeight is given in - what
     * placing runs one after another needs, where measureText's ink extent alone is not enough.
     */
    struct TextRunMetrics
    {
        // from the run's start to where the character after it would start, spaces included
        float advance = 0.0f;

        // from the run's start to the left edge of its first ink, and to the right edge of its last
        float inkLeft = 0.0f;
        float inkRight = 0.0f;

        // false for a run with no ink, like spaces alone, which leaves both ink edges at 0
        bool hasInk = false;
    };

    /**
     * The pen advance and ink edges of text at textHeight, kerned within the run. Kerning against the
     * character before the run is not included, so runs placed side by side lose only the kerning at
     * their seams.
     */
    TextRunMetrics measureTextRun(std::string_view text, float textHeight);

    std::uint32_t textFontVersion();
}

namespace f4cf::render::internal
{
    /**
     * How a distance-field texel encodes distance, shared with the pixel shader that decodes it: the
     * byte is SDF_ON_EDGE exactly on a glyph's outline and moves by SDF_DISTANCE_SCALE per texel,
     * up going inward and down going outward, saturating SDF_SPREAD_TEXELS from the edge.
     */
    inline constexpr float SDF_ON_EDGE = F4CF_SDF_ON_EDGE;
    inline constexpr int SDF_SPREAD_TEXELS = F4CF_SDF_SPREAD_TEXELS;
    inline constexpr float SDF_DISTANCE_SCALE = SDF_ON_EDGE / static_cast<float>(SDF_SPREAD_TEXELS);

    /**
     * The single-channel distance-field texture the font's glyphs are drawn into as text needs them, of
     * a fixed size, so a glyph's texture coordinates hold while others are added.
     *
     * It also carries a solid block - texels deep inside a shape - so untextured geometry (lines,
     * fills) can go through the same shader by sampling there and come out fully opaque.
     */
    struct FontAtlas
    {
        std::uint32_t width = 0;
        std::uint32_t height = 0;
        float solidU = 0.0f;
        float solidV = 0.0f;
    };

    /**
     * One rectangle of the atlas's level 0 to upload, as a glyph's distance field or the solid block.
     */
    struct AtlasUpload
    {
        std::uint32_t x = 0;
        std::uint32_t y = 0;
        std::uint32_t width = 0;
        std::uint32_t height = 0;
        std::vector<std::uint8_t> texels;
    };

    /**
     * What changed in the atlas since the renderer last took it: whether to clear the texture first, as
     * it is new or starting over, and the rectangles to upload after. The renderer regenerates the mips.
     * No copy of the atlas is kept off the GPU.
     */
    struct AtlasChanges
    {
        bool clear = false;
        std::vector<AtlasUpload> uploads;
    };

    /**
     * Packs rectangles onto shelves left to right, a shelf as tall as its tallest rectangle, the first
     * starting after a reserved corner. A rectangle that fits nowhere is refused, and reset starts over.
     */
    class ShelfPacker
    {
    public:
        ShelfPacker(std::uint32_t width, std::uint32_t height, std::uint32_t gap, std::uint32_t reservedWidth, std::uint32_t reservedHeight);

        std::optional<std::pair<std::uint32_t, std::uint32_t>> place(std::uint32_t width, std::uint32_t height);
        void reset();

    private:
        std::uint32_t _width;
        std::uint32_t _height;
        std::uint32_t _gap;
        std::uint32_t _reservedWidth;
        std::uint32_t _reservedHeight;
        std::uint32_t _shelfX = 0;
        std::uint32_t _shelfY = 0;
        std::uint32_t _shelfHeight = 0;
    };

    /**
     * One glyph to draw: its quad in text-height units (a capital letter is 1 tall) and the atlas
     * rectangle mapped onto it.
     *
     * x runs rightward from the left edge of the run's first ink, y downward from the top of its
     * capitals. The quad is larger than the letter by the distance field's spread.
     */
    struct GlyphQuad
    {
        float x0 = 0.0f;
        float y0 = 0.0f;
        float x1 = 0.0f;
        float y1 = 0.0f;
        float u0 = 0.0f;
        float v0 = 0.0f;
        float u1 = 0.0f;
        float v1 = 0.0f;
    };

    /**
     * A font file: the mod's own when it ships a usable one, the embedded font otherwise.
     */
    struct FontFile
    {
        // the mod's file, mapped for the life of the process, or empty for the embedded font
        std::span<const std::uint8_t> custom;
        std::span<const std::uint8_t> embedded;

        // which of the two it is, for logs
        std::string source;

        std::span<const std::uint8_t> bytes() const
        {
            return custom.empty() ? embedded : custom;
        }
    };

    FontFile resolveFontFile(std::string_view pathFormat, std::span<const std::uint8_t> embedded, std::string_view embeddedName);
    const FontFile& textFontFile();

    const FontAtlas& fontAtlas();
    bool takeAtlasChanges(AtlasChanges& out);
    void waitForGlyphs();
    float layoutText(std::string_view text, float maxWidth, std::vector<GlyphQuad>& out);
}
