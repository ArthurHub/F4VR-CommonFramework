# `core/devbench/` — devbench Integration

[devbench](https://github.com/ArthurHub/devbench) is a separate F4SE plugin that runs a local MCP +
REST server inside the game, so an AI agent or a script can inspect and drive it. Other plugins add
their own tools to it through a small C ABI. This folder is the framework's side of that ABI.

> Part of the [FO4 Common Framework](../../README.md) source tree.

## One tool per mod

`ModBase` registers one devbench tool for the mod once the game has loaded, named after
`Settings::name` in lowercase (`FRIK` → `frik`). A mod does nothing to get it; set
`Settings::devbenchTool = false` to opt out. When devbench isn't installed the mod logs one line
and carries on.

Everything the tool does is an **action**, chosen by its required `action` argument. There is no
default, so a call that names none is an error. Every framework mod has the same generic actions, and a subsystem of
the framework adds its own as it starts, listed with them:

| Action | Arguments | What it does |
|--------|-----------|--------------|
| `health` | — | Which mod and framework version this is, the tool's `contract` number, the devbench build, whether the tool is armed, whether a state snapshot exists and its `liveness`, whether this is a [Tracy](../perf/README.md#tracy) build and a Tracy viewer is connected (`tracy`: `built`, `connected`), why the mod's frame is stopped after the mod threw (`frameStopped`, null while it runs), and the actions. Answered without the game thread, so it replies while the game is stalled. |
| `state` | — | What the mod is doing as of its last frame: `liveness` plus the mod's own state (see below). Answered from a snapshot without the game thread; a call before the first one waits for it. |
| `config` | `key`, `section` | One config value as the mod sees it: the session override if one is set, otherwise the file's. In `config`, `set` and `clear`, `key` is a TOML dotted key, so `hand.x` is a value in a nested table. |
| `set` | `key`, `value`, `section` | Override one config value for the session, in the type the file has for the key (`ConfigBase::setConfigOverride`, as the owner `devbench`); the file is not written. A value that is not of the type is an error, and nothing is set. The reply has the value as it applies (`no` over a bool is `false`). |
| `clear` | `key`, `section`, or `all` | Drop one session override that `set` made, or all of them. An override of another owner stays. |
| `overrides` | — | The session overrides in effect, each with the owner that set it. |
| `perf` | `reset`, `format` | Time spent in every [perf site](../perf/README.md) in the mod since the last reset, as a tree per thread (see below). `reset: true` clears every site after reading it. `format`: `tree` (the default), `flat` (one map keyed by function and label) or `text` (the tree as an indented table in `text`, the quickest to read). Answered without the game thread, so reading never stalls a frame. |
| `input` | — | VR only, from the game's load. The controller input the mod suppresses or inverts now, which the game and other mods don't see as it is: each owner (a part of the mod that suppresses input, as `ImGuiPointer`) with its `left`/`right` `buttons`/`axes`/`invertedAxes`, and the `effective` union of all of them. Names are the input binding grammar's (`grip`, `trigger`, `menu`, `a`, `thumbstick`), and hands are physical. Only the mod's own: another mod's tool answers its. |
| `snapshot` | `path` | Saves the texture the mod's [ImGui canvases](../imgui/README.md#a-dedicated-panel) are drawn into as a PNG: a dedicated panel's own texture is that panel, the atlas the canvases share has each canvas in its place. The render thread copies it after the next frame that draws a canvas and reads it back once the GPU has made the copy, 1-3 frames later, so neither the game thread nor a frame waits. It fails after 3 seconds while no canvas is shown. `path` defaults to a new `snapshots\snapshot-<date>-<time>.png` in the mod's folder of `Mods_Config` (`config::modsConfigPath()`). The answer has `path`, `width`, `height` and `dedicated`. From the mod's first ImGui canvas on. |
| `keyboard` | `key` | VR only, once the ImGui layer is up (a canvas is drawn). The framework's [VR keyboard](../../../docs/tech/vr-keyboard.md): whether it is `open`, its `page` (`letters`, `symbols`, `accents`), `shift`, `caps`, the field's `text` and `cursor` as its line shows them, the `width` and `height` of its canvas, each hand on it (`primary`, `offhand`: `on`, `x`, `y`, `down`, the `key` it holds) and the `keys` of the page (`label`, `action`, `x`, `y`, `width`, `height`), places in its canvas's pixels from its top left. With `key`, it presses that key first, as a pull on it does: by its label as shown, or its action (`Backspace`, `Clear`, `Left`, `Right`, `Shift`, `Caps`, `Space`, `Enter`, `Done`). ImGui gets what it types from the next frame, one stroke a frame. |
| `theme` | `set`, `reset` | The [theme](../imgui/README.md#theme) the ImGui controls are drawn in, to tune a look live: `fields`, each field by its name, a color as `[r, g, b, a]` from 0 to 255 and a size as a number, and `overridden`, the names of the fields set here. `set` is an object of fields and values in those shapes, `{ "accent": [255, 180, 60, 255], "space2": 6 }`, set over the mod's theme; a name that is no field, a value of another shape, or a number out of its range (no size below 0, a control height or font size below 1, an opacity above 1) is an error, and nothing is set. They stay over each theme the mod sets until `reset: true`, which is done before `set`. The controls, ImGui's style and the keyboard follow from the next frame; a panel's edge and background as the mod gives the panel its style again; the pointer does not. From the mod's first ImGui canvas on. |
| `targets` | — | Where the [targets](../imgui/controls/README.md#targets) of the mod's ImGui panel were in its last frame, for a test that points the controllers at them: `targets`, each with its `kind` and `key`, `x`, `y`, `width` and `height`, the part of it shown, in the canvas's pixels from its top left, and `path` where it has one; and `scrolls`, each list drawn with its `area`, `y` (how far it is scrolled) and `max` (how far it can be). The controls record `button` (by its label), `option` (an option of the open list by its text, and its action entry) `search` (a search field, `Field` while it is not edited and `Clear` while it has a query), `crumb` (a title bar's crumb by its text), `titleButton` (a title bar's button by its name), `row` (a labelled control's row by its label) and `grip` (the grip of a bottom corner that resizes the canvas, `bottomRight` or `bottomLeft`, as the square a press takes it in), and the areas `list`, `tree` and `page` (a navigation pane's rows and the content's pane); a mod documents its own kinds. The first call starts the recording and answers `recording: false` with none; ask again after a frame. From the mod's first ImGui canvas on. |

`section` defaults to the mod's name, the section the mod template uses; a mod whose main section
is named differently says so with `devbench::setDefaultConfigSection`.

`perf` nests each site under the site it runs inside, and groups the outermost ones by thread,
the game thread (the one `ModBase::onFrameUpdateSafe` runs on) first:

```json
{ "windowMs": 30012.4, "frames": 2701, "reset": false,
  "frame": { "hz": 90, "budgetMs": 11.11, "fps": 90.0, "intervalMs": { "avg": 11.11, "p50": 11.11, "p95": 11.52, "p99": 13.87, "max": 48.21 },
    "compositorFrames": 2690, "gpuMs": { "p95": 10.41 }, "gameGpuMs": { "p95": 9.12 }, "compositorGpuMs": { "p95": 0.84 },
    "lateStartMs": { "p95": 0.12 }, "headroomMs": { "p50": 1.64 }, "reprojected": { "cpu": 41, "gpu": 12 }, "dropped": 3, "misPresented": 5 },
  "threads": [
  { "thread": "8412", "gameThread": true, "sites": [
    { "label": "ModBase::onFrameUpdateSafe", "key": "ModBase::onFrameUpdateSafe", "n": 2701, "p95Ms": 0.61, "selfAvgMs": 0.04, "callsPerFrame": 1,
      "children": [ { "label": "FRIK::onFrameUpdate", "children": [ { "label": "FRIK::onFrameUpdateInner", "children": [ { "label": "Skeleton::onFrameUpdate",
        "children": [ { "label": "arms", "key": "Skeleton::onFrameUpdate/arms", "children": [ { "label": "solveArms" } ] } ] } ] } ] } ] },
    { "label": "SmoothMovementVR::onFrameUpdate" } ] } ] }
```

- Every site has `n`, `totalMs`, `avgMs`, `p50Ms`, `p95Ms`, `p99Ms`, `minMs`, `maxMs`,
  `selfTotalMs`, `selfAvgMs` (its time minus the sites under it), `busyPct` (of the window),
  `callsPerFrame` (per call of the frame site; `frames` counts those) and `budgetPct` (its time
  per frame as a share of the frame budget, once the refresh rate is known). `multipleCallers:
  true` means it also runs under other sites and is shown under the first one seen.
- `frame` is the whole frame over the same window, which the sites read against:
  - `hz` and `budgetMs` (one frame at the headset's refresh rate), `fps`, and `intervalMs`, the
    time between game frames as `ModBase` sees them.
  - In VR, the compositor's timing of the same frames, read on the game thread about every half
    second: `gpuMs` (the whole GPU frame), `gameGpuMs` (the game's scene), `compositorGpuMs`,
    `lateStartMs` (how late the game asked for poses: the CPU-bound signal), `headroomMs` (time
    the compositor idled that the game could have used), `reprojected` frames by the reason the
    runtime gives, `cpu` or `gpu`, `dropped` and `misPresented`. `compositorFrames` counts them.
  - The sites time the CPU; this is where the whole frame's GPU time shows.
- `gpu`, once the mod has timed GPU work (the framework's overlay drawing does while something
  draws): the GPU sites, nested like a thread's sites, read back from timestamps 1-3 frames late
  ([perf README](../perf/README.md#gpu-time)). The text table lists them last, under `gpu`, and
  `flat` keys them with a `gpu:` prefix, since a GPU site can share its function and label with a
  CPU one.
- `key` is the site's name in the `flat` view: its function, plus the label for a block.
- A site that recorded nothing since the reset is left out, unless a site under it recorded.
- `windowMs` counts from the last reset; arming the tool is that reset, so without one it counts from
  when the game loaded.

`format: "text"` puts the same tree in `text` as a table, which is also what the `perf` debug dump
(`aDumpDataOnce`) writes to the log. An excerpt from FRIK, sites under a caller in the order
they run:

```
perf: 20.0s window, 1793 frames (89.6 fps), times in ms
frame: 90 Hz, budget 11.11 | interval p50 11.27 p95 11.80 p99 17.30 max 68.68
gpu:   p50 5.37 p95 5.64 p99 5.90 max 6.34 | game p95 5.37 | compositor p95 0.02
vr:    1761 frames | reprojected cpu 0, gpu 0 | dropped 0 | mispresented 8 | late start p95 1.34 | headroom p50 8.65
site                                                  n      avg      p50      p95      p99      max     self   /frame  %budget
game thread 46428
  ModBase::onFrameUpdateSafe                       1793    0.463    0.451    0.573    0.705    0.805    0.002     1.00      4.2
    VRControllersManager::update                   1793    0.016    0.005    0.084    0.088    0.107    0.002     1.00      0.1
      GetControllerStateWithPose                   3586    0.007    0.002    0.076    0.080    0.100    0.007     2.00      0.1
    FRIK::onFrameUpdate                            1793    0.443    0.434    0.541    0.672    0.765    0.001     1.00      4.0
      FRIK::onFrameUpdateInner                     1793    0.423    0.401    0.516    0.672    0.746    0.002     1.00      3.8
        Skeleton::onFrameUpdate                    1793    0.305    0.287    0.369    0.541    0.621    0.001     1.00      2.7
          arms                                     1793    0.241    0.225    0.303    0.483    0.556    0.001     1.00      2.2
            phaseAfterArmSolve                     1793    0.211    0.193    0.270    0.451    0.527    0.000     1.00      1.9
              AfterArmSolve:ROCK                   1793    0.211    0.193    0.270    0.451    0.527    0.207     1.00      1.9
        AfterWorldFinal:ROCK                       1793    0.072    0.072    0.080    0.104    0.199    0.072     1.00      0.6
```

```powershell
(irm http://127.0.0.1:8931/api/tool/frik -Method Post -ContentType application/json -Body '{"action":"perf","format":"text"}').text
```

A mod adds its own actions and the opening line of the tool's description (`mod-template/` sets the
description and a state provider in `onModLoaded`):

```cpp
#include "core/devbench/DevBench.h"

void MyMod::onModLoaded(const F4SE::LoadInterface*)
{
    // an agent picks the mod's tool by this line, so name the features someone would ask about
    devbench::setToolDescription("MyMod: swimming comfort for VR - reduced bob, auto-surface, stamina");
    devbench::addAction({
        .name = "surface",
        .description = "float the player to the surface now",
        .arguments = { { "speed", { { "type", "number" }, { "description", "surface: units per second, default 50" } } } },
        .handler = [](const nlohmann::json& args) -> nlohmann::json {
            startSurfacing(args.value("speed", 50.0f));
            return { { "surfacing", true } };
        },
    });
}
```

- **Threads.** Devbench calls the tool on its own listener thread. An action runs on the game
  thread by default: it is queued, run at the start of the next frame right before the mod's
  `onFrameUpdate`, and the caller waits up to 2 seconds for it. `RunOn::Listener` runs it at once
  instead, for answers that must work while the game is stalled, as `health`, `state` and `perf` do; such a
  handler may only read atomics and data that no longer changes. A mod without `setupMainGameLoop` has no frame to run
  the queue in, so its actions go through devbench's own main-thread queue. F4SE's task interface is the fallback
  on a devbench without that queue, and on Fallout 4 VR it runs them on worker threads, not the game thread.
- **Answers.** A handler returns a JSON object and gets `"ok": true` added; throwing turns the
  call into `{ "ok": false, "error": "<message>" }`, which carries no other keys.
- **Arming.** Anything that costs per-frame work waits for the tool to be armed
  (`devbench::isArmed()`): perf site recording, the per-frame state snapshot, and whatever the
  mod's state provider does with it, such as emitting an event when a value changes. It arms, for
  the rest of the session, as soon as something can read that: devbench is installed (the tool
  registers when the game loads), a [Tracy](../perf/README.md#tracy) viewer connects, or
  `perf_reset` in `aDumpDataOnce` starts a perf window. A game with none of them pays two
  relaxed loads a frame. Arming does not wait for a devbench client: the plugin can't tell whether
  one is attached, so a trace sees the mod's state events from the start.
- **Arguments.** All actions share one flat input schema, so start each argument's description
  with the actions that read it (`"surface: ..."`). An argument several actions declare, as a mod's
  own `value` beside the generic `set`'s, has their descriptions joined, and takes any type where
  their types differ. Declarations that differ in anything else, as an `enum`, keep the first and
  log a warning.
- **Adding late.** Actions and the description added before `onGameLoaded` returns go out in
  the first registration; a later change re-registers the tool.

### State

While the tool is armed, `ModBase` publishes a snapshot after every `onFrameUpdate`, including
the frames the mod's update returned early from, and `state` answers from the latest one without
waiting for the game thread. That is what keeps it answering while the game is stalled, and all
of its values come from the same frame.

Every snapshot carries the framework's `liveness`, which a reader checks first:

| Key | Meaning |
|-----|---------|
| `frame` | Snapshots published since the tool was armed. This tool's counter, not the engine's frame. |
| `ageMs` | How old the snapshot is. A growing `ageMs` means the game thread stopped publishing. |
| `publishedAtMs` | When it was published, on `steady_clock`, which every DLL in the game process shares, so snapshots of different mods line up. |

The mod adds its own state with a provider: a plain-values struct, filled on the game thread and
turned into JSON on devbench's thread.

```cpp
struct SwimState
{
    bool underwater = false;
    float depth = 0;
    std::uint32_t sessionGeneration = 0;
};

devbench::setStateProvider<SwimState>(
    "swim: underwater and depth in game units",
    [](SwimState& state) { state.underwater = isUnderwater(); state.depth = currentDepth(); state.sessionGeneration = g_generation; },
    [](const SwimState& state) -> nlohmann::json {
        return { { "swim", { { "underwater", state.underwater }, { "depth", state.depth } } },
            { "liveness", { { "sessionGeneration", state.sessionGeneration } } } };
    });
```

- The keys the JSON has become the top level of the `state` answer, beside `liveness`. The keys
  of its own `liveness` object are added to the framework's block, for whatever tells whether the
  state is current, such as a generation counter. They never replace the framework's keys.
- The struct must hold **plain values only**. A snapshot outlives its frame, and a node or form a
  pointer pointed to may be gone by the time a reader formats it.
- The description goes into the `state` action's description, so an agent knows what the keys mean.
- Capturing costs one allocation and a copy per frame, and only while the tool is armed.
- The capture is also the place to emit an event when a value changes: it runs every armed frame,
  so the event reaches a devbench trace or the Tracy timeline without any action called first.

### Events

`devbench::emit(topic, makePayload)` publishes an event through devbench: MCP clients get it as a
notification, REST clients poll `GET /api/events?since=N`, and devbench stamps each one with the
engine frame. The topic is prefixed with the tool's name, so `emit("skeleton.ready")` in FRIK is
published as `frik.skeleton.ready`.

```cpp
devbench::emit("skeleton.ready", [&] { return nlohmann::json{ { "generation", _skeletonGeneration } }; });
devbench::emit("modeEntered");   // no payload
```

The payload is a function, called only when the event can go somewhere: while devbench is absent,
and before the game has loaded, an emit is one atomic load and builds nothing.

- The framework publishes these for every mod:

  | Event | When | Payload |
  |-------|------|---------|
  | `sessionLoaded` | After each save load and new game, once the mod's own `onGameSessionLoaded` has run | — |
  | `config.reloaded` | The file watcher applied a config change from disk, or `ConfigBase::reload()` ran | `file`, `trigger` (`file` or `reload`) |
  | `config.override` | An owner set a session override of a key it did not override before, or cleared one, whoever the owner is: a devbench call, the mod, or another mod through the mod's API. A new value for a key the owner already overrides is not an event: a previewed value changes many times a second | `owner`, and `section`, `key`, `value` (the one it was first set with, `null` when cleared), or `all: true` |

  Which controller input a mod suppresses is no event, as the ImGui pointer takes and releases a
  wand's input each time its ray comes onto a panel or leaves it: the `input` action reads it.
- Events of every mod share one ring of 256 in devbench, so emit them when something changes
  (a skeleton rebuilt, a mode entered), never every frame.
- Any thread. Before the tool is registered, and when devbench is absent, it does nothing.
- In a [Tracy build](../perf/README.md#tracy), while a Tracy viewer is connected, every event is also
  a message on its timeline where it happened, as the topic without the tool's prefix and the
  payload, with or without devbench.

### Several mods at once

Each mod DLL links its own copy of the framework, so each has its own tool, queue and config, and
they can't see each other. What they share is devbench's list of tool names, where registering a
name that exists **silently replaces** the earlier tool. Deriving the name from `Settings::name`,
which is also the DLL's name, keeps them unique; the framework logs a warning when its
registration replaced something. The generic actions are identical in every mod, and `health`'s
`framework` and `contract` fields say which version of them a mod has.

Of `IDevBenchInterface001`, only `GetBuildNumber`, `RegisterTool` and `EmitEvent` are used, slots every
devbench has, so a mod works with any devbench version. A later slot would have to be gated on
`GetBuildNumber()` (see below). The main-thread service is looked up on its own, and an older devbench
without it has the actions of a mod with no frame hook run through F4SE's task interface.

## Vendored client API

| File | Contents |
|------|----------|
| [`DevBenchAPI.h`](DevBenchAPI.h) | The cross-plugin interface: `IDevBenchInterface001` (register tools, emit events), the handler types, `GetDevBenchInterface001()`, and the main-thread service `DevBenchMainThreadApi` with `GetDevBenchMainThread()`. |
| [`DevBenchAPI.cpp`](DevBenchAPI.cpp) | `GetDevBenchInterface001()` and `GetDevBenchMainThread()`: the F4SE messaging handshake, with a `GetProcAddress` fallback on `devbench.dll`. |
| [`DevBenchAPI.LICENSE.txt`](DevBenchAPI.LICENSE.txt) | MIT license for these two files only; devbench itself is GPL-3.0. |

They are devbench's `include/` files, copied byte for byte from devbench **1.22.0**
([ArthurHub/devbench](https://github.com/ArthurHub/devbench) `cdf903e`). They stay unmodified
so that an update is a plain copy that can be diffed against upstream:

- Don't edit or reformat them. `.pre-commit-config.yaml` excludes them from every hook for that reason.
- To update, copy all three files from devbench's `include/` over these and note the new version
  and commit here.

The ABI is append-only: a vtable slot added in a later devbench exists only on hosts at least that
new, so check `GetBuildNumber()` before calling one. Every slot says which build introduced it.
