#include "ImGuiFonts.h"

#include <algorithm>
#include <optional>

#include <imgui.h>
#include <imgui_internal.h>

#include "ImGuiSettings.h"
#include "core/common/LineBreaks.h"
#include "core/render/CjkFonts.h"
#include "core/render/FontTables.h"
#include "core/render/TextFont.h"

namespace f4cf::imgui::internal
{
    // Roboto-Black.ttf and Roboto-MediumItalic.ttf, compiled in by cmake/embed-binary.cmake (see CMakeLists.txt)
    extern const std::uint8_t BOLD_FONT_TTF[];
    extern const std::size_t BOLD_FONT_TTF_SIZE;
    extern const std::uint8_t ITALIC_FONT_TTF[];
    extern const std::size_t ITALIC_FONT_TTF_SIZE;
}

namespace
{
    using f4cf::imgui::FontStyle;
    using f4cf::render::internal::CjkFonts;
    using f4cf::render::internal::FontFile;
    using f4cf::render::internal::FontTables;

    // the faces of the canvas font, in the order of FontStyle
    constexpr FontStyle FACES[] = { FontStyle::Regular, FontStyle::Bold, FontStyle::Italic };

    // the sources of a face before its CJK fonts: its own font, then the CJK trigger
    constexpr int CJK_SOURCES_START = 2;

    /**
     * The file of a face of the canvas font. Each is resolved once and kept for the life of the process,
     * as the atlas reads its bytes in place.
     */
    const FontFile& faceFile(const FontStyle style)
    {
        using namespace f4cf::imgui::internal;
        using f4cf::render::internal::resolveFontFile;
        static const FontFile bold = resolveFontFile(f4cf::render::CUSTOM_BOLD_FONT_PATH, std::span(BOLD_FONT_TTF, BOLD_FONT_TTF_SIZE), "embedded Roboto Black");
        static const FontFile italic = resolveFontFile(f4cf::render::CUSTOM_ITALIC_FONT_PATH, std::span(ITALIC_FONT_TTF, ITALIC_FONT_TTF_SIZE), "embedded Roboto Medium Italic");
        if (style == FontStyle::Bold) {
            return bold;
        }
        return style == FontStyle::Italic ? italic : f4cf::render::internal::textFontFile();
    }

    /**
     * A font's em as a share of the size ImGui sizes it by, the height from its ascent to its descent: what scales
     * one font to another's em. Roboto's, where the tables can't be read.
     */
    float emShare(const std::optional<FontTables>& tables)
    {
        if (!tables) {
            return 2048.0f / 2400.0f;
        }
        return static_cast<float>(tables->unitsPerEm) / static_cast<float>(tables->ascent - tables->descent);
    }

    /**
     * What the CJK trigger of a face keeps, in its source's FontLoaderData, so it lives and dies with the atlas.
     */
    struct CjkTrigger
    {
        // the face's em as a share of its size, which a blank is wide and the CJK fonts are scaled to
        float emShare = 0.0f;

        // the size the face was added at, which the CJK fonts' sizes are relative to
        float referenceSize = 0.0f;

        bool bold = false;

        // the CJK fonts' generation the face took in, and how many of them it holds
        std::optional<std::uint32_t> generation;
        int cjkSources = 0;
    };

    bool wantsCjkFont(const ImWchar c)
    {
        return f4cf::common::isCjk(c) || f4cf::common::breaksBetweenCharacters(c);
    }

    /**
     * The trigger's source starts with its face's em and the size it was added at. Its face is the font it is merged
     * into, by its place in the atlas.
     */
    bool triggerSourceInit(ImFontAtlas* atlas, ImFontConfig* src)
    {
        auto style = FontStyle::Regular;
        for (int face = 0; face < atlas->Fonts.Size && face < static_cast<int>(std::size(FACES)); ++face) {
            if (atlas->Fonts[face] == src->DstFont) {
                style = FACES[face];
            }
        }
        src->FontLoaderData = IM_NEW(
            CjkTrigger){ .emShare = emShare(f4cf::render::internal::readFontTables(faceFile(style).bytes())), .referenceSize = src->SizePixels, .bold = style == FontStyle::Bold };
        return true;
    }

    void triggerSourceDestroy(ImFontAtlas*, ImFontConfig* src)
    {
        IM_DELETE(static_cast<CjkTrigger*>(src->FontLoaderData));
        src->FontLoaderData = nullptr;
    }

    /**
     * Asked for every character the face's own font lacks, before the CJK fonts: one of CJK while they aren't in
     * starts their load and is a blank one em wide, never ImGui's '?'. The blank is kept in the size it was asked in
     * until the CJK fonts are merged, which drops the face's sizes.
     */
    bool triggerLoadGlyph(ImFontAtlas*, ImFontConfig* src, ImFontBaked* baked, void*, const ImWchar codepoint, ImFontGlyph* outGlyph, float* outAdvance)
    {
        const auto* trigger = static_cast<const CjkTrigger*>(src->FontLoaderData);
        if (trigger->cjkSources > 0 || !wantsCjkFont(codepoint)) {
            return false;
        }
        CjkFonts::get().requestLoad();
        const float advance = baked->Size * trigger->emShare;
        if (outGlyph) {
            outGlyph->Codepoint = codepoint;
            outGlyph->AdvanceX = advance;
            outGlyph->Visible = false;
        }
        if (outAdvance) {
            *outAdvance = advance;
        }
        return true;
    }

    const ImFontLoader& triggerLoader()
    {
        static const ImFontLoader loader = [] {
            ImFontLoader made;
            made.Name = "f4cf CJK trigger";
            made.FontSrcInit = triggerSourceInit;
            made.FontSrcDestroy = triggerSourceDestroy;
            made.FontBakedLoadGlyph = triggerLoadGlyph;
            return made;
        }();
        return loader;
    }

    CjkTrigger* triggerOf(ImFont* font)
    {
        if (font->Sources.Size < CJK_SOURCES_START || font->Sources[CJK_SOURCES_START - 1]->FontLoader != &triggerLoader()) {
            return nullptr;
        }
        return static_cast<CjkTrigger*>(font->Sources[CJK_SOURCES_START - 1]->FontLoaderData);
    }

    /**
     * A CJK font's source of a face: its bytes in place, and a size that gives it the face's em.
     */
    void setCjkSource(ImFontConfig& src, const f4cf::render::internal::CjkFontFile& file, const CjkTrigger& trigger)
    {
        src.FontData = const_cast<std::uint8_t*>(file.bytes.data());
        src.FontDataSize = static_cast<int>(file.bytes.size());
        src.FontDataOwnedByAtlas = false;
        src.FontNo = 0;
        src.SizePixels = trigger.referenceSize * trigger.emShare / emShare(file.tables);
        ImStrncpy(src.Name, file.name.c_str(), IM_COUNTOF(src.Name));
    }

    /**
     * Takes the CJK fonts into a face once they are loaded, after its trigger, or puts them in a new order in the
     * sources they hold: either drops the face's sizes, so its glyphs are drawn again as they are next needed.
     */
    void syncCjkFonts(ImFontAtlas* atlas, ImFont* font, CjkTrigger& trigger, const std::vector<f4cf::render::internal::CjkFontFile>& files)
    {
        if (trigger.cjkSources == 0) {
            for (const auto& file : files) {
                ImFontConfig config;
                setCjkSource(config, file, trigger);
                config.MergeMode = true;
                config.DstFont = font;
                if (atlas->AddFont(&config)) {
                    ++trigger.cjkSources;
                }
            }
            return;
        }

        const ImFontLoader* loader = atlas->FontLoader;
        for (int i = 0; i < trigger.cjkSources && i < static_cast<int>(files.size()); ++i) {
            ImFontConfig* src = font->Sources[CJK_SOURCES_START + i];
            if (loader->FontSrcDestroy) {
                loader->FontSrcDestroy(atlas, src);
            }
            setCjkSource(*src, files[i], trigger);
            ImFontAtlasFontSourceInit(atlas, src);
        }
        ImFontAtlasFontDiscardBakes(atlas, font, 0);
    }
}

namespace f4cf::imgui
{
    /**
     * A face of the canvas font in the current ImGui context, for a run of text in it: ImGui::PushFont,
     * or ImDrawList::AddText with the font. Null before the canvas font is loaded.
     */
    ImFont* canvasFont(const FontStyle style)
    {
        const auto& fonts = ImGui::GetIO().Fonts->Fonts;
        const int index = static_cast<int>(style);
        return index < fonts.Size ? fonts[index] : nullptr;
    }
}

namespace
{
    /**
     * Adds a face to the current ImGui context's atlas, at its default size. ImGui's embedded font stands
     * in for one ImGui will not take, so every face keeps its place in the atlas.
     */
    ImFont* addFace(const FontStyle style, const float sizePixels)
    {
        auto& io = ImGui::GetIO();
        const auto& file = faceFile(style);
        const auto bytes = file.bytes();
        ImFontConfig config;
        // the bytes live for the whole process, so the atlas must not free them - and with ownership
        // off, ImGui only reads through the mutable pointer it asks for
        config.FontDataOwnedByAtlas = false;
        if (ImFont* font = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(bytes.data()), static_cast<int>(bytes.size()), sizePixels, &config)) {
            return font;
        }

        logger::warn("Canvas font: ImGui would not take {}; falling back to its embedded font", file.source);
        ImFontConfig fallback;
        fallback.SizePixels = sizePixels;
        return io.Fonts->AddFontDefaultVector(&fallback);
    }
}

namespace f4cf::imgui::internal
{
    /**
     * Loads the canvas font into the current ImGui context's atlas: its regular face from the bytes the
     * primitive renderer draws with, so a UIImGuiPanel and a UITextPanel share a typeface, then its bold
     * and italic, in the order of FontStyle. sizePixels, clamped to MIN_FONT_SIZE_PIXELS..MAX_FONT_SIZE_PIXELS,
     * is the size text is drawn at until a style's FontSizeBase sets it, as the theme's does; ImGui rasterizes each
     * size it draws as it is first drawn.
     *
     * Each face then takes the CJK fonts for the characters its own font lacks: a trigger source that starts their
     * load at the first such character and draws it as a blank meanwhile, and the fonts merged after it once loaded
     * (updateCanvasCjkFonts). Where the text's language is CJK they load now, and are merged at once if they're in.
     * Returns the regular face, which is ImGui's default font.
     */
    ImFont* loadCanvasFont(const float sizePixels)
    {
        const float size = std::clamp(sizePixels, MIN_FONT_SIZE_PIXELS, MAX_FONT_SIZE_PIXELS);
        ImFont* regular = addFace(FontStyle::Regular, size);
        addFace(FontStyle::Bold, size);
        addFace(FontStyle::Italic, size);

        auto* atlas = ImGui::GetIO().Fonts;
        for (int face = 0; face < static_cast<int>(std::size(FACES)); ++face) {
            ImFontConfig trigger;
            trigger.MergeMode = true;
            trigger.DstFont = atlas->Fonts[face];
            trigger.SizePixels = size;
            trigger.FontLoader = &triggerLoader();
            ImStrncpy(trigger.Name, "CJK trigger", IM_COUNTOF(trigger.Name));
            atlas->AddFont(&trigger);
        }
        if (CjkFonts::get().languageIsCjk()) {
            CjkFonts::get().requestLoad();
        }
        updateCanvasCjkFonts();

        logger::info("Canvas font: {}, {} and {} at {:.0f}px", faceFile(FontStyle::Regular).source, faceFile(FontStyle::Bold).source, faceFile(FontStyle::Italic).source, size);
        return regular;
    }

    /**
     * Brings the canvas font's CJK fonts up to CjkFonts in the current context's atlas: merges them into each face once
     * they are loaded, the bold face taking the bold files, and reorders them for a new language. Where the new
     * language is CJK, starts their load. On the game thread, between frames, as it changes the atlas's fonts: before
     * the main context's frame begins, which also shares them with the own context.
     */
    void updateCanvasCjkFonts()
    {
        auto& cjk = CjkFonts::get();
        const auto generation = cjk.generation();
        auto* atlas = ImGui::GetIO().Fonts;
        std::optional<std::vector<render::internal::CjkFontFile>> regular;
        std::optional<std::vector<render::internal::CjkFontFile>> bold;
        for (int face = 0; face < atlas->Fonts.Size && face < static_cast<int>(std::size(FACES)); ++face) {
            ImFont* font = atlas->Fonts[face];
            CjkTrigger* trigger = triggerOf(font);
            if (!trigger || trigger->generation == generation) {
                continue;
            }
            trigger->generation = generation;
            if (cjk.languageIsCjk()) {
                cjk.requestLoad();
            }
            if (!cjk.ready()) {
                continue;
            }
            auto& files = trigger->bold ? bold : regular;
            if (!files) {
                files = cjk.fonts(trigger->bold);
            }
            syncCjkFonts(atlas, font, *trigger, *files);
        }
    }
}
