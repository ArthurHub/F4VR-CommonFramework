# Creating a new mod

From an empty folder to a Fallout 4 VR F4SE plugin built on the framework, in about 15 minutes. You copy
[`mod-template/`](../mod-template/), rename it, and add a feature. The example mod, **HelloVR**, shows a
notification when you pull the trigger, with its text in a config file that reloads while the game runs.

## Prerequisites

- **`VCPKG_ROOT`** set to a [vcpkg](https://github.com/microsoft/vcpkg) checkout.
- **Visual Studio 2022 (v143) or 2026 (v145)**, x64, with the *Desktop development with C++* workload.
- **CMake 4.2+** and **Git**.
- **Fallout 4 VR** with [F4SEVR](https://f4se.silverlock.org/). Launch it once through
  `f4sevr_loader.exe` to check it works: if F4SE doesn't load, no plugin will.

The install commands are in the [README](../README.md#prerequisites).

## 1. Create the repo

```sh
git init HelloVR
cd HelloVR
mkdir external
git submodule add https://github.com/ArthurHub/F4VR-CommonFramework.git external/F4VR-CommonFramework
git submodule update --init --recursive
```

`--recursive` matters: the framework has submodules of its own (CommonLibF4VR). The submodule pins the
framework version your mod builds against. To use a checkout elsewhere instead, set
`F4VR_COMMON_FRAMEWORK_PATH` in step 4.

## 2. Copy the template

```sh
cp -r external/F4VR-CommonFramework/mod-template/. .
mv src/PCH.h.template src/PCH.h
mv CMakeUserPresets.json.template CMakeUserPresets.json
python -m pip install pre-commit
pre-commit install
```

You now have a complete mod that builds. It came with:

- **`src/`:** the mod class and its F4SE entry points (`MyMod.h/.cpp`), its config (`Config.h/.cpp`), the
  precompiled header. The mod drives one gesture: reach the offhand to your face and tap or hold the
  trigger, and a notification says which. Its [devbench tool](../src/core/devbench/README.md) has a description
  to fill in, and its `state` has the gesture.
- **`data/config/MyMod.toml`:** the shipped config, also embedded in the DLL as the default, with the
  gesture's section, `[MyMod_HeadActivation]`.
- **`data/mod/`:** a game `Data` tree shipped beside the DLL, with the framework's meshes and textures, and
  `ModsConfigFO4\Config\MyMod\spec.json`, the mod's page in [Mods Config FO4 VR](../src/core/modsconfig/README.md).
- **`data/resources/`:** the reference sheet of the framework's UI look, not shipped.
- **`CMakeLists.txt`:** `NAME`, `FRIENDLY_NAME` and `VERSION` at the top. The version flows into the DLL
  and the package name, so bump it there and nowhere else.
- **`CMakeUserPresets.json`:** your machine's paths, git-ignored.
- **Code style and CI:** `.pre-commit-config.yaml` runs clang-format for C++, Prettier for JSON outside
  `data/config/`, basic checks, and the [config spec checker](../tools/config-spec-check/README.md), which reads
  `spec.json` as Mods Config FO4 VR does against `data/config/MyMod.toml`, on each commit. `.github/workflows/` runs
  them on GitHub and commits the fixes, and builds and tests Release and checks the config spec, on each push and pull
  request to `main`. A rename of the mod renames the paths of the checker's hook and of its build step too.
- **`CLAUDE.md`:** guidance for Claude Code. Fill in its TODOs as the mod grows, or delete it.
- **`LICENSE` and `EXCEPTIONS.md`:** GPL-3.0-or-later with the Modding Exception, the framework's terms. The
  framework and CommonLibF4VR are linked into the DLL, so the mod stays GPL-compatible and releases its
  source with its binaries ([License](../README.md#license)). Keep both files.

## 3. Rename `MyMod`

Find and replace across the tree, case-sensitive:

| Find     | Replace    | What it is                                         |
| -------- | ---------- | -------------------------------------------------- |
| `MyMod`  | `HelloVR`  | The code name and the DLL's: no spaces             |
| `My Mod` | `Hello VR` | The display name                                   |
| `my_mod` | `hello_vr` | The C++ namespace, which a search for `MyMod` misses |
| `myMod`  | `helloVR`  | The global, `g_myMod`                              |

Then rename the files and asset folders that carry the name:

```sh
mv src/MyMod.h src/HelloVR.h
mv src/MyMod.cpp src/HelloVR.cpp
mv data/config/MyMod.toml data/config/HelloVR.toml
mv data/mod/Meshes/MyMod data/mod/Meshes/HelloVR
mv data/mod/Textures/MyMod data/mod/Textures/HelloVR
mv data/mod/ModsConfigFO4/Config/MyMod data/mod/ModsConfigFO4/Config/HelloVR
```

> **The config section is the CMake `NAME`.** `NAME` is both the config file's name and its default
> section, so `[HelloVR]` in the config has to match it exactly, or the mod finds no settings.

### The assets

- **`f4cf\`, the framework's assets:** the activation-sphere mesh and textures, their icons, the binding
  prompts' controller icons, and shared VR UI button icons. Nothing in them names the mod, so renaming
  the folders is enough. Ship them as they came, and copy them again from `mod-template/` when you update
  the framework. Your own assets go beside them, as `Textures\HelloVR\vrui\`. A VR UI button draws its
  face from text and a `.dds` at runtime ([vrui assets](../src/vr/vrui/README.md#assets)).

## 4. Point the build at the game

In `CMakeUserPresets.json`, delete the comment block at the top (JSON has no comments), then set where
each build copies the DLL and `data/mod/`: your MO2 mod folder or the game's `Data` folder.

```json
"cacheVariables": {
  "POST_BUILD_COPY_PLUGIN": true,
  "COPY_PLUGIN_CONFIGURATIONS": "all",
  "COPY_PLUGIN_BASE_PATH": "C:/Path/To/MO2/mods/HelloVR",
  "F4VR_COMMON_FRAMEWORK_PATH": ""
}
```

- **`COPY_PLUGIN_BASE_PATH`:** the DLL and its `.pdb` go to `<path>/F4SE/Plugins/`, and `data/mod/`'s
  content to `<path>/`, its changed files on every build. Several paths are separated by `;`. Use forward slashes: a backslash is an escape in JSON.
- **`COPY_PLUGIN_CONFIGURATIONS`:** `all`, or the configurations to copy on, as `"Release;Tracy"`.
- **`F4VR_COMMON_FRAMEWORK_PATH`:** empty uses the submodule.

## 5. Build

```sh
cmake --preset custom
cmake --build --preset custom-debug
```

The first configure is slow, as vcpkg builds the dependencies once. The solution is
`build/HelloVR.slnx`, if you'd rather build and debug in Visual Studio.

- **`custom-release`:** a Release build.
- **`custom-package`:** a Release build, packaged into a versioned `.7z` in `build/package/`: the DLL and
  `data/mod/`, ready for a mod manager. That archive is your Nexus upload.
- **`custom-tracy`:** a Release build the [Tracy](https://github.com/wolfpld/tracy) profiler connects to
  ([perf README](../src/core/perf/README.md#tracy)).
- **Visual Studio 2022:** the presets default to 2026. Make `custom` inherit
  `["cmake-dev", "vcpkg", "windows", "vs2022"]` instead of `default`.
- **Unit tests:** `ctest --test-dir build -C Debug` runs the template's two example tests, one of which checks
  that the shipped config loads. Your own go beside them ([unit tests in a mod](mod-tests.md)).

The mod now loads, and does nothing.

## 6. Add the feature

In `src/HelloVR.cpp`, add the include, a log line in `onGameLoaded`, and a trigger check at the end of
`onFrameUpdate`:

```cpp
#include "vr/input/VRControllersManager.h"

// ... the F4SE entry points stay as they are ...

namespace hello_vr
{
    void HelloVR::onGameLoaded()
    {
        logger::info("HelloVR loaded - pull the trigger to say hi");
    }

    void HelloVR::onFrameUpdate()
    {
        // ... the player check and the head gesture stay as they are ...

        if (input::controllers().isPressed(input::Hand::Primary, vr::k_EButton_SteamVR_Trigger)) {
            game::showNotification("Hello from HelloVR!");
            logger::info("trigger pressed - greeting shown");
        }
    }
}
```

- **`input::controllers().isPressed`** is true only on the frame the button goes down, not while it is held.
- **`Hand::Primary`** is the weapon hand, and follows left-handed mode.
- **`showNotification`** is the corner message; `showMessagebox` is a modal box.
- **`logger::sampleInfo(3000, ...)`** logs at most once every 3 s, and says how many it dropped; `sampleWarn` and
  the others at their level.
- **The head gesture** is a [`WandActivationSphere`](../src/core/game/README.md#activation-spheres) read from the
  config's `[HelloVR_HeadActivation]`: it takes the offhand trigger from the game only while that hand is at your face.

The trigger also fires your weapon, which is fine for a test. To take a button from the game, see
[suppressing the game input](input-binding.md#suppressing-the-game-input).

The other hooks: `onModLoaded` runs at F4SE load (Papyrus functions, hooks), `onGameLoaded` once, and
`onGameSessionLoaded` on each new game and save load. `onGameSessionUnloading`, before each new game and save load, is
optional. An exception from any of them, or from `onFrameUpdate`, stops the mod's frame until the next session and is in
the log with its stack trace; the game runs on.

## 7. Add a config value

**Declare it** in `src/Config.h`, beside `myConfigValue`:

```cpp
std::string greeting = "Hello from HelloVR!";
```

**Read it** in `Config::loadConfigInternal` in `src/Config.cpp`. `value_or` gives the default for a key
that is missing or of another type:

```cpp
greeting = config[DEFAULT_SECTION]["sGreeting"].value_or(std::string("Hello from HelloVR!"));
```

**Use it** in `HelloVR.cpp`: `game::showNotification(g_config.greeting);`

**Ship it** in `data/config/HelloVR.toml`:

```toml
[HelloVR]
sGreeting = "Hello from HelloVR!"
```

Rebuild, start the game, and edit the live config while it runs:
`Documents\My Games\Fallout4VR\Mods_Config\HelloVR\HelloVR.toml`, created from the embedded default on
the first run. Save it, pull the trigger, and the new text shows. `loadConfigInternal()` runs again on
each save, at the start of the next frame, and only reads values. Every way to read a value, and what
runs after a load: [config README](../src/core/config/README.md).

**Show it in the menu**, for players with Mods Config FO4 VR: add a row to the General page's `content` in
`data/mod/ModsConfigFO4/Config/HelloVR/spec.json`, where a change applies at once, as a file edit does:

```json
{
  "type": "textinput",
  "valueType": "string",
  "text": "Greeting",
  "help": "The text shown when you pull the trigger.",
  "default": "Hello from HelloVR!",
  "storage": { "path": ["HelloVR", "sGreeting"] }
}
```

Every row type is in [the config spec guide](https://github.com/ArthurHub/F4VR-Mods-Config/blob/main/docs/for-mod-authors/README.md).

To make the button configurable too, read an `InputBinding` with `getInputBindingValue` and check it with
`input::controllers().check(binding)`. Players then rebind it in the config:
`kGreetButton = { hand = "offhand", type = "longpress", button = "b" }`
([bindings](input-binding.md), [`vr/input/`](../src/vr/input/README.md#config-driven-bindings)).

## 8. Test in game

With `COPY_PLUGIN_BASE_PATH` set, the DLL and `data/mod/` are in place after each build. Otherwise copy
`HelloVR.dll` (and `HelloVR.pdb`, for crash symbols) to `Data/F4SE/Plugins/`, and `data/mod/` beside
it as a `Data` tree: without the `f4cf\` assets, activation spheres, their icons and binding prompts
draw nothing.

The log is `Documents\My Games\Fallout4VR\F4SE\HelloVR.log`. It has your `HelloVR loaded` line, then
`trigger pressed` each time you pull it. For more detail, set `iLogLevel = 1` under `[Debug]`
([debug settings](debug-config.md)).

## Troubleshooting

| Symptom                                    | Fix                                                                                          |
| ------------------------------------------ | -------------------------------------------------------------------------------------------- |
| CMake: `F4VR-CommonFramework path not found` | `git submodule update --init --recursive`                                                  |
| CMake: `VCPKG_ROOT` not set                | Set it to your vcpkg checkout, then open a new terminal                                      |
| CMake: can't parse `CMakeUserPresets.json` | Delete the comment block at its top                                                          |
| vcpkg fails to build CommonLibF4VR         | Keep `vcpkg.json`'s `builtin-baseline`, the one the framework is tested against              |
| The DLL never loads                        | Launch through `f4sevr_loader.exe`, and check the DLL is in `Data/F4SE/Plugins/`             |
| It loads, but no notification              | Load a save fully, and pull the trigger of your weapon hand                                  |
| Config edits don't apply                   | Edit the live file under `Documents\My Games\...\Mods_Config\HelloVR\`, not `data/config/`   |

## Where to go next

- **[`src/README.md`](../src/README.md):** how the subsystems fit, and `ModBase::Settings`.
- **[Unit tests in a mod](mod-tests.md):** testing the mod's logic with no game, and the tests' tree in VS Code.
- **[Making a mod translatable](translations.md):** optional: the mod's texts by key, translated by files it ships.
- **[Controller bindings](input-binding.md)** and **[activation spheres](activation-spheres.md):**
  rebindable inputs and reach-into-a-zone gestures, as players see them.
- **[`vr/input/`](../src/vr/input/README.md):** controller input, haptics, and taking buttons from the game.
- **[`core/game/`](../src/core/game/README.md):** nodes, skeleton, weapon and menu state, the HUD, activation spheres,
  and [Papyrus](../src/core/game/README.md#papyrus): natives a script calls, and calling scripts.
- **[`vr/vrui/`](../src/vr/vrui/README.md):** in-world VR UI: panels and buttons drawn from text and images.
- **[`core/imgui/`](../src/core/imgui/README.md):** Dear ImGui on a world-space quad, and its
  [controls](../src/core/imgui/controls/README.md) in one themed look.
- **[`core/render/`](../src/core/render/README.md):** your own lines, images and text over the VR view.
- **[`core/modsconfig/`](../src/core/modsconfig/README.md):** the mod's page in Mods Config FO4 VR.
- **[`core/devbench/`](../src/core/devbench/README.md):** actions an agent calls in the running game.
- **[`vr/debug/`](../src/vr/debug/README.md)** and **[`core/perf/`](../src/core/perf/README.md):** debug draw, and timing.
