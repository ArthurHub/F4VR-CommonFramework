# Upgrading a mod to 0.8

0.8.0 splits the framework's sources by the game they run in, gives two folders the names of what is left in
them, and renames the framework, the FO4 Common Framework, with the names of it that said F4VR. A mod's code does
what it did; its includes, a few names, the way it builds `ModBase` and the targets its CMake files link change. A
script makes the change.

## What changed

- **The layout**: `src/core/` runs in both games, `src/vr/` in Fallout 4 VR only, and `src/flat/` in flat
  Fallout 4 only. A build leaves out the other game's folder. A mod includes a header by its path under
  `src/`, runtime first: `#include "core/imgui/ImGuiCanvas.h"`, `#include "vr/input/VRControllersManager.h"`.
- **Two names**: `f4vr/` is `game/`, namespace `f4cf::game`, and `vrcf/` is `input/`, namespace
  `f4cf::input`. `vrui`, `imgui`, `render`, `config`, `common`, `perf`, `debug`, `devbench` and `modsconfig`
  keep their names and namespaces.
- **Three files lost the `F4VR` prefix**: `F4VRUtils` is `core/game/GameUtils`, `F4VRSkelly` is `vr/game/Skelly`,
  and `F4VRThumbstickControls` is `vr/game/ThumbstickControls`, whose type is `ThumbstickControls` too.
- **What moved out of a VR file into its own**:
  - the binding types (`Hand`, `InputBinding`, …) are in `core/input/InputBinding.h`, which
    `VRControllersManager.h` includes; `VRControllersManager::DisabledBinding` is `input::DISABLED_BINDING`
  - the haptic patterns are in `core/input/HapticPatterns.h`, and `VRControllersHaptic::getPattern(p)` is
    `getHapticPattern(p)`; the player, `input::haptics()`, is `vr/input/VRControllersHaptic.h`
  - `getVRPlayerNodes()` and the wand accessors are in `vr/game/VRPlayerNodes.h`, and `isPrimaryHand` and
    `setWandsVisibility` in `vr/game/Hands.h`
  - `StereoCameraConstants` is `vr/render/StereoCamera.h`, and `render::screenSize()` `flat/render/ScreenSize.h`
  - `theme.panelStyle()` is `imgui::panelStyle(theme)`, and `theme.keyboardStyle(base)`
    `imgui::keyboardStyle(theme, base)`, in `vr/imgui/ImGuiThemeVR.h`
- **The top of `src/`**: `ModBase.h`, `Logger.h` and `MainLoopHook.h` are in `core/`, `DebugAdjuster.h` in
  `vr/debug/`, namespace `f4cf::debug`. `PCH.h` stays at `src/PCH.h`.
- **The flow flags' helpers**: `common::getPointFromDebugFlowFlags()` and `getMatrixFromDebugFlowFlags()` are the
  `[Debug]` section's `flowFlagsAsPoint()` and `flowFlagsAsRotation()`: `config.debug.flowFlagsAsPoint()`.
- **`logger::sample`** is `logger::sampleInfo`, beside a sampled logger for each level (`sampleWarn`, ...).
- **`fs`**: `Logger.h` no longer declares `namespace fs = std::filesystem;` for every file that includes it.
- **`ModBase`'s constructor**: it takes the mod's name, version and config, then `Settings`, a struct of the rest
  given with designated initializers: `ModBase(Version::PROJECT, Version::NAME, &g_config, { .trampolineAllocationSize =
  64, .setupMainGameLoop = true })`. `Settings`' constructors are gone, and so are its `name`,
  `version` and `config`, which `getName()`, `getVersion()` and `getConfig()` read.
- **The singletons**: `input::VRControllers`, `VRHaptics` and `VRControllersSuppress` are `input::controllers()`,
  `input::haptics()` and `input::suppressor()`, `vrui::g_uiManager->` is `vrui::uiManager().`, and `g_mod->` is
  `ModBase::get().`: each a class of one instance, made on first use. The UI manager is there before the game has
  loaded, so a check that it is not null goes.
- **The names without F4VR**: `vrui::F4VR_PANEL_STYLE` and `F4VR_BUTTON_STYLE` are `F4CF_PANEL_STYLE` and
  `F4CF_BUTTON_STYLE`, and a draw callback's `render::SubmitFrame` and `SubmitDrawCallback` are `DrawFrame` and
  `DrawCallback`.
- **Finding and linking the framework**: a mod's `CMakeLists.txt` checks for `src/core/ModBase.h` where it checked for
  `src/ModBase.h`, and its CMake files link `F4CF::framework`, `F4CF::test_main` and `F4CF::test_no_game` in place of
  `F4VRCommon::`. `F4VR_COMMON_FRAMEWORK_PATH` and `COMMON_LIB_F4VR_PATH` keep their names.
- **The repos' names**: the framework is `ArthurHub/FO4-CommonFramework`, its CommonLib `ArthurHub/FO4-CommonLib` and
  Mods Config FO4 VR `ArthurHub/FO4-Mods-Config`. GitHub sends the old URLs to the new ones, so an old clone still
  fetches. A mod's submodule moves to `external/FO4-CommonFramework`, and the framework's own to
  `external/FO4-CommonLib`.

Where a folder's files went:

| Was | Is |
| --- | --- |
| `f4vr/` | `core/game/`; VR's skeleton, thumbstick, turning, weapon tracking, wands and activation spheres in `vr/game/`; flat's `GameInput` and `HiddenMenu` in `flat/game/` |
| `vrcf/` | `vr/input/`; the binding parser and the haptic patterns, which a mod edits as values, in `core/input/` |
| `vrui/` | `vr/vrui/` |
| `debug/` | `vr/debug/` |
| `imgui/` | `core/imgui/`; the wand pointer, the VR keyboard and `UIImGuiPanel` in `vr/imgui/`; flat's cursor in `flat/imgui/` |
| `render/` | `core/render/`; the Submit hook, the primitives and the scene depth in `vr/render/`; flat's draw host in `flat/render/` |
| `common/`, `config/`, `perf/`, `devbench/`, `modsconfig/` | `core/…` |

The script's `HEADERS` table has every header's old and new path.

## Upgrade

From the mod's folder, with the framework's submodule at 0.8.0 and a clean working tree, move the submodule to its
new name, then run the script:

```
git mv external/F4VR-CommonFramework external/FO4-CommonFramework
git submodule set-url external/FO4-CommonFramework https://github.com/ArthurHub/FO4-CommonFramework.git
git submodule update --init --recursive
python external/FO4-CommonFramework/tools/upgrade_to_0_8.py .
```

The framework's CommonLib checks out at `external/FO4-CommonFramework/external/FO4-CommonLib` from the git folder it
had, and its old folder, `external/CommonLibF4VR` beside it, stays behind: delete it. A local
`CMakeUserPresets.json` whose `F4VR_COMMON_FRAMEWORK_PATH` or `COMMON_LIB_F4VR_PATH` points at a renamed folder
follows it, and the build folder, which keeps the old paths, is deleted and configured again.

It rewrites the includes of the framework's headers, the two namespaces, `F4VRThumbstickControls`, the calls
of what moved (the flow flags' helpers through `ModBase::get().getConfig()`), `fs::` as `std::filesystem::` and a
`ModBase(Settings(...))` as `ModBase`'s new constructor, its arguments as they were, drops `preloadRendering`, which is gone, the singletons by their facades and the names without F4VR, in the
`.h`, `.cpp`, `.inl`, `.rc` and `.template` files under `src/` and `tests/`, in code and comments, and the check
and the targets and the framework's folder in its CMake files, and includes the header a moved function is in where it is called. It lists what it changed. Running it again changes nothing. Format the changed files after it
(`pre-commit run --files ...`): the includes' new paths sort into a new order.

Then, by hand:

- **The framework's folder elsewhere**: `git grep F4VR-CommonFramework` finds what still names it, as the mod's
  `.pre-commit-config.yaml`, its `.github/workflows/`, its scripts and its docs.
- **A null check of `g_uiManager`**, which the script makes `if (vrui::uiManager())`, does not compile: remove the
  check, as the UI manager is always there.
- **A `Settings` built elsewhere**, as in a function the constructor calls, is left as it is: give its fields to
  `ModBase`'s constructor as above. A field set in the constructor's body (`_settings.setupMainGameLoopLate = true;`)
  keeps working, and can move into the designated initializers.
- **A string literal** that names `f4vr` or `vrcf` is listed and left as it is: it may be data, as a texture
  path or a config key.
- **A local named `input`** hides the namespace `input` in its scope, so `input::Hand` there does not compile:
  rename the local, or write `f4cf::input::Hand`.
- **A mod's docs** that link into the framework's `src/` follow the new paths.
- **A mod built for flat too** includes `core/input/HapticPatterns.h` in its shared files that only name a
  pattern: the script gives an include of the old haptics header the VR player's.
- **`BASE_PATH`** is `config::modsConfigPath()`, by hand, as a mod may have a `BASE_PATH` of its own. A config of
  the default file takes `ConfigBase(Version::PROJECT, IDR_CONFIG)` and needs no path of its own, as the template's.
- **A mod's tests** of the framework's test pieces keep working; the framework's own test names start with
  their runtime folder (`core: config: ...`).

A mod for flat Fallout 4 also reads the [CHANGELOG](CHANGELOG.md)'s 0.8.0 notes on the flat build.
