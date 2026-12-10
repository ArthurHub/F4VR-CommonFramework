# CLAUDE.md

The FO4 Common Framework is a **static library** for F4SE plugins of Fallout 4 VR and flat Fallout 4, on
[FO4-CommonLib](https://github.com/ArthurHub/FO4-CommonLib): the plugin lifecycle (`ModBase`), TOML
config with hot-reload, Dear ImGui panels, devbench and Mods Config FO4 VR integration, perf timing,
game-state utilities, and in VR the controller input, the VR UI and an overlay renderer (lines, text,
images). A build is for one game (`F4CF_RUNTIME`). Its
version and every change a mod sees are in [`docs/CHANGELOG.md`](docs/CHANGELOG.md). A mod starts
from [`mod-template/`](mod-template/), following [`docs/creating-a-new-mod.md`](docs/creating-a-new-mod.md).

## Build and test

- Needs `VCPKG_ROOT` set, Visual Studio 2022 (v143) or 2026 (v145) x64, CMake 4.2+, and
  `git submodule update --init --recursive`.
- Shaders are `shaders/*.hlsl` beside their code, compiled by the Windows SDK's `fxc` at build time and embedded as
  bytecode ([`cmake/shaders.cmake`](cmake/shaders.cmake)): a new one gets an `f4cf_compile_shader` call in
  `CMakeLists.txt`, and the game compiles no HLSL.
- `cmake --preset default` generates the VS solution in `build/`; project changes go in
  `CMakeLists.txt`. Build with `cmake --build build --config Release`, test with
  `ctest --test-dir build -C Release`.
- CMake options:
  - `F4CF_RUNTIME` (VR): `VR` or `FLAT` (flat Fallout 4, 1.10.163, 1.10.984 and 1.11.240). `FLAT` builds FO4-CommonLib for
    flat and links no OpenVR. `src/core/` and `tests/core/` are both runtimes', `vr/` VR's and `flat/` flat's, and a
    build leaves out the other runtime's folder; a file of `core/` guards its few VR lines with
    `#ifdef ENABLE_FALLOUT_VR`. An API with a side per runtime has a file of each in the runtime folders: `GameRuntime`
    (`vr/GameRuntimeVR.cpp`, `flat/GameRuntimeFlat.cpp`), the draw host of `core/render/DrawHost.h`, and the input source
    of `core/imgui/InputSource.h`.
  - `F4CF_WITH_IMGUI_UI` (ON): OFF drops `f4cf::imgui` and its headers, so code using it fails to compile.
  - `F4CF_WITH_TRACY` (ON): adds the `Tracy` configuration, Release plus the Tracy client ([perf README](src/core/perf/README.md#tracy)). A mod's `CMakeLists.txt` writes `$<CONFIG:Release,Tracy>` wherever it means Release.
  - `F4CF_BUILD_TESTS`: ON when top-level, OFF under a mod's `add_subdirectory`, where turning it on needs `catch2` in the mod's `vcpkg.json`.
  - `COMMON_LIB_F4VR_PATH` overrides `external/FO4-CommonLib`.

### Tests

Catch2, in two executables; a new test file is added to [`tests/CMakeLists.txt`](tests/CMakeLists.txt).
Test files sit in a folder per `src/` area, and the folder starts each CTest name
(`linked: config: ConfigBase: ...`), which the VS Code Testing panel shows as a tree with
`cmake.ctest.testSuiteDelimiter` set to `": "`. Built with a mod's tests, they start with `framework: `
as well, so they are a tree of their own beside the mod's. A folder's tests are picked by their file's name, so
a test file's name is unique across the folders. The executables are built of the pieces a mod's
tests use, in [`cmake/tests.cmake`](cmake/tests.cmake) ([docs/mod-tests.md](docs/mod-tests.md)), so a
change there reaches every mod.

- `tests/<area>/*.cpp`: **plain std** logic. The binary compiles the `.cpp` files it covers directly
  (listed in `tests/CMakeLists.txt`), with no PCH, F4SE or CommonLibF4. This is the first choice:
  put game-independent logic in a plain-std file of its own (`vr/input/AxisRepeat`, `core/config/ConfigFile`)
  and test it here.
- `tests/linked/<area>/*.cpp`: code that needs the framework and CommonLibF4 to link, but not the game to
  run. `F4CF::test_no_game` ([`tests/support/NoGame.cpp`](tests/support/NoGame.cpp)) sets
  `REL::NO_GAME`, so every game address resolves into an unusable range and a test that calls the
  game crashes with an access violation. Nodes, the left-handed setting, controller state and OpenVR
  stay out of reach.
- `tests/support/`: the pieces a mod's tests link as well (`cmake/tests.cmake`), as `TextsChecks`, the checks of a
  mod's texts files; tested in `tests/linked/support/`.

## Code style

- `pre-commit run --files <changed files>` formats with clang-format (180 columns, 4-space indent,
  CRLF, `T* p`) and runs the repo's checks. After cloning, `pre-commit install` once.
- Vendored verbatim, so never edited or reformatted: `src/core/devbench/DevBenchAPI.h/.cpp` and
  `src/core/modsconfig/ModsConfigFO4Api.h`. `tools/config-spec-check/ModsConfigSpecCheck.exe` is Mods Config FO4 VR's
  build, copied here by its `update_framework_spec_check` target, which the template's pre-commit runs.
- License: GPL-3.0-or-later with the Modding Exception ([`EXCEPTIONS.md`](EXCEPTIONS.md)). Code or a
  library added here, vendored or from vcpkg, is under a GPL-compatible license, since a mod links it into its DLL.
- The binding prompt icons in `mod-template/data/mod/Textures/MyMod/f4cf/bindings/` are drawn by
  `tools/gen_binding_icons.py` (Pillow and NumPy): change the script and run it, never the icons.
- **State that exists once** is a class with one instance, not free functions over file-level statics: a
  private constructor, `static T& get()` over a function-local static, made on first use so a mod's static can
  call it, and the state in private members, grouped by the thread that touches it where threads share it
  (`imgui::internal::Renderer`). Methods the framework calls go under an `// Internal:` comment, and one a mod
  calls often gets a short facade (`debug::dd()`).
- **A stateless seam with a side per game** stays free functions, declared in `core/` and defined once in each
  runtime's folder (`core/imgui/ImGuiRuntime.h`): with no state to keep, a class would only wrap them.
- **A new public API**, as the old one is not all like it yet: stateless helpers are free functions in a namespace,
  not a struct of statics; names are camelCase; a string parameter that is only read is `std::string_view`, and
  `const std::string&` where it is kept or handed to a C API; a getter matches its class's neighbors (`getX()` or
  `x()`); a `bool` parameter every caller passes the same way gets that as its default.
- **The framework does the work:** where the framework can drive a feature itself, a mod implements no interface
  and makes no per-frame call for it (`ModBase` calls the UI manager's frame update), with a way out only for a mod
  that really differs (FRIK calls the UI update mid-frame). A setting that doesn't differ per element goes once on
  the subsystem's manager, not on each element. It is still the smallest version that works.
- **Controls:** the framework has basic and layout controls (`imgui::controls`); an editor that knows a mod's
  setting (a color, a binding, a transform) stays in the mod, and a new kind of control (toasts, tables, tabs)
  waits for a mod that needs it.

## Docs

Each subsystem's README is canonical for its API and behavior. Update it with the code, and add a
`docs/CHANGELOG.md` entry for anything a mod sees. Keep this file to the map and the traps.

- `mod-template/` is what a new mod copies, and an existing mod copies again from it: a change to its
  files, its `f4cf\` assets or its `[Debug]` keys updates
  [`docs/creating-a-new-mod.md`](docs/creating-a-new-mod.md) and the template's own `README.md` and
  `CLAUDE.md`, and the CHANGELOG's **Upgrading** says what an existing mod copies.
- `docs/tech/` holds design notes and investigations, not API docs: a README wins where they differ.

## Map

Each area is in `src/core/`, and its runtime-specific files in the same area under `src/vr/` or `src/flat/`; a mod
includes a header by its path under `src/` (`core/imgui/ImGuiCanvas.h`). `PCH.h` does `using namespace f4cf;`. A
mod derives from `ModBase` (its one instance `ModBase::get()`) and
overrides `onModLoaded` (F4SE load: Papyrus, hooks), `onGameLoaded` (once), `onGameSessionLoaded`
(each new game and save load), optionally `onGameSessionUnloading` (before each) and the co-save's `onCoSaveWrite` /
`onCoSaveRead` (`Settings::coSaveId`), and `onFrameUpdate` (every frame, the main menu's and a load's too, so it checks
`game::isPlayerLoaded()`). It writes its F4SE exports with `F4CF_PLUGIN_EXPORTS()`, and its config derives from
`ConfigBase(name, resourceId)`, the file `<name>\<name>.toml` in `config::modsConfigPath()`.

| Folder | Namespace | What it is | Read |
|--------|-----------|------------|------|
| `src/core/ModBase.*`, `core/Logger.h` | `f4cf`, `f4cf::logger` | Lifecycle, `ModBase::Settings`, spdlog logging and its sampled loggers | [src/README.md](src/README.md) |
| `src/core/GameRuntime.h`, `core/MainLoopHook.h` | `f4cf` | What `ModBase` does per game (`vr/GameRuntimeVR.cpp`, `flat/GameRuntimeFlat.cpp`), the frame hook at the site it gives | [src/README.md](src/README.md) |
| `src/core/config/` | `f4cf`, `f4cf::config` | `ConfigBase`: TOML load/save, hot-reload, overrides, migration | [src/core/config/README.md](src/core/config/README.md), [docs/debug-config.md](docs/debug-config.md) |
| `src/vr/input/`, `core/input/` | `f4cf::input` | VR: controller input (`input::controllers()`), suppression (`input::suppressor()`), haptics (`input::haptics()`); both: the bindings, haptic patterns and flat's key bindings (`KeyCombo`) as values | [src/vr/input/README.md](src/vr/input/README.md), [docs/input-binding.md](docs/input-binding.md) |
| `src/vr/vrui/` | `f4cf::vrui` | VR UI: drawn panels and buttons, layout, `vrui::uiManager()`, binding prompts | [src/vr/vrui/README.md](src/vr/vrui/README.md) |
| `src/core/render/` | `f4cf::render` | Overlay drawing: the draw callbacks, the text font, textures; VR's shared Submit hook, primitives and scene-depth occlusion; flat's host in the UI pass | [src/core/render/README.md](src/core/render/README.md), [docs/tech/scene-depth-occlusion.md](docs/tech/scene-depth-occlusion.md) |
| `src/core/imgui/` | `f4cf::imgui` | Dear ImGui canvases on world-space quads, the wand pointer, the VR keyboard; on flat, canvases on the screen with the game's cursor | [src/core/imgui/README.md](src/core/imgui/README.md), [docs/tech/vr-keyboard.md](docs/tech/vr-keyboard.md) |
| `src/core/imgui/controls/` | `f4cf::imgui::controls` | A panel's small controls in one look: text, marks and icons, frames, in the `imgui::Theme`; their targets for devbench | [src/core/imgui/controls/README.md](src/core/imgui/controls/README.md) |
| `src/vr/debug/` | `f4cf::debug` | Immediate-mode in-world debug draw (`debug::dd()`), the debug adjuster | [src/vr/debug/README.md](src/vr/debug/README.md), [docs/debug-config.md](docs/debug-config.md) |
| `src/core/game/` | `f4cf::game` | Game state: nodes, menus, Scaleform, the console, Papyrus through FO4-CommonLib, the co-save, work handed to the game thread; VR's skeleton, player rotation, wands and activation spheres; flat's game input queue and hidden menu. No addresses of its own, those are FO4-CommonLib's | [src/core/game/README.md](src/core/game/README.md), [docs/activation-spheres.md](docs/activation-spheres.md) |
| `src/core/common/` | `f4cf::common` | Math (quaternions, matrices), utilities, `TomlEditor`, hooking a game call (`writeCallHook`), a mod's texts and their translations (`Texts`) | [src/core/common/README.md](src/core/common/README.md) |
| `src/core/devbench/` | `f4cf::devbench` | The mod's devbench tool: actions an agent calls in the running game | [src/core/devbench/README.md](src/core/devbench/README.md) |
| `src/core/modsconfig/` | `mods_config::api` | The mod's Mods Config FO4 VR client and its config previews | [src/core/modsconfig/README.md](src/core/modsconfig/README.md) |
| `src/core/perf/` | `f4cf::perf` | Hot-path timing (`F4CF_PERF_SCOPE`), GPU timers, Tracy | [src/core/perf/README.md](src/core/perf/README.md) |

## Traps

Most bugs here come from running code on the wrong **thread** or from a **lifetime** that ends too soon.

- **Render thread**: a `render` draw callback runs, in VR, in the game's player-space pass, or at Submit for
  debug draw: the game thread during play, and the loading screen's thread at Submit while one is up
  (the pass doesn't run then); on flat, in the game's UI pass, on the thread that draws it. It never touches
  nodes, forms or config, never calls OpenVR, and
  restores anything it binds beyond `ScopedPipelineState`. A producer fills a `render::PrimitiveDraw`
  on the game thread and `publish()`es it.
- **Config load thread**: with the frame hook (`setupMainGameLoop`), a change of the file is applied on the game
  thread at the start of a frame (`applyFileChangesOnFrame`); without it, `loadConfigInternal()` runs on the file
  watcher's thread. An override loads on its setter's thread. Either way `loadConfigInternal()` only reads values, and
  engine work after a load goes in a `subscribeForConfigChangedEvent` callback, which runs on the game thread.
- **OpenVR thread**: the input suppression hook runs there and reads one atomic mask.
  `input::suppressor()` `suppress`/`release`/`reset` are game thread calls, and nothing on that hook
  calls F4SE or CommonLibF4.
- **devbench listener thread**: actions run on the game thread by default. `RunOn::Listener`
  actions and the state provider touch no game or mod state, and the state struct holds plain values,
  since a snapshot outlives its frame.
- **Game thread only**: `render::Texture::load()` / `view()`. Work for it from another thread goes through
  `game::runOnGameThread`, never F4SE's `AddTask`, which on Fallout 4 VR runs tasks on worker threads.
- **Lifetime**: render callbacks are never unregistered and the vtable patches are never removed, so
  a layer is held as a static. Draw order is declared (`DRAW_ORDER_*`), never taken from registration
  order.
- **Render regressions and the mod set**: an upscaler (DLSS/FSR) or another overlay mod hooking the same seam
  (RPS UI Framework) changes the passes and viewports scene depth sees. So overlay or depth behaviour that changes
  between runs may come from the mod set, not the code. Before suspecting a code change, check which plugins the run
  loaded (the F4SE logs it wrote, the upscaler's mode). The setups to test against are in
  [scene-depth-occlusion.md](docs/tech/scene-depth-occlusion.md#exit-criterion).
- **ImGui images** go through `imgui::image` / `imgui::addImage` with a `render::Texture`, so the
  published frame keeps the view alive; `ImGui::Image` with a raw view does not.
- **Config saves** go through `ConfigBase` (`saveConfigValue(s)`, several in one `saveConfigValues`),
  which is how a write is known as the mod's own; any other write is loaded back as someone else's
  change. An override's owner clears only its own overrides.
- **devbench tool names** are one flat namespace in which a duplicate silently replaces the earlier
  tool, so the name comes from the mod's name, `ModBase::getName()`. A devbench C-ABI slot newer than the first
  version needs a `GetBuildNumber()` check.
- **The mod's `Version.h`** defines `Version::` for the whole DLL, and the framework has none: framework code never
  reads `Version::`, which is the mod's. It finds the mod's DLL by `common::ownModule()`, and its own version is
  `F4CF_VERSION`.
- **Paths and statics**: a value a mod's static may read, as the `My Games` paths, is a function over a function-local
  static (`config::myGamesPath()`), never a global made as the DLL loads, whose order against the mod's statics is
  unknown.
- **Logging from a hot path**: a message that can repeat every frame goes through the sampled logger of its level,
  `logger::sampleWarn(5000, ...)`, with a `SampleKey` where callers must not share one budget (a client's name).
  Every format and key stays in a map for the life of the DLL, so a format made at runtime never holds a changing
  value. A log filtered out still evaluates its arguments: one that builds a string is under `logger::isDebugEnabled()`.
- **An exception from the mod** in a lifecycle hook or the frame is logged with its stack trace and stops the mod's frame
  (`ModBase::stopFrame`): for the rest of the game after `onGameLoaded`, else until the next session. Nothing is thrown
  into the game, the held input is reset, and devbench `health` says why (`frameStopped`).
- **A call hook** goes through `common::writeCallHook`, which checks the call, chains onto another plugin's hook of it
  and logs whose; a hand-written `write_call` overwrites what it doesn't recognize.
- **Trampoline**: each framework hook takes a 14-byte jump of the reserve `ModBase` allocates beside the mod's
  `trampolineAllocationSize` (`FRAMEWORK_TRAMPOLINE_SIZE`, `ModBase.cpp`, 4 hooks today). A new framework hook raises
  the reserve, never the mod's setting.

## Reverse engineering

Before looking up an RVA, struct offset or hook target, read the F4VR reference library's guide,
`C:\Stuff\GitHub\Mine\Modding-Reference\F4VR\CLAUDE.md`. The framework has no addresses of its own: a
game function, global, setting or hook site it needs goes in FO4-CommonLib, following its
[CLAUDE.md](external/FO4-CommonLib/CLAUDE.md): tagged `// VR: tested`, `// VR: checked` or `// VR: broken (why)`, and
its `VRAddressCheck` run against the game before committing.
