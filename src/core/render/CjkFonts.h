#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "CjkFontChain.h"
#include "FontTables.h"

namespace f4cf::render::internal
{
    /**
     * A CJK font of Windows, mapped: its bytes, which live for the process, and the tables read from them.
     */
    struct CjkFontFile
    {
        CjkFont font = CjkFont::SimplifiedChinese;
        std::span<const std::uint8_t> bytes;
        FontTables tables;

        // its file name, for logs
        std::string name;
    };

    /**
     * The CJK fonts both text renderers fall back to for what the main font lacks, which exist once in the process:
     * Windows' own Yu Gothic, Microsoft YaHei, Microsoft JhengHei and Malgun Gothic, each with its bold, ordered by the
     * language of the mod's texts so the language's own Han shapes win.
     *
     * Nothing is loaded until a renderer asks: requestLoad maps the files on Windows' thread pool, once, and a renderer
     * shows a blank for a CJK character until ready() is true. generation() changes when the fonts land and when a new
     * language reorders them, either of which a renderer rebuilds its fonts for. The language is set on the game thread;
     * the rest is read from any thread.
     */
    class CjkFonts
    {
    public:
        static CjkFonts& get();

        CjkFonts(const CjkFonts&) = delete;
        CjkFonts& operator=(const CjkFonts&) = delete;

        void requestLoad();

        [[nodiscard]] bool ready() const
        {
            return _ready.load(std::memory_order_acquire);
        }

        [[nodiscard]] std::uint32_t generation() const
        {
            return _generation.load(std::memory_order_acquire);
        }

        [[nodiscard]] bool languageIsCjk() const;
        [[nodiscard]] std::vector<CjkFontFile> fonts(bool bold) const;

        // Internal: common::Texts calls it as it loads a language.
        void setLanguage(std::string_view language);

    private:
        friend struct CjkFontsLoadJob;

        CjkFonts() = default;

        void load();

        // the language and its chain, which the game thread sets and any thread reads
        mutable std::mutex _mutex;
        std::string _language = "en";
        CjkFontChain _chain = cjkFontChain("en");

        // the fonts by CjkFont, written once by the load job before _ready is set and only read after
        std::array<std::optional<CjkFontFile>, 4> _regular;
        std::array<std::optional<CjkFontFile>, 4> _bold;

        std::atomic_bool _requested = false;
        std::atomic_bool _ready = false;
        std::atomic<std::uint32_t> _generation = 0;
    };
}
