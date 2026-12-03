# FO4 Common Framework

[![standard-readme compliant](https://img.shields.io/badge/readme%20style-standard-brightgreen.svg?style=flat-square)](https://github.com/RichardLitt/standard-readme)
[![License: GPLv3](https://img.shields.io/badge/license-GPLv3-blue.svg?style=flat-square)](LICENSE)

> A static library for building F4SE plugins for Fallout 4 VR and flat Fallout 4 on top of [CommonLibF4VR](https://github.com/ArthurHub/CommonLibF4VR).

The FO4 Common Framework gives mod authors a ready-made foundation so they can focus on their mod
instead of the plumbing: plugin lifecycle management, TOML config with hot-reload, Dear ImGui panels, a
large set of game-state utilities, and in Fallout 4 VR controller input and an in-world VR UI widget
system with its own overlay renderer. Mods link it as a static library and start from the included
`mod-template/`. A build is for one game: Fallout 4 VR, or flat Fallout 4 (1.10.163, 1.10.984 and 1.11.240).

## Table of Contents

- [Background](#background)
- [Install](#install)
- [Usage](#usage)
- [Modules](#modules)
- [Maintainers](#maintainers)
- [Contributing](#contributing)
- [Acknowledgements](#acknowledgements)
- [License](#license)

## Background

Writing an F4SE plugin means re-solving the same problems every time: hooking the game main loop,
registering Papyrus functions, drawing UI, loading config that can change at runtime, and in Fallout 4
VR reading OpenVR controllers and drawing in 3D space. This framework packages those into one reusable
library on [CommonLibF4VR](https://github.com/ArthurHub/CommonLibF4VR). Its version and every change a
mod sees are in the [changelog](docs/CHANGELOG.md).

What it provides, in both games unless it says VR:

- **Plugin lifecycle** — a `ModBase` class with `onModLoaded` / `onGameLoaded` / `onGameSessionLoaded` / `onFrameUpdate` hooks.
- **Config** — `ConfigBase`: TOML loading, saves that keep the file's comments and layout, embedded defaults, version migration, and file-watch hot-reload.
- **Dear ImGui** — the full immediate-mode widget set with a themed set of controls: in VR on world-space quads, standalone or as an element in a VR UI layout, with a VR keyboard; on flat as panels on the screen with the game's cursor, mouse and keys.
- **Overlay rendering** — in VR, world-space lines, panels, images and text drawn over the view through one shared compositor hook, hidden behind the world where you want them to be; on flat, drawn in the game's own UI pass.
- **VR controller input** (VR) — debounced button/trigger/thumbstick reads, rebindable bindings, haptics, and owner-keyed input suppression.
- **VR UI** (VR) — panels, buttons and containers drawn from text and images at runtime, pressed by the fingertip.
- **Debug draw** (VR) — immediate-mode wire primitives, world labels and a watch table, at zero cost until the first call.
- **Game utilities** — node manipulation, player/weapon/menu state, Scaleform/HUD access, the console, Papyrus and math; in VR the skeleton, wands and activation spheres.
- **Tooling** — a devbench tool per mod for agents driving the running game, a [Mods Config FO4 VR](https://github.com/ArthurHub/F4VR-Mods-Config) client, perf timing with Tracy, and the pieces of a mod's unit tests.

### Mods built on the framework

- [FRIK - Full Player Body with IK](https://github.com/rollingrock/Fallout-4-VR-Body)
- [Comfort Swim VR](https://github.com/ArthurHub/F4VR-ComfortSwim)
- [Immersive Flashlight VR](https://github.com/ArthurHub/F4VR-ImmersiveFlashlight)

## Install

### Prerequisites

- `VCPKG_ROOT` environment variable pointing to a [vcpkg](https://github.com/microsoft/vcpkg) installation
  - `git clone https://github.com/microsoft/vcpkg.git`
  - run `bootstrap-vcpkg.bat`. Example: `C:\github\vcpkg\bootstrap-vcpkg.bat`
  - Set environment variable `VCPKG_ROOT`. Example: `setx VCPKG_ROOT "C:\github\vcpkg"`
- Visual Studio 2022 (v143) or 2026 (v145), x64 only with C++ Desktop Development
  - `winget install -e --id Microsoft.VisualStudio.Community --source winget --override "--passive --wait --add Microsoft.VisualStudio.Workload.NativeDesktop --includeRecommended --norestart"`
- CMake 4.2+
  - `winget install -e --id Kitware.CMake --source winget`

### Add to your mod

Add the framework as a git submodule of your mod's repo:

```sh
mkdir external
git submodule add https://github.com/ArthurHub/F4VR-CommonFramework.git external/F4VR-CommonFramework
git submodule update --init --recursive
```

### Build the framework standalone

To build or hack on the framework by itself:

```sh
git clone https://github.com/ArthurHub/F4VR-CommonFramework.git
cd F4VR-CommonFramework
git submodule update --init --recursive
cmake --preset default          # VS 2026; or: cmake --preset vs2022
```

This generates a Visual Studio solution in `build/`. Open `build/FO4CommonFramework.slnx`, then build
and debug as usual. All project configuration changes go in `CMakeLists.txt`, not the VS project. The
unit tests run with `ctest --test-dir build -C Release`.

Build options:

- `F4CF_RUNTIME` (`VR`): the game the build is for, `VR` (Fallout 4 VR) or `FLAT` (flat Fallout 4, 1.10.163,
  1.10.984 and 1.11.240 in one build). One build runs in one game. `src/core/` is both games', `src/vr/` Fallout 4 VR's and
  `src/flat/` flat Fallout 4's, and a build leaves out the other game's folder; `FLAT` links no OpenVR.
- `F4CF_WITH_IMGUI_UI` (`ON`): `OFF` drops the Dear ImGui UI layer and its vcpkg port.
- `F4CF_WITH_TRACY` (`ON`): adds the `Tracy` configuration, a Release build with the Tracy profiler client.
- `F4CF_BUILD_TESTS`: builds the unit tests in `tests/`, `ON` for a standalone build and `OFF` in a mod's.
- `COMMON_LIB_F4VR_PATH`: overrides the path to CommonLibF4VR.

## Usage

A mod starts from the bundled `mod-template/`, a complete F4SE plugin linked against this framework:

1. [Add the framework as a submodule](#add-to-your-mod) to your mod's repo.
2. Copy `mod-template/` into the repo's root.
3. Rename `MyMod`, `My Mod`, `my_mod` and `myMod` to your mod's names, in the files and in the file names.
4. Configure and build: `cmake --preset default`, then `cmake --build --preset release`.

The [Creating a new mod](docs/creating-a-new-mod.md) guide walks through each step and ends with a
running example mod that shows a notification on a button press. The template is a Fallout 4 VR mod; a mod for flat
Fallout 4 configures with `F4CF_RUNTIME` set to `FLAT`.

Your mod class derives from `ModBase` and overrides the lifecycle hooks:

```cpp
void onModLoaded();          // F4SE load phase — register Papyrus functions, install hooks
void onGameLoaded();         // once, when the game world finishes loading
void onGameSessionLoaded();  // on new game + each save load
void onGameSessionUnloading(); // optional: before each new game + save load
void onFrameUpdate();        // every frame while the player is initialized
```

## Modules

Each source subsystem has its own README with usage details and examples:

| Module                                       | Description                                                                               |
| -------------------------------------------- | ----------------------------------------------------------------------------------------- |
| [`src/`](src/README.md)                      | Source-tree overview: `ModBase`, logging, and how the subsystems fit together.            |
| [`core/config/`](src/core/config/README.md)            | `ConfigBase`: TOML load and save, hot-reload, session overrides, migration.               |
| [`core/common/`](src/core/common/README.md)            | Math (quaternions, matrices, transforms), shared utilities, `TomlEditor`.                 |
| [`core/game/`](src/core/game/README.md)                | Game state: nodes, menus, Scaleform, the console, Papyrus; VR's skeleton, wands and activation spheres; flat's game input. |
| [`vr/input/`](src/vr/input/README.md)                | VR controller input: OpenVR reads, bindings, haptics and input suppression.               |
| [`vr/vrui/`](src/vr/vrui/README.md)                | VR UI: panels, buttons, toggles, containers.                                              |
| [`core/imgui/`](src/core/imgui/README.md)              | Dear ImGui canvases: world-space quads in VR, standalone or inside a vrui layout, with the VR keyboard; panels on the screen on flat. |
| [`core/imgui/controls/`](src/core/imgui/controls/README.md) | A panel's controls in one themed look.                                               |
| [`core/render/`](src/core/render/README.md)            | Overlay rendering: in VR lines, fills, images and text over the view with scene-depth occlusion; on flat the game's UI pass. |
| [`vr/debug/`](src/vr/debug/README.md)              | In-world debug draw: wire primitives, HUD text, world labels, watch table.                |
| [`core/perf/`](src/core/perf/README.md)                | Hot-path CPU and GPU timing, read on demand; Tracy.                                       |
| [`core/devbench/`](src/core/devbench/README.md)        | Each mod's devbench tool, for agents and scripts driving the running game.                |
| [`core/modsconfig/`](src/core/modsconfig/README.md)    | The mod's Mods Config FO4 VR client: functions, states, live preview.                     |

Player-facing guides a mod links from its own docs: [controller bindings](docs/input-binding.md),
[activation spheres](docs/activation-spheres.md) and [debug settings](docs/debug-config.md). A mod's
unit tests: [docs/mod-tests.md](docs/mod-tests.md).

## Maintainers

[@ArthurHub](https://github.com/ArthurHub)

## Contributing

PRs accepted. For larger changes, please open an issue first to discuss what you would like to change.

Code style is enforced by clang-format (LLVM-based, 180-column, 4-space indent, CRLF). After cloning,
run `pre-commit install` once so the formatter runs on every commit. See [CLAUDE.md](CLAUDE.md) for
the full architecture and conventions.

## Acknowledgements

Modding is built on the community — this wouldn't exist without others' public code:

- Ryan-rsm-McKenzie, alandtse, and the other [CommonLib](https://github.com/alandtse/CommonLibVR/tree/vr) contributors.
- RollingRock, alandtse, shizof, and CylonSurfer for open-source mods like FRIK and VirtualHolsters to learn and adapt code from.

## License

[GPL-3.0-or-later](LICENSE) WITH [Modding Exception AND GPL-3.0 Linking Exception (with Corresponding Source)](EXCEPTIONS.md)
© 2025 Arthur T. Specifically, the Modded Code is Fallout 4 and Fallout 4 VR, and the Modding Libraries are
[F4SE and F4SEVR](https://f4se.silverlock.org/) and Windows. [CommonLibF4VR](https://github.com/ArthurHub/CommonLibF4VR)
is under the same terms since its 2.0.0.

The exceptions cover interoperation with the game, not mod code: a mod that links the framework forms a
combined work with it, so it must itself be licensed under the GPL-3.0-or-later (or a GPL-compatible
license), and its source released with its binaries. [`mod-template/`](mod-template/) ships under these
terms.

Every mod binary carries the framework's license notice with its version, and writes it to the debugger
output (DebugView) when F4SE loads the mod.
