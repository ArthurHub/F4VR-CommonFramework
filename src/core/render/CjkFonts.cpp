#include "CjkFonts.h"

#include <chrono>
#include <filesystem>
#include <map>
#include <utility>

#include <windows.h>

#include <ShlObj.h>

#include "MappedFile.h"

namespace
{
    using f4cf::render::internal::CjkFont;

    /**
     * The files of a CJK font in Windows' Fonts folder, regular and bold. JhengHei's regular is its bold, as its
     * Regular is too light beside Roboto Medium, so its bold has nothing heavier.
     */
    struct FontFiles
    {
        const wchar_t* regular;
        const wchar_t* bold;
    };

    constexpr FontFiles filesOf(const CjkFont font)
    {
        switch (font) {
        case CjkFont::Japanese:
            return { L"YuGothM.ttc", L"YuGothB.ttc" };
        case CjkFont::SimplifiedChinese:
            return { L"msyh.ttc", L"msyhbd.ttc" };
        case CjkFont::TraditionalChinese:
            return { L"msjhbd.ttc", L"msjhbd.ttc" };
        case CjkFont::Korean:
            return { L"malgun.ttf", L"malgunbd.ttf" };
        }
        return { L"", L"" };
    }

    /**
     * Windows' Fonts folder, or none when Windows won't say.
     */
    std::optional<std::filesystem::path> fontsFolder()
    {
        PWSTR path = nullptr;
        std::optional<std::filesystem::path> folder;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Fonts, 0, nullptr, &path))) {
            folder = std::filesystem::path(path);
        }
        CoTaskMemFree(path);
        return folder;
    }

    /**
     * A font file of the folder mapped, with its tables, or none, logged, when it is missing or not a TrueType font.
     */
    std::optional<f4cf::render::internal::CjkFontFile> mapFont(const std::filesystem::path& folder, const CjkFont font, const wchar_t* fileName)
    {
        using namespace f4cf::render::internal;
        const auto path = folder / fileName;
        const auto name = path.filename().string();
        const auto bytes = mapFileForProcess(path);
        if (!bytes) {
            logger::info("CJK fonts: '{}' not found, skipped", name);
            return std::nullopt;
        }
        const auto tables = readFontTables(*bytes);
        if (!tables || !tables->trueTypeOutlines) {
            logger::warn("CJK fonts: '{}' is not a TrueType font, skipped", name);
            return std::nullopt;
        }
        return CjkFontFile{ .font = font, .bytes = *bytes, .tables = *tables, .name = name };
    }
}

namespace f4cf::render::internal
{
    /**
     * The load as a job of Windows' thread pool, which owns no thread of its own.
     */
    struct CjkFontsLoadJob
    {
        static void CALLBACK run(PTP_CALLBACK_INSTANCE, PVOID)
        {
            CjkFonts::get().load();
        }
    };

    CjkFonts& CjkFonts::get()
    {
        static CjkFonts instance;
        return instance;
    }

    /**
     * Starts loading the fonts, once, from any thread: as a job of Windows' thread pool, or here where the pool won't
     * take it.
     */
    void CjkFonts::requestLoad()
    {
        if (_requested.exchange(true)) {
            return;
        }
        if (!TrySubmitThreadpoolCallback(&CjkFontsLoadJob::run, nullptr, nullptr)) {
            logger::warn("CJK fonts: the thread pool won't take the load, loading here");
            load();
        }
    }

    /**
     * Whether the language of the mod's texts is Chinese, Japanese or Korean, for which a renderer takes the fonts as
     * it is made rather than when a character first needs them.
     */
    bool CjkFonts::languageIsCjk() const
    {
        std::scoped_lock lock(_mutex);
        return isCjkLanguage(_language);
    }

    /**
     * The fonts that loaded, in the order a character is looked up in them: none until ready. A font whose bold file
     * is missing gives its regular for bold.
     */
    std::vector<CjkFontFile> CjkFonts::fonts(const bool bold) const
    {
        std::vector<CjkFontFile> files;
        if (!ready()) {
            return files;
        }
        CjkFontChain chain;
        {
            std::scoped_lock lock(_mutex);
            chain = _chain;
        }
        for (const CjkFont font : chain) {
            const auto index = static_cast<std::size_t>(font);
            const auto& file = bold && _bold[index] ? _bold[index] : _regular[index];
            if (file) {
                files.push_back(*file);
            }
        }
        return files;
    }

    /**
     * Orders the fonts for the language the mod's texts loaded in. A new order changes generation(), so the renderers
     * rebuild their fonts in it; a language with the same order, as English after German, changes nothing.
     */
    void CjkFonts::setLanguage(const std::string_view language)
    {
        std::scoped_lock lock(_mutex);
        _language = language;
        if (const auto chain = cjkFontChain(language); chain != _chain) {
            _chain = chain;
            _generation.fetch_add(1, std::memory_order_acq_rel);
        }
    }

    /**
     * Maps every font file, regular and bold, then marks the fonts ready. A file both kinds name is mapped once.
     */
    void CjkFonts::load()
    {
        const auto start = std::chrono::steady_clock::now();
        const auto folder = fontsFolder();
        if (!folder) {
            logger::warn("CJK fonts: Windows gave no Fonts folder; CJK text will not draw");
        }

        int loaded = 0;
        if (folder) {
            std::map<std::wstring, std::optional<CjkFontFile>> mapped;
            const auto fileOf = [&](const CjkFont font, const wchar_t* fileName) {
                auto [it, added] = mapped.try_emplace(fileName);
                if (added) {
                    it->second = mapFont(*folder, font, fileName);
                }
                return it->second;
            };
            for (std::size_t i = 0; i < _regular.size(); ++i) {
                const auto font = static_cast<CjkFont>(i);
                _regular[i] = fileOf(font, filesOf(font).regular);
                _bold[i] = fileOf(font, filesOf(font).bold);
                loaded += _regular[i] ? 1 : 0;
            }
        }

        const auto elapsed = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        logger::info("CJK fonts: {} of 4 loaded in {:.1f} ms", loaded, elapsed);
        _ready.store(true, std::memory_order_release);
        _generation.fetch_add(1, std::memory_order_acq_rel);
    }
}
