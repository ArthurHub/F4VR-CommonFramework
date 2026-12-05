# `core/modsconfig/` — Mods Config FO4 VR client

[Mods Config FO4 VR](https://github.com/ArthurHub/F4VR-Mods-Config) is an in-game settings menu for
Fallout 4 VR mods. A mod ships a config spec (`spec.json`) describing its settings, and its DLL can be a
native client of the menu, adding what only its code knows. This folder is the framework's side of that
API.

> Part of the [FO4 Common Framework](../../README.md) source tree.

## One client per mod

`ModBase` connects the client at F4SE's `kPostLoad`, under `Settings::name`, when Mods Config FO4 VR is
installed; the menu matches it to the config spec whose `modName` is that name, in any case. The mod does
nothing for it (`Settings::modsConfigClient = false` opts out). Without the menu, the mod logs one line.
`mod-template/` ships a config spec to start from, `data/mod/ModsConfigFO4/Config/MyMod/spec.json`.

- **`modVersion`,** a client state from `Settings::version`: a config spec shows it with
  `{clientState:modVersion}`, or tests it in a `clientState` condition.
- **`configFile`,** a client state with the absolute path of the config file the mod loaded
  (`ConfigBase::getConfigFilePath()`). A mod that switches files at runtime, as FRIK loads
  `FRIK_FOLVR.toml` with Fallout London VR, has its spec's file take its path from it, so the menu edits
  the file the mod loaded:

  ```json
  "main": { "format": "toml", "root": "myGames", "path": "Mods_Config/FRIK/FRIK.toml", "pathFromClientState": "configFile" }
  ```

- **`openDevLayoutFile`,** a client function that opens the [VR UI dev layout](../../vr/vrui/README.md#dev-layout)'s
  file on the desktop, in Windows' default editor for `.ini` files. A press before the file exists (the
  dev layout saved on, and a VR UI shown since) answers why. A spec's button enables it with the toggle:

  ```json
  {
    "type": "button",
    "text": "Dev layout file",
    "buttonText": "Open",
    "icon": "window",
    "action": { "type": "CallNativeFunction", "function": "openDevLayoutFile" },
    "enabledWhen": { "setting": "bVRUIDevLayout:Debug", "equals": true }
  }
  ```

- **The menu's language:** the mod's `common::Texts` load in the language of the menu's texts, the game's or the one the
  player picked in it, over the one the mod's load gives, and load again as the player picks another, told by the menu's
  `LanguageChanged` event. It needs a menu of API version 3; with an older one, or none, a load's language stays.
- **`Settings::modsConfigMinVersion`** is the oldest menu API the mod works with, 1 by default. A mod
  that uses something newer checks first, `ModsConfigFO4Client::get().apiVersion() >= 2`; one that
  can't work at all with an older menu sets the setting, and isn't connected to one, with a warning.
- **One client per name:** a mod that connects a client of its own under its name gets none, and the
  framework's is refused, with a warning in the menu's log.

## The client

The client is `mods_config::api::ModsConfigFO4Client`, of the client header. A mod adds what the menu
calls to it in C++, at any time: what is added before `kPostLoad` is given to the menu as the client
connects. While Mods Config FO4 VR is not installed nothing is called.

```cpp
#include "core/modsconfig/ModsConfigFO4Api.h"

using namespace mods_config::api;
auto& modsConfig = ModsConfigFO4Client::get();

// a function that a button of the config spec runs: { "type": "CallNativeFunction", "function": "calibrate",
// "params": { "samples": 30 } }. Its message is the result in the menu's help line
modsConfig.addFunction("calibrate", [](const Params& params) {
    const float height = measureHeight(params.getInt("samples", 10));
    return FunctionResult{ .done = true, .message = std::format("Done: {:.2f} m.", height) };
});

// a state that a condition of the config spec asks: { "clientState": "calibrating", "equals": false }
modsConfig.addState("calibrating", [] { return std::optional<Value>(isCalibrating()); });

// a state that a setting of the config spec is kept in: "storage": { "clientState": "pipboyType" }. The
// setter applies the value in the mod as the menu changes it
modsConfig.addState("pipboyType", [] { return std::optional<Value>(pipboyType()); },
    [](const Value& value) { setPipboyType(std::get<int>(value)); });

// the options of a choice with "listFromClientCallback": true, by the setting's id
modsConfig.addOptions("preset", [] { return std::vector<Option>{ { .value = std::string("default"), .text = "Default" } }; });

// an entry of the quick launch section and the function a press runs, by its name, which a button
// can run too. A function that opens the mod's own UI minimizes the menu, and the mod shows it again
// as the UI closes
modsConfig.addQuickLaunch("openPipboyConfig", { .text = "FRIK: Pip-Boy", .help = "Moves the Pip-Boy on your wrist.", .buttonText = "Place" },
    [&modsConfig](const Params&) {
        if (!isSkeletonReady()) {
            return FunctionResult{ .done = false, .message = "The body is not ready yet." };
        }
        openPipboyConfig([&modsConfig] { modsConfig.restoreMenu(); });
        modsConfig.minimizeMenu();
        return FunctionResult{ .done = true };
    });

// a quick action: a function that does its work, whose message the help line tells
modsConfig.addQuickLaunch("recalibrate", { .text = "Recalibrate", .help = "Measures your height again.", .buttonText = "Run" },
    [](const Params&) { return FunctionResult{ .done = true, .message = "Calibrated." }; });

// the menu's events, and the page of the config spec that is shown; LanguageChanged tells the menu's language(), "de"
modsConfig.subscribeToMenuEvents([](const MenuEventType event, std::string_view pageId) { /* ... */ });
const bool spheresShown = modsConfig.shownPage() == "spheres";

// what the ray is on: the id of its row, then of each section or activation sphere it is in, innermost first
modsConfig.subscribeToPointing([](const std::vector<std::string>& ids) { /* ... */ });
const bool zonePointed = modsConfig.isPointedAt("holsterZones");
// an activation sphere lights by itself while the ray is on its rows: see the game README's Activation spheres

// the mod's wrist button opens its settings in the menu, on a page by its id
modsConfig.openMenu("body");

// the mod's own UI hands an edit back to the menu as a pending value, by the setting's id, which
// the menu's Save writes
modsConfig.setPendingValue("fScale:Main", 1.5f);
```

- **Names** of functions, states and options are registered once: the first stays. A quick launch
  entry adds its function, under its name.
- **A function returns at once.** Longer work goes on after it, and a state tells the rows that it runs.
- **A state's setter** applies what the menu gives it: each preview of a `live` setting, its Discard,
  and the value a Save wrote. It doesn't persist: a mod that keeps the value writes it from
  `subscribeToSaves`. A state with no setter is a `readOnly` setting's.
- **`minimizeMenu` / `restoreMenu`** move the menu aside and back, from any flow of the mod.
  `restoreMenu` does nothing unless the menu is minimized.
- **`closeMenu`** closes the menu as the player's Exit does: with unsaved changes it asks first, or
  drops them with `closeMenu(true)`. It needs a menu of API version 2, and does nothing on an older one.
- **`setPendingValue`** hands an edit of the mod's own UI to the menu as a setting's pending value, in
  its valueType, so the menu's Save writes it. The menu takes it while it shows the mod, shown or
  minimized, but not from a `subscribeToChanges` or `subscribeToSaves` handler. The mod applies the value
  before it hands it over: a `live` one comes back during the call marked `handedOver`, which the live
  preview records with no reload, so a mod can hand over a value every frame.
- **`subscribeToChanges` / `subscribeToSaves`** tell each change of a `live` setting and what each Save
  wrote, for what the overrides don't cover ([live preview](#live-preview-of-the-config)).
- **`api()`** is the menu's interface, for what the class doesn't wrap; null until connected.
- **Game thread:** everything runs on it. A callback that throws or faults cuts the mod's client off
  until the game restarts.

The calls, what may pass between the DLLs and the versions are in the client header and the menu's
[Native API](https://github.com/ArthurHub/F4VR-Mods-Config/blob/main/docs/design/architecture.md#native-api).

## Live preview of the config

A `live` setting kept in the mod's own config file is previewed with no code of the mod's.
`ConfigPreviews`, which `ModBase` subscribes to the client, turns the menu's changes into session
overrides, under the owner `modsConfigF4SEName()`, `ModsConfigFO4VR` in VR and `ModsConfigFO4` on flat:

- **A preview** sets the override of the value's path (`Main` and `fScale` for `["Main", "fScale"]`), and
  the config reloads as for a change of the file.
- **A Discard** clears it, and the file's value applies again.
- **A Save** clears the overrides of what it wrote, with one reload that reads the file.
- **A change the mod handed over** (`handedOver`, from its own `setPendingValue`) sets or clears the override
  with no reload: the mod has the value already, and its values not handed over yet stay.

So a value the mod reads on each load previews live; one read only at startup doesn't, and its setting
says `restart`. A setting of another file or of the game is the mod's, through `subscribeToChanges` and
`subscribeToSaves`. The overrides of devbench and the mod's API callers stay.

## Overrides the menu shows

A value another caller overrides for the session, as another mod does through the mod's API, makes a change
of its setting in the menu do nothing until the override ends. `ConfigPreviews` answers the menu, through
the client's `addOverrides`, with every override of a setting kept in the mod's config file
(`getConfigOverrides(section, key)`): the owner's name, as the caller gave it, and the value in the
setting's type, the one in effect first. It leaves none out: the menu drops its own previews, under its name.
The menu marks the row and names the owner and the value in effect.

A mod with overrides of its own, outside the config, adds a source the same way:

```cpp
modsConfig.addOverrides([](const Setting& setting) {
    return setting.id == "fScale:Main" && g_scaleLocked ? std::vector<Override>{ { .owner = "Photo mode", .value = 1.0f } } : std::vector<Override>{};
});
```

## Vendored header

`ModsConfigFO4Api.h` is the menu's client header, copied verbatim from its `src/api/`: never edit or
reformat it here. It holds the interfaces between the DLLs and the C++ client over them, compiled into
the mod, and has its own include guard, so a mod with its own copy compiles with both.
