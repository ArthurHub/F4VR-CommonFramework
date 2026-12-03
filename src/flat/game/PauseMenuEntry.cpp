#include "PauseMenuEntry.h"

#include "core/ModBase.h"
#include "core/common/CommonUtils.h"
#include "core/game/GameThread.h"
#include "core/game/ScaleformUtils.h"

using namespace RE::Scaleform;

namespace
{
    constexpr auto PAUSE_MENU = "PauseMenu";

    // the Settings panel's list of categories, a BSScrollingList, and the clip its presses bubble to
    constexpr auto SETTINGS_LIST_PATH = "root.Menu_mc.SettingsPanel_mc.SettingsList_mc";
    constexpr auto MENU_PATH = "root.Menu_mc";

    // An entry's action follows its `index`. The game's are 0 to 14, MCM's 100 and DearModdingUI's 0x444D (17485), so a
    // mod's is from its name within a range clear of them, which a float holds exactly
    constexpr std::uint32_t INDEX_BASE = 0x6000;
    constexpr std::uint32_t INDEX_RANGE = 0x2000;

    /**
     * The entry's index from the mod's name: FNV-1a, folded into the range, so two framework mods have different entries
     * with nothing to choose.
     */
    std::int32_t indexOfName(const std::string_view name)
    {
        std::uint32_t hash = 2166136261u;
        for (const char c : name) {
            hash = (hash ^ static_cast<std::uint8_t>(c)) * 16777619u;
        }
        return static_cast<std::int32_t>(INDEX_BASE + hash % INDEX_RANGE);
    }

    /**
     * Whether a list entry's `index` is the given one.
     */
    bool hasIndex(const GFx::Value& entry, const std::int32_t index)
    {
        GFx::Value value;
        if (!entry.IsObject() || !entry.GetMember("index", &value)) {
            return false;
        }
        const auto number = f4cf::game::getScaleformNumber(value);
        return number && f4cf::common::fEqual(static_cast<float>(*number), static_cast<float>(index));
    }
}

namespace f4cf::game
{
    /**
     * Gives the mod its entry, with the text it shows and what a press does, and starts adding it to the pause menu as it
     * opens. Call it once the game's UI is there (onGameLoaded); a mod has one entry, so a second call is refused.
     */
    bool PauseMenuEntry::add(std::string text, std::function<void()> onPress)
    {
        if (_onPress) {
            logger::warn("The pause menu entry '{}' is there already: '{}' is not added", _text, text);
            return false;
        }
        const auto ui = RE::UI::GetSingleton();
        if (!ui) {
            logger::error("The pause menu entry '{}' is not added: the game's UI is not there yet", text);
            return false;
        }
        _text = std::move(text);
        _onPress = std::move(onPress);
        _index = indexOfName(ModBase::get().getName());
        ui->RegisterSink(&_openSink);
        logger::info("The pause menu entry '{}' (index {}) is added to the pause menu's Settings", _text, _index);
        return true;
    }

    /**
     * Adds the entry's listeners to the pause menu's movie as it opens. A mod's own pause menu opening (MCM's, a config
     * save's) can come while the pause menu is open, or with none: attach() passes both by.
     */
    RE::BSEventNotifyControl PauseMenuEntry::OpenSink::ProcessEvent(const RE::MenuOpenCloseEvent& event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*)
    {
        if (event.opening && event.menuName == PAUSE_MENU) {
            PauseMenuEntry::get().attach();
        }
        return RE::BSEventNotifyControl::kContinue;
    }

    /**
     * Adds the listeners to the open pause menu's movie once: on each frame of its root, and on a press of a row of its
     * lists, which bubbles to its menu clip. A member on the root named from the entry's index marks the movie as taken,
     * so a second opening event for the same movie adds no second pair, which would call the mod twice for one press.
     */
    void PauseMenuEntry::attach()
    {
        const auto ui = RE::UI::GetSingleton();
        const auto menu = ui ? ui->GetMenu(PAUSE_MENU) : nullptr;
        if (!menu || !menu->uiMovie) {
            return;
        }
        auto* movie = menu->uiMovie.get();
        GFx::Value root;
        GFx::Value menuClip;
        if (!movie->GetVariable(&root, "root") || !root.IsObject() || !movie->GetVariable(&menuClip, MENU_PATH) || !menuClip.IsObject()) {
            logger::warn("The pause menu has no {}: no entry '{}'", MENU_PATH, _text);
            return;
        }
        const auto mark = std::format("f4cfPauseEntry_{}", _index);
        if (root.HasMember(mark)) {
            return;
        }
        if (!addScaleformEventListener(movie, root, "enterFrame", &_frameHandler) || !addScaleformEventListener(movie, menuClip, "BSScrollingList::itemPress", &_pressHandler)) {
            logger::warn("The pause menu took no listener: no entry '{}'", _text);
            return;
        }
        root.SetMember(mark, GFx::Value(true));
    }

    /**
     * Puts the entry last in the Settings panel's list of categories while it is missing: the categories open by their
     * position, so an entry can only follow them, and the list is filled as its panel is first shown. An entry that is
     * there is left where it is.
     */
    void PauseMenuEntry::FrameHandler::Call(const Params& params)
    {
        const auto& self = PauseMenuEntry::get();
        GFx::Value list;
        GFx::Value entries;
        if (!params.movie || !params.movie->GetVariable(&list, SETTINGS_LIST_PATH) || !list.IsObject() || !list.GetMember("entryList", &entries) || !entries.IsArray()) {
            return;
        }
        if (entries.GetArraySize() == 0 || findScaleformListEntry(entries, self._index)) {
            return;
        }
        const auto slot = entries.GetArraySize();

        GFx::Value entry;
        params.movie->CreateObject(&entry);
        entry.SetMember("text", GFx::Value(self._text.c_str()));
        entry.SetMember("index", GFx::Value(self._index));
        if (spliceScaleformListEntry(entries, slot, entry)) {
            growToFit(*params.movie, list, entries.GetArraySize());
            list.Invoke("InvalidateData");
            logger::info("The entry '{}' is put in the pause menu's Settings at {}", self._text, slot);
        }
    }

    /**
     * Gives the Settings list a clip for each of its rows: it builds clips and its border's height for the game's rows
     * only. A clip is a SettingsCategoryListEntry, wired to the list's own rollover and press as the list wires its clips,
     * added beside its first clip, as the clips' holder is protected, and the border grows by a row for each.
     */
    void PauseMenuEntry::growToFit(GFx::Movie& movie, GFx::Value& list, const std::uint32_t rows)
    {
        GFx::Value count;
        GFx::Value border;
        GFx::Value spacing;
        GFx::Value rollover;
        GFx::Value press;
        GFx::Value first;
        GFx::Value holder;
        const GFx::Value firstArgs[]{ GFx::Value(0.0) };
        if (!list.GetMember("numListItems", &count) || !list.GetMember("border", &border) || !list.GetMember("verticalSpacing", &spacing) ||
            !list.GetMember("onEntryRollover", &rollover) || !list.GetMember("onEntryPress", &press) || !list.Invoke("GetClipByIndex", &first, firstArgs, 1) ||
            !first.IsDisplayObject() || !first.GetMember("parent", &holder)) {
            logger::warn("The pause menu's Settings list could not grow for the entry '{}'", PauseMenuEntry::get()._text);
            return;
        }
        auto clips = static_cast<std::uint32_t>(getScaleformNumber(count).value_or(0.0));
        if (clips == 0 || clips >= rows) {
            return;
        }
        GFx::Value height;
        GFx::Value borderHeight;
        if (!first.GetMember("height", &height) || !border.GetMember("height", &borderHeight)) {
            return;
        }
        const double rowHeight = getScaleformNumber(height).value_or(0.0) + getScaleformNumber(spacing).value_or(0.0);
        double total = getScaleformNumber(borderHeight).value_or(0.0);
        for (; clips < rows; ++clips) {
            GFx::Value clip;
            movie.CreateObject(&clip, "SettingsCategoryListEntry");
            const GFx::Value overArgs[]{ GFx::Value("mouseOver"), rollover };
            const GFx::Value clickArgs[]{ GFx::Value("click"), press };
            const GFx::Value childArgs[]{ clip };
            if (!clip.IsDisplayObject() || !clip.SetMember("clipIndex", GFx::Value(static_cast<double>(clips))) || !clip.Invoke("addEventListener", nullptr, overArgs, 2) ||
                !clip.Invoke("addEventListener", nullptr, clickArgs, 2) || !holder.Invoke("addChild", nullptr, childArgs, 1)) {
                logger::warn("The pause menu's Settings list took no clip for the entry '{}'", PauseMenuEntry::get()._text);
                break;
            }
            total += rowHeight;
        }
        list.SetMember("numListItems", GFx::Value(static_cast<double>(clips)));
        border.SetMember("height", GFx::Value(total));
    }

    /**
     * A press of a row of the pause menu's lists: the entry's when the pressed list's selected entry has its index. The
     * mod is called on the game thread at the start of the next frame, outside of the movie's event.
     */
    void PauseMenuEntry::PressHandler::Call(const Params& params)
    {
        const auto& self = PauseMenuEntry::get();
        GFx::Value list;
        GFx::Value entry;
        if (params.argCount > 0 && params.args[0].GetMember("target", &list) && list.IsObject() && list.GetMember("selectedEntry", &entry) && hasIndex(entry, self._index)) {
            logger::info("The pause menu entry '{}' is pressed", self._text);
            runOnGameThread([] {
                PauseMenuEntry::get()._onPress();
            });
        }
    }
}
