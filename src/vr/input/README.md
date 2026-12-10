# `vr/input/` — VR Controller Framework

Namespace: `f4cf::input`

Debounced controller input over OpenVR, haptics, and a way to hide a button from the game while the
mod reads it. OpenVR is vcpkg's when installed, otherwise the vendored SDK in
[`external/openvr/`](../../../external/openvr/).

The bindings and their parser, and the haptic patterns, which a mod reads and edits as values on both
runtimes, are in [`core/input/`](../../core/input/): `InputBinding.h` (with `DISABLED_BINDING`),
`InputBindingParser.h` and `HapticPatterns.h`; and flat's key bindings, `KeyCombo.h` (Mods Config's `keyBinding`
text, `"Ctrl+45"`), which `game::GameInput::wasPressed(combo)` matches.

> Part of the [FO4 Common Framework](../../README.md) source tree.

## Components

| Class | Global | Purpose |
|-------|--------|---------|
| [`VRControllersManager`](VRControllersManager.h) | `input::controllers()` | Per-frame snapshot of both controllers: buttons, triggers, grip, thumbsticks, heading. |
| [`VRControllersSuppressor`](VRControllersSuppressor.h) | `input::suppressor()` | Hides physical buttons/axes from the game (and other mods) while your DLL still reads the raw press. |
| [`VRControllersHaptic`](VRControllersHaptic.h) | `input::haptics()` | Haptic feedback: sustained buzzes, a library of named patterns (double-click, ramps, heartbeat, ...), custom sequences. |

The framework drives all three each frame; a mod only calls the read, suppress and trigger methods.

## Hands & buttons

`Hand` is logical: `Primary` / `Offhand` map to the player's dominant / non-dominant hand and respect
left-handed mode automatically. `Right` / `Left` are physical. `Any` is either controller: a button query
of it (`isPressed`, `isPressHeldDown`, ...) is true on either hand, a suppression of it is on both, and an axis or
heading of it reads the right controller, as it has no one controller. Most methods also accept a raw
`vr::ETrackedControllerRole`. Buttons are OpenVR `vr::EVRButtonId`.

## Reading input

```cpp
#include "vr/input/VRControllersManager.h"
using namespace f4cf::input;

// In onFrameUpdate():
if (input::controllers().isPressed(Hand::Primary, vr::k_EButton_SteamVR_Trigger)) { /* just pressed */ }
if (input::controllers().isLongPressed(Hand::Offhand, vr::k_EButton_Grip)) { /* held past threshold */ }
if (input::controllers().isDoublePressed(Hand::Primary, vr::k_EButton_A)) { /* two taps */ }

vr::VRControllerAxis_t axis = input::controllers().getThumbstickValue(Hand::Primary); // .x / .y in [-1, 1]
float yaw = input::controllers().getControllerRelativeHeading(Hand::Primary);         // wand-directional movement
```

Press-state helpers (all debounced):

| Method | Fires when |
|--------|-----------|
| `isPressed` | the frame the button goes down |
| `isPressHeldDown(…, minHold)` | held this frame (optionally past a minimum duration) |
| `isReleased(…, maxHold)` / `isTap` | the frame it goes up (`isTap` = only if held briefly, < 0.3s) |
| `isLongPressed(…, duration)` | held past a threshold (fires once) |
| `isDoublePressed(…, maxInterval)` | second of two presses within the interval |
| `isTouching` | capacitive touch without a press |

Thumbstick/axis gestures: `isThumbstickPressed(hand, Direction)` and `getThumbstickPressedDirection`
(and `isAxisPressed` / `getAxisPressedDirection` for any axis) turn analog deflection into discrete
up/down/left/right steps, with a threshold and an auto-repeat that speeds up while the stick is held:

- a fresh push past `threshold` steps at once, whatever the cooldown, so quick flicks are never dropped;
- held, it repeats first after `max(cooldown, 0.35s)`, so a short flick is one step, then every `cooldown`,
  halved after 1s and quartered after 2.5s of holding. `accelerate = false` keeps it at `cooldown`;
- the hold ends when the stick falls below 0.7 × `threshold`, is pushed another way, or is not checked
  for 0.25s, and the next push is a fresh one;
- a push is read along its dominant component, the same for every caller.

The repeat is one per controller axis, shared by every caller of it ([`AxisRepeat`](AxisRepeat.h)): a
step a caller doesn't accept (it asks for `Up`, the stick is pushed right) is left for one that does, and
a step one caller takes starts the wait for all of them. A check reports at most one step, so a mod
updating less often than the fastest rate steps at its own rate.

**When another mod rewrites the controller state.** The poll goes through the shared `IVRSystem` vtable,
so a mod that rewrites the state for every reader (e.g. remapping the trigger from one hand to the other)
is invisible to your own read too. `input::controllers().setControllerStateAdjuster(fn)` runs `fn(role, state)` on
each physical controller's polled state, before press tracking, so you can restore the physical values
from that mod's own API. One adjuster at a time; pass an empty function to clear it.

## Config-driven bindings

When the *key binding itself* should be configurable (any hand, any button, any kind of press), don't
hard-code a specific `isPressed`/`isLongPressed`/… call. Describe the binding as data with
[`InputBinding`](../../core/input/InputBinding.h) and evaluate it with a single `input::controllers().check(binding)`.

```cpp
#include "vr/input/VRControllersManager.h"
using namespace f4cf::input;

InputBinding openMenu;
openMenu.hand = Hand::Offhand;
openMenu.type = ActivationType::LongPress;   // Press / Tap / HoldDown / Release / DoublePress / Touch / AxisDirection / Disabled
openMenu.button = vr::k_EButton_Grip;
openMenu.duration = 0.6f;                     // meaning depends on `type`; 0 = per-type default
openMenu.modifier = InputModifier{ vr::k_EButton_SteamVR_Trigger };       // optional chord on the same hand
// openMenu.modifier = InputModifier{ vr::k_EButton_Grip, Hand::Offhand }; // ...or pin it to a specific hand

// In onFrameUpdate():
if (input::controllers().check(openMenu)) { /* binding triggered */ }
```

`check()` dispatches by `type` to the matching read method above; for `AxisDirection` it uses the
`axis` + `direction` + `threshold` + `cooldown` + `accelerate` fields instead of `button`. A `direction` of
`Direction::Any`, `UpDown` or `RightLeft` accepts a push either way it names (and draws its prompt as the
stick moved, not pushed); the getters that report a pushed direction only ever return the four single ones.
The optional `modifier` must be held down for the binding to fire, on the binding's own hand by default, or
on the `InputModifier::hand` given.

A binding of `Hand::Any` fires on either hand: `check(binding)` checks it on both, with a modifier of no hand
on the hand that fires. For an input of the hand that does something, as the hand that points at a UI, ask
`check(binding, hand)`: whether it fires on that hand, which a binding of the other controller never does.

```cpp
// Back: a tap of the grip of whichever hand points at the menu
InputBinding back{ .hand = Hand::Any, .type = ActivationType::Tap, .button = vr::k_EButton_Grip };
if (pointingHand && input::controllers().check(back, *pointingHand)) { /* back */ }
```

A config has a binding as an inline table, `{ hand = "offhand", type = "longpress", button = "grip" }`,
which [`InputBindingParser.h`](../../core/input/InputBindingParser.h) reads into an `InputBinding` with
`parseInputBindingTable`, case-insensitive, and writes back with `inputBindingTomlText` (for a UI that
rebinds, to save with `saveConfigValue`). Its word helpers `parseHand` / `parseActivationType` /
`parseButton` / `parseAxis` / `parseDirection` are also exposed, and `handName` / `activationTypeName` /
`buttonName` / `axisName` / `directionName` / `buttonNames(mask)` go the other way, to the config's words,
for logs and messages that should read like the config. If your config derives from
`ConfigBase`, prefer its `getInputBindingValue(config, section, key, default)` helper — it reads the key,
falls back to your default, and logs a warning that names the wrong word on a malformed value (same pattern as
`getTransformValue` / `getHandPoseValue`):

```cpp
// In your Config's loadConfigInternal(const toml::table& config):
openMenuBinding = getInputBindingValue(config, "Controls", "kOpenMenu",
    InputBinding{ Hand::Offhand, ActivationType::LongPress, vr::k_EButton_Grip });
```

Keys: `hand`, `type`, and `button` for a button type or `direction` (and an optional `axis`, the thumbstick
when left out) for `type = "axis"`, with an optional `duration` / `threshold`, `suppress` and
`modifier = { button = .., hand = .. }`. Examples: `{ hand = "primary", type = "press", button = "trigger" }`,
`{ hand = "primary", type = "axis", direction = "up" }`, `{ hand = "right", type = "axis", axis = "trigger",
direction = "up", threshold = 0.7 }`. See the [input-binding guide](../../../docs/input-binding.md#the-binding)
for every key and word. The text form `parseInputBinding` reads, `"offhand longpress grip 0.6 +trigger"`, is
the one of a mod's INI config, which the INI import moves to the table.

To **disable** a binding, set it to `{ type = "none" }` — it reads as a `Disabled` binding whose `check()`
always returns `false`, so the input never fires (no warning is logged). Note the difference from a *missing*
key: an absent key falls back to the code default, while `none` is an explicit "off".

To **show** a binding in your UI, do not spell the button out in a string literal — it goes stale as
soon as someone edits the config. `vrui::appendBindingPrompt(spans, binding)`
([`BindingPrompt.h`](../vrui/BindingPrompt.h)) turns an `InputBinding` into a text-panel span with
the controller icon it actually resolves to, falling back to words for the system button, which has none.

## Haptic feedback

`input::haptics()` plays a buzz or a shaped pattern on either controller, so different operations feel
different. The pattern library is loosely modeled on the Apple Watch's.

```cpp
#include "vr/input/VRControllersHaptic.h"
using namespace f4cf::input;

// Simple: constant intensity (0..1) sustained for a duration.
input::haptics().trigger(Hand::Primary, 0.1f /*sec*/, 0.3f /*intensity*/);

// Named pattern from the library; optional scale softens/strengthens the whole pattern.
input::haptics().trigger(Hand::Primary, HapticPattern::Success);
input::haptics().trigger(Hand::Offhand, HapticPattern::Tick, 0.6f);

// Custom pattern: keyframed segments { duration sec, start intensity, end intensity }.
// Intensity is lerped across each segment; zero-intensity segments are silent gaps.
constexpr HapticSegment chargeUp[] = { { 0.4f, 0.1f, 1.0f }, { 0.1f, 0.0f, 0.0f }, { 0.05f, 1.0f, 1.0f } };
input::haptics().trigger(Hand::Primary, chargeUp);

input::haptics().stop(Hand::Primary);   // cut playback; stopAll() for both hands
input::haptics().isPlaying(Hand::Primary);
```

Patterns: `Tick` / `Click` / `DoubleClick` / `TripleClick` (taps), `Success` / `Warning` / `Error` /
`Notification` (outcome signals), `Start` / `Stop` / `RampUp` / `RampDown` (continuous-operation
shaping), `Heartbeat1` / `Heartbeat2` / `Heartbeat3`, `Buzz` / `MidBuzz` / `LongBuzz`. See
[`HapticPatterns.h`](../../core/input/HapticPatterns.h) for
the intended use of each; `getHapticPattern(p)` exposes a pattern's keyframes if you
want to tweak one.

A new trigger on a hand replaces whatever was playing on it. Main thread only.

> Why patterns need a per-frame engine: the only haptic API the game's legacy `IVRSystem` exposes is
> `TriggerHapticPulse(device, axis, microseconds)` — a one-shot pulse capped at ~4ms with a 5ms
> re-trigger lockout. The microseconds argument is effectively *intensity* (duty cycle within a
> frame), not duration. `input::haptics()` synthesizes duration, ramps, and multi-tap patterns by re-firing
> a pulse every frame at the pattern's current intensity, scaled to the measured frame delta so an
> intensity feels the same at 70, 90, or 120fps.

## Suppressing input

`VRControllersSuppressor` hooks `IVRSystem::GetControllerState[WithPose]` (vtable slots 34/35). The
game and other mods see the filtered state; your DLL keeps reading the real hardware because
`VRControllersManager` wraps its own poll in a `SelfControllerReadScope` (a thread-local marker the
hook recognizes) — so you can detect a press and decide, per frame, whether to swallow it. The marker
is used instead of a return-address/caller-module check because that breaks when another mod hooks the
same vtable slots outside yours: every call then reaches your hook through the other mod's trampoline,
so the return address always points at *it*, not you.

It is **owner-keyed**: every call carries a `std::string_view key`. A key only undoes its own
suppression, and the effective mask is the *union* of all owners, so independent subsystems never
fight over a button.

```cpp
#include "vr/input/VRControllersSuppressor.h"
using namespace f4cf::input;

// Claim the primary trigger for your mod (game stops seeing it; you still do):
input::suppressor().suppress("MyMod", Hand::Primary, vr::k_EButton_SteamVR_Trigger);

// ... later, give it back:
input::suppressor().release("MyMod", Hand::Primary, vr::k_EButton_SteamVR_Trigger);
// or drop everything this owner suppressed:
input::suppressor().release("MyMod");
```

Convenience: `suppressAll` / `setAllSuppressed` / `setAllAxesSuppressed` (per-hand and both-hands),
`isSuppressed(hand, button)` (aggregate) vs `isSuppressedBy(key, …)`, and `reset()` to wipe every
owner (used by the framework on save reload).

The same hook can also **invert** an axis: `setAxisInverted(key, hand, axis, true)` makes the game read
its `.x` and `.y` negated, owner-keyed like suppression (`release(key)` and `reset()` drop it too).
Inverted by several owners is inverted once, and a suppressed axis stays zero.
[`game::WandMovement`](../game/WandMovement.h) uses it on the offhand stick.

### Rules — read before using

- **Main thread only** for `suppress` / `release` / `reset`. The hook runs on the OpenVR polling
  thread and reads only the atomic per-hand mask; all owner bookkeeping is main-thread.
- **Never call F4SE / FO4-CommonLib from the hook.** Decide on the main thread, flip a key.
- Suppression is **persistent** until released — it does not auto-clear per frame.
- Analog-backed buttons (trigger / grip / thumbstick-click) auto-suppress their backing `rAxis` too,
  so the game can't re-derive the press.

Deep dive: `knowledge-base/commonframework_vr_input_suppression.md` in the modding reference library.
