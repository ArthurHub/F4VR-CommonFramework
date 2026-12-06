#include "TextFont.h"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <format>
#include <mutex>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <thread>
#include <unordered_map>

#include "CjkFonts.h"
#include "MappedFile.h"
#include "core/ModBase.h"
#include "core/common/LineBreaks.h"

// Vendored in external/stb rather than taken from the imgui port, so text works with
// F4CF_WITH_IMGUI_UI off. STBTT_STATIC keeps every function private to this file, so it cannot
// collide with the copy Dear ImGui compiles into its own library.
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

namespace f4cf::render::internal
{
    // Roboto-Medium.ttf, compiled in by cmake/embed-binary.cmake (see CMakeLists.txt)
    extern const std::uint8_t TEXT_FONT_TTF[];
    extern const std::size_t TEXT_FONT_TTF_SIZE;
}

namespace
{
    using f4cf::render::internal::AtlasChanges;
    using f4cf::render::internal::AtlasUpload;
    using f4cf::render::internal::FontAtlas;
    using f4cf::render::internal::GlyphQuad;
    using f4cf::render::internal::ShelfPacker;

    // Capital height the glyphs are rasterized at, in atlas texels. The distance field stays sharp
    // magnified to several times this, and the renderer's mip chain covers smaller.
    constexpr float CAP_HEIGHT_TEXELS = 40.0f;

    // The atlas's fixed size: about 1100 glyphs of a Latin or CJK font at CAP_HEIGHT_TEXELS. Full, it
    // starts over with the glyphs drawn from then on.
    constexpr std::uint32_t ATLAS_SIZE = 2048;

    // Empty texels between packed glyphs, so filtering at a quad's edge reads none of its neighbour.
    constexpr std::uint32_t GLYPH_GAP_TEXELS = 2;

    // The solid block sits in the atlas's top-left corner, and the first shelf's glyphs start this
    // far along: mip levels coarse enough to blend the two are too coarse for a legible glyph.
    constexpr std::uint32_t SOLID_BLOCK_TEXELS = 8;
    constexpr std::uint32_t SOLID_BLOCK_CLEARANCE_TEXELS = 24;

    // The characters whose deepest descender is the room a row keeps below its baseline: printable ASCII,
    // then the Latin-1 supplement. Read as the font loads, metrics only, so it holds as other glyphs come.
    constexpr std::pair<char32_t, char32_t> DESCENT_RANGES[] = { { 0x20, 0x7E }, { 0xA0, 0xFF } };

    // The key of the blank a CJK character draws as until the CJK fonts load: no font's glyph, one em wide.
    constexpr std::uint32_t PLACEHOLDER_KEY = 0xFFFFFFFF;

    // Changes as the glyphs text is laid out with change under it: the CJK fonts loading, or reordered for a language.
    std::atomic<std::uint32_t> g_fontVersion = 0;

    /**
     * One font file the glyphs come from, with its scale: font units to capital heights, and to atlas
     * texels. A character comes from the first face that has it: the main font, then the CJK fonts.
     */
    struct Face
    {
        stbtt_fontinfo info{};
        float heightsPerUnit = 0.0f;
        float texelsPerUnit = 0.0f;
    };

    /**
     * Where a glyph's distance field is: not asked for (or dropped as the atlas started over), being
     * drawn by the worker, or in the atlas, where quad is its rectangle.
     */
    enum class RasterState : std::uint8_t
    {
        Unrequested,
        Pending,
        Placed
    };

    /**
     * One glyph's metrics, in capital heights relative to its pen position, and its distance field's
     * place in the atlas once drawn: the quad x rightward, y downward from the top of the capitals.
     */
    struct Glyph
    {
        float advance = 0.0f;

        // horizontal extent of the ink itself, which is what alignment and fitting measure
        float inkLeft = 0.0f;
        float inkRight = 0.0f;
        bool hasInk = false;

        RasterState state = RasterState::Unrequested;
        GlyphQuad quad{};
    };

    /**
     * A glyph's distance field as the worker drew it, waiting for the render thread to pack it.
     */
    struct Raster
    {
        std::uint32_t key = 0;

        // the CJK fonts' order it was drawn in, as a key of a CJK font names another glyph once they are reordered
        std::uint32_t cjkOrder = 0;
        std::vector<std::uint8_t> texels;
        int width = 0;
        int height = 0;
        int offsetX = 0;
        int offsetY = 0;
    };

    /**
     * A glyph's key: its face in the top byte, its index in that font below.
     */
    std::uint32_t glyphKey(const std::uint32_t face, const int index)
    {
        return face << 24 | static_cast<std::uint32_t>(index);
    }

    bool isCjkFontKey(const std::uint32_t key)
    {
        return key != PLACEHOLDER_KEY && key >> 24 != 0;
    }

    /**
     * Whether a character the main font lacks is one the CJK fonts are loaded for: a Chinese, Japanese or Korean
     * letter, or CJK punctuation or a full-width form.
     */
    bool wantsCjkFont(const char32_t c)
    {
        return f4cf::common::isCjk(c) || f4cf::common::breaksBetweenCharacters(c);
    }

    /**
     * Decode the UTF-8 sequence starting at text[pos] and advance pos past it.
     *
     * A malformed byte decodes to U+FFFD and is skipped on its own, so a bad string still draws -
     * with a '?' where the damage is - instead of losing everything after it.
     */
    char32_t decodeUtf8(const std::string_view text, std::size_t& pos)
    {
        const auto lead = static_cast<unsigned char>(text[pos]);
        const std::size_t length = lead < 0x80 ? 1 : (lead >> 5) == 0x06 ? 2 : (lead >> 4) == 0x0E ? 3 : (lead >> 3) == 0x1E ? 4 : 0;
        if (length == 0 || pos + length > text.size()) {
            ++pos;
            return 0xFFFD;
        }

        auto codepoint = static_cast<char32_t>(length == 1 ? lead : lead & (0x7F >> length));
        for (std::size_t i = 1; i < length; ++i) {
            const auto next = static_cast<unsigned char>(text[pos + i]);
            if ((next & 0xC0) != 0x80) {
                ++pos;
                return 0xFFFD;
            }
            codepoint = (codepoint << 6) | (next & 0x3F);
        }
        pos += length;
        return codepoint;
    }

    /**
     * Whether bytes hold a font the atlas can be built from: one stb_truetype parses, with an 'H' to
     * measure capitals by.
     */
    bool isUsableFont(const std::span<const std::uint8_t> bytes)
    {
        if (bytes.size() < 12) {
            return false; // shorter than a font's table directory header
        }
        const int offset = stbtt_GetFontOffsetForIndex(bytes.data(), 0);
        stbtt_fontinfo info{};
        return offset >= 0 && static_cast<std::size_t>(offset) < bytes.size() && stbtt_InitFont(&info, bytes.data(), offset) != 0 && stbtt_FindGlyphIndex(&info, 'H') != 0;
    }

    /**
     * The text font's glyphs, drawn as text needs them: one instance, shared by the game thread, which
     * measures text, the render thread, which lays it out and uploads the atlas, and a worker thread,
     * which draws the distance fields.
     *
     * A character's metrics are read from the font the first time it is looked up, on the thread that
     * looks, and its distance field is queued for the worker then, so text measured on the game thread
     * is usually drawn by the time the render thread lays it out. The render thread packs what the
     * worker drew into the atlas (takeAtlasChanges) before it lays out a frame; a glyph not packed yet
     * is skipped and shows a frame or two later. One mutex guards it all; the worker draws outside it,
     * as stb_truetype only reads the font. Never destroyed, and its worker detached, so nothing waits on
     * a thread as the process exits.
     *
     * A CJK character the main font lacks is a blank one em wide until the CJK fonts load (CjkFonts), which it
     * starts, or at once where the text's language is CJK; then the fonts join after the main one, and text is laid
     * out again (textFontVersion). A new language reorders them, and the glyphs of the CJK fonts are read again.
     */
    class GlyphCache
    {
    public:
        static GlyphCache& get()
        {
            static GlyphCache& instance = *new GlyphCache();
            return instance;
        }

        bool loaded() const
        {
            return _loaded;
        }

        float descent() const
        {
            return _descent;
        }

        /**
         * Walk text character by character with kerning applied, calling visit(glyph, pen, end) with
         * the pen position the glyph sits at and the byte offset just past it. visit returns false to
         * stop the walk there. Holds the lock throughout, so visit takes no other.
         */
        template <typename Visit>
        void walk(const std::string_view text, Visit&& visit)
        {
            if (!_loaded) {
                return;
            }

            std::scoped_lock lock(_mutex);
            syncCjkFonts();
            float pen = 0.0f;
            std::optional<std::uint32_t> previous;
            std::size_t pos = 0;
            while (pos < text.size()) {
                const std::uint32_t key = keyOf(decodeUtf8(text, pos));
                if (previous) {
                    pen += kerning(*previous, key);
                }
                Glyph& glyph = _glyphs.at(key);
                if (glyph.hasInk && glyph.state == RasterState::Unrequested) {
                    request(key, glyph);
                }
                if (!visit(static_cast<const Glyph&>(glyph), pen, pos)) {
                    return;
                }
                pen += glyph.advance;
                previous = key;
            }
        }

        /**
         * Pack what the worker drew into the atlas and hand over the images to upload, each in its place,
         * for the render thread. A full atlas starts over: the texture is cleared, and every glyph it held
         * goes back to unrequested, asked for again as text is next laid out. False when nothing changed.
         */
        bool takeAtlasChanges(AtlasChanges& out)
        {
            std::scoped_lock lock(_mutex);
            for (Raster& raster : _ready) {
                place(std::move(raster));
            }
            _ready.clear();

            out.clear = _clearPending;
            out.uploads = std::move(_uploads);
            _clearPending = false;
            _uploads.clear();
            return out.clear || !out.uploads.empty();
        }

        /**
         * Block until the worker has drawn every glyph asked for so far.
         */
        void waitIdle()
        {
            std::unique_lock lock(_mutex);
            _idle.wait(lock, [this] {
                return _queue.empty() && !_drawing;
            });
        }

    private:
        GlyphCache()
            : _packer(ATLAS_SIZE, ATLAS_SIZE, GLYPH_GAP_TEXELS, SOLID_BLOCK_CLEARANCE_TEXELS, SOLID_BLOCK_TEXELS)
        {
            // a texture made without data is undefined, so it is cleared before the first upload
            addSolidBlock();
            const auto& file = f4cf::render::internal::textFontFile();
            Face face;
            const unsigned char* data = file.bytes().data();
            if (!stbtt_InitFont(&face.info, data, stbtt_GetFontOffsetForIndex(data, 0))) {
                logger::error("Text font: {} failed to load; text will not draw", file.source);
                return;
            }

            // text height is a capital letter's, so it is measured off one
            int capLeft = 0;
            int capBottom = 0;
            int capRight = 0;
            int capTop = 0;
            const int capGlyph = stbtt_FindGlyphIndex(&face.info, 'H');
            if (capGlyph == 0 || !stbtt_GetGlyphBox(&face.info, capGlyph, &capLeft, &capBottom, &capRight, &capTop) || capTop <= 0) {
                logger::error("Text font: {} has no usable 'H' to measure capitals by; text will not draw", file.source);
                return;
            }
            face.heightsPerUnit = 1.0f / static_cast<float>(capTop);
            face.texelsPerUnit = CAP_HEIGHT_TEXELS / static_cast<float>(capTop);
            _emHeights = face.heightsPerUnit / stbtt_ScaleForMappingEmToPixels(&face.info, 1.0f);
            _faces.push_back(face);
            _loaded = true;

            // where the text's language is CJK, the CJK fonts are loaded now rather than at the first character
            if (auto& cjk = f4cf::render::internal::CjkFonts::get(); cjk.languageIsCjk()) {
                cjk.requestLoad();
            }

            std::scoped_lock lock(_mutex);
            _glyphs.emplace(PLACEHOLDER_KEY, Glyph{ .advance = _emHeights });
            for (const auto [first, last] : DESCENT_RANGES) {
                for (char32_t codepoint = first; codepoint <= last; ++codepoint) {
                    keyOf(codepoint);
                }
            }
            _readingDescent = false;
            std::thread([this] {
                workerLoop();
            }).detach();
            logger::info("Text font: {}, glyphs drawn as text needs them on a {}x{} distance-field atlas", file.source, ATLAS_SIZE, ATLAS_SIZE);
        }

        /**
         * The glyph a character draws with, its metrics read the first time: from the first face that
         * has it, a control character as a space, and one no face has as '?'. A CJK character no face has
         * while the CJK fonts aren't in starts their load and is a blank meanwhile, which isn't kept, so the
         * character is looked up again once they are.
         */
        std::uint32_t keyOf(const char32_t codepoint)
        {
            if (const auto found = _keys.find(codepoint); found != _keys.end()) {
                return found->second;
            }

            const char32_t wanted = codepoint < 0x20 ? U' ' : codepoint;
            std::uint32_t faceIndex = 0;
            int index = 0;
            for (std::uint32_t i = 0; i < _faces.size() && index == 0; ++i) {
                index = stbtt_FindGlyphIndex(&_faces[i].info, static_cast<int>(wanted));
                faceIndex = i;
            }
            if (index == 0) {
                if (!_cjkFontsIn && !_readingDescent && wantsCjkFont(wanted)) {
                    f4cf::render::internal::CjkFonts::get().requestLoad();
                    return PLACEHOLDER_KEY;
                }
                faceIndex = 0;
                index = stbtt_FindGlyphIndex(&_faces[0].info, '?');
            }

            const std::uint32_t key = glyphKey(faceIndex, index);
            if (!_glyphs.contains(key)) {
                _glyphs.emplace(key, readMetrics(_faces[faceIndex], index));
            }
            _keys.emplace(codepoint, key);
            return key;
        }

        /**
         * A glyph's advance and ink, in capital heights.
         */
        Glyph readMetrics(const Face& face, const int index)
        {
            Glyph glyph;
            int advance = 0;
            int bearing = 0;
            stbtt_GetGlyphHMetrics(&face.info, index, &advance, &bearing);
            glyph.advance = static_cast<float>(advance) * face.heightsPerUnit;

            int inkLeft = 0;
            int inkBottom = 0;
            int inkRight = 0;
            int inkTop = 0;
            if (!stbtt_IsGlyphEmpty(&face.info, index) && stbtt_GetGlyphBox(&face.info, index, &inkLeft, &inkBottom, &inkRight, &inkTop)) {
                glyph.hasInk = true;
                glyph.inkLeft = static_cast<float>(inkLeft) * face.heightsPerUnit;
                glyph.inkRight = static_cast<float>(inkRight) * face.heightsPerUnit;
                if (_readingDescent) {
                    _descent = (std::max)(_descent, static_cast<float>(-inkBottom) * face.heightsPerUnit);
                }
            }
            return glyph;
        }

        /**
         * The extra advance between two glyphs, looked up once per pair, since a lookup through the
         * font's GPOS table is too slow to repeat per character per frame. Glyphs of two faces have none,
         * and neither have the CJK fonts' glyphs: theirs is almost always none, and every new pair would be kept.
         */
        float kerning(const std::uint32_t left, const std::uint32_t right)
        {
            if (left >> 24 != right >> 24 || left >> 24 != 0) {
                return 0.0f;
            }
            const std::uint64_t pair = static_cast<std::uint64_t>(left) << 32 | right;
            if (const auto found = _kerning.find(pair); found != _kerning.end()) {
                return found->second;
            }
            const Face& face = _faces[left >> 24];
            const int adjust = stbtt_GetGlyphKernAdvance(&face.info, static_cast<int>(left & 0xFFFFFF), static_cast<int>(right & 0xFFFFFF));
            const float value = static_cast<float>(adjust) * face.heightsPerUnit;
            _kerning.emplace(pair, value);
            return value;
        }

        void request(const std::uint32_t key, Glyph& glyph)
        {
            glyph.state = RasterState::Pending;
            _queue.push_back(key);
            _wake.notify_one();
        }

        /**
         * Takes the CJK fonts in after the main one once they are loaded, and again in a new order when the text's
         * language reorders them: the glyphs of the CJK fonts, and the blanks, are dropped and looked up again, and
         * text is laid out again. Where the new language is CJK, starts their load. Under the lock.
         */
        void syncCjkFonts()
        {
            auto& cjk = f4cf::render::internal::CjkFonts::get();
            const auto generation = cjk.generation();
            if (generation == _cjkGeneration) {
                return;
            }
            _cjkGeneration = generation;
            if (cjk.languageIsCjk()) {
                cjk.requestLoad();
            }
            if (!cjk.ready()) {
                return;
            }

            _faces.resize(1);
            std::erase_if(_keys, [](const auto& entry) {
                return entry.second == PLACEHOLDER_KEY || isCjkFontKey(entry.second);
            });
            std::erase_if(_glyphs, [](const auto& entry) {
                return isCjkFontKey(entry.first);
            });
            std::erase_if(_queue, isCjkFontKey);
            ++_cjkOrder;

            for (const auto& file : cjk.fonts(false)) {
                Face face;
                if (!stbtt_InitFont(&face.info, file.bytes.data(), static_cast<int>(file.tables.faceOffset))) {
                    logger::warn("Text font: the CJK font '{}' failed to load; skipped", file.name);
                    continue;
                }
                // the same em as the main font's, so the ideographs are as large beside its letters as their designers meant
                face.heightsPerUnit = _emHeights / static_cast<float>(file.tables.unitsPerEm);
                face.texelsPerUnit = face.heightsPerUnit * CAP_HEIGHT_TEXELS;
                _faces.push_back(face);
            }
            _cjkFontsIn = true;
            g_fontVersion.fetch_add(1, std::memory_order_acq_rel);
        }

        /**
         * The worker: draws the distance field of each glyph asked for, outside the lock, and leaves it
         * for the render thread to pack.
         */
        void workerLoop()
        {
            std::unique_lock lock(_mutex);
            while (true) {
                _wake.wait(lock, [this] {
                    return !_queue.empty();
                });
                const std::uint32_t key = _queue.front();
                _queue.pop_front();
                _drawing = true;
                // a copy, as the CJK fonts may be reordered while it draws; the font's bytes live for the process
                const Face face = _faces[key >> 24];
                Raster raster{ .key = key, .cjkOrder = _cjkOrder };
                lock.unlock();

                unsigned char* texels = stbtt_GetGlyphSDF(&face.info,
                    face.texelsPerUnit,
                    static_cast<int>(key & 0xFFFFFF),
                    f4cf::render::internal::SDF_SPREAD_TEXELS,
                    static_cast<unsigned char>(f4cf::render::internal::SDF_ON_EDGE),
                    f4cf::render::internal::SDF_DISTANCE_SCALE,
                    &raster.width,
                    &raster.height,
                    &raster.offsetX,
                    &raster.offsetY);
                if (texels) {
                    raster.texels.assign(texels, texels + static_cast<std::size_t>(raster.width) * static_cast<std::size_t>(raster.height));
                    stbtt_FreeSDF(texels, nullptr);
                }

                lock.lock();
                _ready.push_back(std::move(raster));
                _drawing = false;
                if (_queue.empty()) {
                    _idle.notify_all();
                }
            }
        }

        /**
         * Pack one drawn glyph into the atlas, starting the atlas over when it is full. A glyph with no
         * distance field, or one larger than the atlas, is left without ink. A CJK font's glyph drawn before the
         * fonts were reordered is dropped, as its key now names another.
         */
        void place(Raster&& raster)
        {
            const auto found = _glyphs.find(raster.key);
            if (found == _glyphs.end() || (isCjkFontKey(raster.key) && raster.cjkOrder != _cjkOrder)) {
                return;
            }
            Glyph& glyph = found->second;
            if (raster.texels.empty()) {
                glyph.hasInk = false;
                return;
            }

            const auto width = static_cast<std::uint32_t>(raster.width);
            const auto height = static_cast<std::uint32_t>(raster.height);
            auto spot = _packer.place(width, height);
            if (!spot) {
                startOver();
                spot = _packer.place(width, height);
            }
            if (!spot) {
                glyph.hasInk = false;
                return;
            }

            const auto [atlasX, atlasY] = *spot;

            // the raster's offset is from the pen on the baseline, and the capitals' top is a whole
            // cap height above that
            constexpr auto atlasSize = static_cast<float>(ATLAS_SIZE);
            glyph.quad = GlyphQuad{
                .x0 = static_cast<float>(raster.offsetX) / CAP_HEIGHT_TEXELS,
                .y0 = (static_cast<float>(raster.offsetY) + CAP_HEIGHT_TEXELS) / CAP_HEIGHT_TEXELS,
                .x1 = static_cast<float>(raster.offsetX + raster.width) / CAP_HEIGHT_TEXELS,
                .y1 = (static_cast<float>(raster.offsetY + raster.height) + CAP_HEIGHT_TEXELS) / CAP_HEIGHT_TEXELS,
                .u0 = static_cast<float>(atlasX) / atlasSize,
                .v0 = static_cast<float>(atlasY) / atlasSize,
                .u1 = static_cast<float>(atlasX + width) / atlasSize,
                .v1 = static_cast<float>(atlasY + height) / atlasSize,
            };
            glyph.state = RasterState::Placed;
            _uploads.push_back(AtlasUpload{ .x = atlasX, .y = atlasY, .width = width, .height = height, .texels = std::move(raster.texels) });
        }

        /**
         * Empty the full atlas but for its solid block: the texture is cleared, and what was to be
         * uploaded is dropped. The glyphs it held are asked for again as text is next laid out; those
         * still being drawn keep their place in the queue.
         */
        void startOver()
        {
            logger::info("Text font: the atlas is full, starting it over");
            _uploads.clear();
            addSolidBlock();
            _packer.reset();
            for (Glyph& glyph : _glyphs | std::views::values) {
                if (glyph.state == RasterState::Placed) {
                    glyph.state = RasterState::Unrequested;
                }
            }
        }

        /**
         * Clear the texture, and put the solid block back in its corner after.
         */
        void addSolidBlock()
        {
            _clearPending = true;
            _uploads.push_back(AtlasUpload{ .x = 0,
                .y = 0,
                .width = SOLID_BLOCK_TEXELS,
                .height = SOLID_BLOCK_TEXELS,
                .texels = std::vector<std::uint8_t>(static_cast<std::size_t>(SOLID_BLOCK_TEXELS) * SOLID_BLOCK_TEXELS, std::uint8_t{ 255 }) });
        }

        // the main font, then the CJK fonts once they are in
        std::vector<Face> _faces;
        bool _loaded = false;
        float _descent = 0.0f;

        // the main font's em in capital heights, which the CJK fonts are scaled to and a blank is wide
        float _emHeights = 0.0f;

        // the CJK fonts' generation taken in, whether they are, and how many times they were (re)ordered
        std::optional<std::uint32_t> _cjkGeneration;
        bool _cjkFontsIn = false;
        std::uint32_t _cjkOrder = 0;

        // while DESCENT_RANGES is read, whose deepest descender is the font's descent
        bool _readingDescent = true;

        std::mutex _mutex;
        std::unordered_map<char32_t, std::uint32_t> _keys;
        std::unordered_map<std::uint32_t, Glyph> _glyphs;
        std::unordered_map<std::uint64_t, float> _kerning;

        // the worker's queue, what it drew, and whether it is drawing one now
        std::condition_variable _wake;
        std::condition_variable _idle;
        std::deque<std::uint32_t> _queue;
        std::vector<Raster> _ready;
        bool _drawing = false;

        // where the atlas's glyphs go, and what the render thread is to do to the texture next
        ShelfPacker _packer;
        bool _clearPending = false;
        std::vector<AtlasUpload> _uploads;
    };
}

namespace f4cf::render
{
    float measureText(const std::string_view text, const float textHeight)
    {
        std::optional<float> inkLeft;
        float inkRight = 0.0f;
        GlyphCache::get().walk(text, [&](const Glyph& glyph, const float pen, std::size_t) {
            if (glyph.hasInk) {
                if (!inkLeft) {
                    inkLeft = pen + glyph.inkLeft;
                }
                inkRight = pen + glyph.inkRight;
            }
            return true;
        });
        return inkLeft ? (inkRight - *inkLeft) * textHeight : 0.0f;
    }

    std::size_t fitText(const std::string_view text, const float textHeight, const float maxWidth)
    {
        if (textHeight <= 0.0f) {
            return 0;
        }

        const float limit = maxWidth / textHeight;
        std::optional<float> origin;
        std::size_t fits = 0;
        GlyphCache::get().walk(text, [&](const Glyph& glyph, const float pen, const std::size_t end) {
            if (glyph.hasInk) {
                if (!origin) {
                    origin = pen + glyph.inkLeft;
                }
                if (pen - *origin + glyph.inkRight > limit) {
                    return false;
                }
            }
            fits = end;
            return true;
        });
        return fits;
    }

    float textDescent(const float textHeight)
    {
        return GlyphCache::get().descent() * textHeight;
    }

    /**
     * Changes whenever the glyphs text measures with change under it: when the CJK fonts load, so a CJK character's
     * blank becomes its glyph, and when a new language reorders them. A layout kept across frames is redone on a change.
     */
    std::uint32_t textFontVersion()
    {
        return g_fontVersion.load(std::memory_order_acquire);
    }

    TextRunMetrics measureTextRun(const std::string_view text, const float textHeight)
    {
        TextRunMetrics metrics;
        GlyphCache::get().walk(text, [&](const Glyph& glyph, const float pen, std::size_t) {
            if (glyph.hasInk) {
                if (!metrics.hasInk) {
                    metrics.inkLeft = pen + glyph.inkLeft;
                    metrics.hasInk = true;
                }
                metrics.inkRight = pen + glyph.inkRight;
            }
            metrics.advance = pen + glyph.advance;
            return true;
        });
        metrics.advance *= textHeight;
        metrics.inkLeft *= textHeight;
        metrics.inkRight *= textHeight;
        return metrics;
    }
}

namespace f4cf::render::internal
{
    ShelfPacker::ShelfPacker(const std::uint32_t width, const std::uint32_t height, const std::uint32_t gap, const std::uint32_t reservedWidth, const std::uint32_t reservedHeight)
        : _width(width),
          _height(height),
          _gap(gap),
          _reservedWidth(reservedWidth),
          _reservedHeight(reservedHeight)
    {
        reset();
    }

    /**
     * Where a rectangle goes: after the last on the current shelf, or at the start of a new shelf
     * under it when the shelf has no room left. None when it runs past the bottom.
     */
    std::optional<std::pair<std::uint32_t, std::uint32_t>> ShelfPacker::place(const std::uint32_t width, const std::uint32_t height)
    {
        if (width > _width) {
            return std::nullopt;
        }
        if (_shelfX + width > _width) {
            _shelfX = 0;
            _shelfY += _shelfHeight + _gap;
            _shelfHeight = 0;
        }
        if (_shelfY + height > _height) {
            return std::nullopt;
        }
        const std::pair spot{ _shelfX, _shelfY };
        _shelfX += width + _gap;
        _shelfHeight = (std::max)(_shelfHeight, height);
        return spot;
    }

    /**
     * Empty: the first shelf starts after the reserved corner, as tall as it.
     */
    void ShelfPacker::reset()
    {
        _shelfX = _reservedWidth;
        _shelfY = 0;
        _shelfHeight = _reservedHeight;
    }

    /**
     * The mod's own font at pathFormat, with {0} the mod's name, when it ships a usable one there, and
     * the embedded font otherwise. The mod's file is mapped for the life of the process, not read, so a large
     * one costs only the pages its glyphs touch. A file that is there and not usable is logged.
     */
    FontFile resolveFontFile(const std::string_view pathFormat, const std::span<const std::uint8_t> embedded, const std::string_view embeddedName)
    {
        FontFile file{ .custom = {}, .embedded = embedded, .source = std::string(embeddedName) };
        if (!ModBase::tryGet()) {
            return file;
        }

        const std::string& modName = ModBase::get().getName();
        const std::string path = std::vformat(pathFormat, std::make_format_args(modName));
        std::error_code error;
        if (!std::filesystem::is_regular_file(path, error)) {
            return file;
        }

        const auto bytes = mapFileForProcess(path);
        if (!bytes || !isUsableFont(*bytes)) {
            logger::warn("Text font: '{}' is not a font the framework can use; using the {}", path, embeddedName);
            return file;
        }

        file.custom = *bytes;
        file.source = std::format("'{}'", path);
        return file;
    }

    /**
     * The text font's file: the mod's own at CUSTOM_TEXT_FONT_PATH, or the embedded Roboto Medium.
     * Resolved once and kept for the life of the process, so the ImGui atlas reads the same bytes.
     */
    const FontFile& textFontFile()
    {
        static const FontFile file = resolveFontFile(CUSTOM_TEXT_FONT_PATH, std::span(TEXT_FONT_TTF, TEXT_FONT_TTF_SIZE), "embedded Roboto Medium");
        return file;
    }

    /**
     * The atlas's fixed size and its solid block's spot, which never change. If the font cannot be
     * loaded the atlas holds only the solid block, so lines and fills still draw and text draws nothing.
     */
    const FontAtlas& fontAtlas()
    {
        static constexpr FontAtlas atlas{
            .width = ATLAS_SIZE,
            .height = ATLAS_SIZE,
            .solidU = static_cast<float>(SOLID_BLOCK_TEXELS) * 0.5f / static_cast<float>(ATLAS_SIZE),
            .solidV = static_cast<float>(SOLID_BLOCK_TEXELS) * 0.5f / static_cast<float>(ATLAS_SIZE),
        };
        return atlas;
    }

    /**
     * What changed in the atlas since the last call, for the render thread to apply to the texture
     * before it lays out a frame: it packs the glyphs the worker has drawn first, so text laid out after
     * it finds them.
     */
    bool takeAtlasChanges(AtlasChanges& out)
    {
        return GlyphCache::get().takeAtlasChanges(out);
    }

    /**
     * Block until every glyph asked for so far is drawn, for a test that lays out what it measured.
     */
    void waitForGlyphs()
    {
        GlyphCache::get().waitIdle();
    }

    /**
     * Append the quads for text to out, kerned, stopping before the first letter whose ink would
     * pass maxWidth (in text-height units). Characters without ink, like spaces, add no quad, and
     * neither does a glyph not in the atlas yet, which still takes its room.
     *
     * Returns the width of the ink it laid out, in text-height units - measureText's width for the
     * part that fit, so a caller can size something to the run as drawn rather than as written.
     */
    float layoutText(const std::string_view text, const float maxWidth, std::vector<GlyphQuad>& out)
    {
        std::optional<float> origin;
        float inkWidth = 0.0f;
        GlyphCache::get().walk(text, [&](const Glyph& glyph, const float pen, std::size_t) {
            if (!glyph.hasInk) {
                return true;
            }
            if (!origin) {
                origin = pen + glyph.inkLeft;
            }
            const float x = pen - *origin;
            if (x + glyph.inkRight > maxWidth) {
                return false;
            }
            if (glyph.state == RasterState::Placed) {
                GlyphQuad quad = glyph.quad;
                quad.x0 += x;
                quad.x1 += x;
                out.push_back(quad);
            }
            inkWidth = x + glyph.inkRight;
            return true;
        });
        return inkWidth;
    }
}
