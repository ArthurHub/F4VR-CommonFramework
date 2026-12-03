# `src/` — FO4 Common Framework source

The source of the **FO4 Common Framework**, a static library for F4SE plugins of
[Fallout 4 VR](https://store.steampowered.com/app/611660/) and flat Fallout 4 on
[CommonLibF4VR](https://github.com/ArthurHub/CommonLibF4VR). A new mod starts from
[`mod-template/`](../mod-template/) ([creating a new mod](../docs/creating-a-new-mod.md)); this page is
how its three core pieces fit, and a map of the subsystems, each with a README of its own.

[`PCH.h`](PCH.h) does `using namespace f4cf;`, so `ModBase`, `ConfigBase` and `logger::` resolve
unqualified.

## The config: derive from `ConfigBase`

```cpp
// Config.h
#include "core/config/ConfigBase.h"
#include "Resources.h" // IDR_CONFIG, the embedded default config

namespace my_mod
{
    class Config : public ConfigBase
    {
    public:
        Config()
            : ConfigBase(Version::PROJECT, IDR_CONFIG) // Mods_Config\MyMod\MyMod.toml
        {}

        float myValue = 1.0f;

    protected:
        void loadConfigInternal(const toml::table& config) override;
    };

    inline Config g_config;
}

// Config.cpp
void Config::loadConfigInternal(const toml::table& config)
{
    // the default for a key that is missing or of another type; an integer reads as a float
    myValue = config["MyMod"]["fMyValue"].value_or(1.0f);
}
```

- **The file:** `Documents\My Games\Fallout4VR\Mods_Config\<ModName>\<ModName>.toml` (`Fallout4` on flat), written
  from the embedded default on the first run. A broken file is logged with its line, and the values stay.
- **Hot reload:** `loadConfigInternal` runs again on each change of the file: on the game thread at the start of a
  frame when the mod has the frame hook (`setupMainGameLoop`), on the file watcher's thread without it, and on an
  override setter's thread for an override. It **only reads values**.
- **Engine work after a load** goes in a subscriber, which runs on the game thread before the next
  `onFrameUpdate()`. It can name keys, and is then called only when one of them changed:

```cpp
g_config.subscribeForConfigChangedEvent("MyMod", [](const std::string&) { /* apply */ });
g_config.subscribeForConfigChangedEvent("MyMod.hand", { { "Main", "fScale" }, { "Main", "hand" } },
    [](const std::vector<f4cf::config::ConfigKey>& changed) { /* rebuild what they make */ });
```

- **Saving** is `saveConfigValue(s)`, which keeps the file's comments and layout and isn't loaded back.
- **Session overrides** (`setConfigOverride`) replace a value until cleared, never written to the file:
  how devbench and Mods Config FO4 VR preview a setting. Each owner clears only its own.

All of it, with the value readers and migration: [`core/config/README.md`](core/config/README.md).

## The mod: derive from `ModBase`

```cpp
// MyMod.h
#include "Config.h"
#include "core/ModBase.h"

namespace my_mod
{
    class MyMod : public ModBase
    {
    public:
        MyMod()
            : ModBase(Version::PROJECT, Version::NAME, &g_config, { .trampolineAllocationSize = 64, .setupMainGameLoop = true })
        {}

    protected:
        void onModLoaded(const F4SE::LoadInterface* f4se) override; // F4SE load: Papyrus, hooks
        void onGameLoaded() override;                               // once, when the world is ready
        void onGameSessionLoaded() override;                        // each new game and save load
        void onGameSessionUnloading() override;                     // optional: before each, to drop the old world's pointers
        void onFrameUpdate() override;                              // every frame
    };

    inline MyMod g_myMod; // constructing it makes it ModBase::get()
}

// MyMod.cpp
F4CF_PLUGIN_EXPORTS() // F4SE's entry points: logging and config, then onModLoaded
```

`F4CF_PLUGIN_EXPORTS()` writes the DLL's three exports, each handing F4SE's call to `ModBase::get()`:
`F4SEPlugin_Query`, `F4SEPlugin_Load`, and `F4SEPlugin_Version`, the version data F4SE for 1.10.980 and later loads a
plugin by in place of the query, constant-initialized from the mod's `Version.h`, as F4SE reads it before any of the
DLL's code runs. `onF4SEPluginLoad` then sets up the logging that the query would have. A flat build runs on 1.10.163, 1.10.984 and 1.11.240, a
VR build on 1.2.72.

`onGameSessionUnloading` runs at F4SE's pre-load of a save and before a new game, while the old world, if any, is still
there: the place to drop pointers into it, as the engine can hand back the same addresses in the new session. The
controllers' input starts over then. F4SE reports nothing on quitting to the main menu.

F4SE gives a plugin one listener per sender, and `ModBase` holds it, so a mod that needs another F4SE message overrides
`onF4SEMessage(msg)`, called with every message after the lifecycle hooks have had theirs; the default does nothing.
A message's data is its own: `kPostSaveGame`'s is the save's name as given to the save, `dataLen` long and not
null-terminated (a console `save "<name>"`'s name, checked on VR), sent as the save call returns, while the `.fos`
file may still be finishing on disk (about 20 ms later on VR).

**An exception from the mod** in `onGameLoaded`, `onGameSessionUnloading`, `onGameSessionLoaded`, the co-save's hooks or
the frame is logged with its stack trace and stops the mod's frame, and the game runs on without it: after
`onGameLoaded`, for the rest of the game, which skips the session and co-save hooks too; after the others, until the next
save load or new game starts, which `onGameSessionUnloading` marks. The input it held
is reset, so a suppressed button reaches the game again, and devbench's `health` says why, in `frameStopped`. An access
violation is not an exception, and still crashes the game.

`ModBase` takes the mod's name, its version and its config, then its [`Settings`](core/ModBase.h), given with
designated initializers in the order of the fields:

| Field | Default | What it does |
|-------|---------|--------------|
| `f4seName`, `logFileName` | the mod's name (empty) | The name reported to F4SE, and the log file's. |
| `trampolineAllocationSize` | 256 | Bytes of trampoline for the mod's own hooks, 14 for each `write_call` or `write_branch`. The framework's hooks have theirs beside it. |
| `setupMainGameLoop` | `false` | Install the frame hook that runs `onFrameUpdate()`. |
| `setupMainGameLoopLate` | `false` | Install the frame hook at game loaded, so this mod's frame runs before every other's (FRIK, which updates the skeleton). |
| `preloadRendering` | `false` | VR: build the font (from plugin load, in the background) and the render pipeline (at game loaded) ahead, instead of stalling the first frame that draws (~0.1 s). On for a mod that draws panels, activation-sphere icons or overlays. Nothing on flat yet. |
| `devbenchTool` | `true` | Register the mod's [devbench tool](core/devbench/README.md) when devbench is installed. |
| `modsConfigClient`, `modsConfigMinVersion` | `true`, 1 | Connect to [Mods Config FO4 VR](core/modsconfig/README.md) at `kPostLoad`, when installed with at least that API version. |
| `coSaveId` | 0 | The mod's ID in F4SE's co-save, `game::coSaveTag("MYMD")`: its `onCoSaveWrite` and `onCoSaveRead` keep per-save data there ([co-save](core/game/README.md#co-save)). 0 keeps nothing. |

## Logging

Initialized in `onF4SEPluginLoad`. The log rotates at `Documents\My Games\Fallout4VR\F4SE\<logFileName>.log`
(`Fallout4` on flat), and its level and pattern are `[Debug]`'s `iLogLevel` and `sLogPattern`, live
([debug settings](../docs/debug-config.md)).

```cpp
logger::info("value = {}", x);        // trace, debug, info, warn, error, critical
logger::sampleInfo(1000, "spammy {}", x); // at most once per 1000 ms, keyed by the format's text, with how many were dropped
logger::sampleWarn("spammy {}", x);       // once a second; sampleTrace, sampleDebug, sampleInfo, sampleWarn, sampleError
logger::sampleWarn(SampleKey(client), "client '{}' refused", client); // each client's at its own rate
logger::infoRaw("a line with no timestamp or prefix");
if (logger::isDebugEnabled()) { /* skip expensive work otherwise */ }
```

## Layout

The source is split by the game it runs in: `core/` runs in both, `vr/` in Fallout 4 VR only and `flat/` in flat
Fallout 4 only, and a build leaves out the other game's folder. An area keeps its name in each: `vr/game/` holds the
VR-only files of the game utilities, beside `core/game/`. A header is included by its path from here
(`#include "core/imgui/ImGuiCanvas.h"`). Each area's README covers its files in every runtime folder.

| Folder / file | Namespace | What it is |
| ------------- | --------- | ---------- |
| [`ModBase`](core/ModBase.h) | `f4cf` | The base of every mod: the F4SE lifecycle, logging, the frame hook. |
| [`GameRuntime.h`](core/GameRuntime.h) | `f4cf` | What `ModBase` does differently in each game, one side per build: [`GameRuntimeVR.cpp`](vr/GameRuntimeVR.cpp) (the controllers, the VR UI, debug draw), [`GameRuntimeFlat.cpp`](flat/GameRuntimeFlat.cpp) (the frame tick's place, the game's input queue). |
| [`core/config/`](core/config/README.md) | `f4cf`, `f4cf::config` | `ConfigBase`: TOML with hot reload, layout-keeping saves, session overrides, migration. |
| [`Logger.h`](core/Logger.h) | `f4cf::logger` | spdlog, and the rate-limited `logger::sampleInfo` and the other levels' (`sampleWarn`, ...). |
| [`core/common/`](core/common/README.md) | `f4cf::common` | Math (quaternions, matrices, transforms) and utilities (strings, files, resources, time). |
| [`vr/input/`](vr/input/README.md) | `f4cf::input` | VR's controller input, taking input from the game, haptics; the bindings and haptic patterns as values in `core/input/`. |
| [`vr/vrui/`](vr/vrui/README.md) | `f4cf::vrui` | The in-world VR UI: panels, buttons, toggles, containers. |
| [`core/imgui/`](core/imgui/README.md) | `f4cf::imgui` | Dear ImGui canvases and the theme: on VR world-space quads, `UIImGuiPanel` for a vrui layout, the wand pointer and the VR keyboard; on flat rectangles of the screen with the game's cursor. |
| [`core/imgui/controls/`](core/imgui/controls/README.md) | `f4cf::imgui::controls` | A panel's controls in the theme's look, and their targets for devbench. |
| [`core/render/`](core/render/README.md) | `f4cf::render` | Overlay drawing: the text font and textures; on VR lines, fills and images over the view, the Submit hook, occlusion; on flat the game's UI pass. |
| [`vr/debug/`](vr/debug/README.md) | `f4cf::debug` | Immediate-mode in-world debug draw, labels, a watch table; the debug adjuster of `[Debug] sAdjustTarget`. |
| [`core/game/`](core/game/README.md) | `f4cf::game` | Game state: nodes, player nodes, menus, Scaleform, the console, Papyrus; VR's skeleton, wands and activation spheres; flat's game input and hidden menu. |
| [`core/devbench/`](core/devbench/README.md) | `f4cf::devbench` | The mod's devbench tool: actions an agent or script calls in the running game. |
| [`core/modsconfig/`](core/modsconfig/README.md) | `mods_config::api` | The mod's Mods Config FO4 VR client: functions, states, quick launch, live preview. |
| [`core/perf/`](core/perf/README.md) | `f4cf::perf` | Hot-path timing that nests into a tree, read on demand. |
| [`MainLoopHook.h`](core/MainLoopHook.h) | `f4cf` | The hook into the game's main loop that drives `onFrameUpdate`. |
| [`PCH.h`](PCH.h) | | The precompiled header. |

```
  Your mod (extends ModBase)
        │
        ├── ConfigBase ........ TOML load/save, hot reload, [Debug] keys
        ├── Logger ............ logger::info("...") etc.
        │
        └── onFrameUpdate()  ◄── MainLoopHook (game frame)
              ├── input::controllers() ........... read controller input
              ├── input::suppressor() ............ hide input from the game
              ├── input::haptics() ............... haptic patterns
              ├── vrui::uiManager() .............. the VR UI
              ├── imgui::UIImGuiPanel ........... Dear ImGui inside that UI
              ├── debug::dd() ................... debug draw
              └── game::* / common::* ........... game state and math
                          │
                          └── render::* ......... the one overlay path the panels, the canvases
                                                  and debug draw all draw through
```

## Conventions

- **Namespaces:** the root is `f4cf`, each subsystem nested in it.
- **One instance each,** by the rule in [CLAUDE.md](../CLAUDE.md#code-style): `ModBase::get()`, `input::controllers()`,
  `input::suppressor()`, `input::haptics()`, `vrui::uiManager()`, `debug::dd()`.
- **Style:** clang-format (180 columns, 4-space indent, CRLF), applied by
  `pre-commit run --files <changed files>`.
- **Addresses:** the framework has none of its own. A game function, global or hook site it needs goes
  in CommonLibF4VR ([reverse engineering](../CLAUDE.md#reverse-engineering)).
