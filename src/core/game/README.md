# `core/game/` — game utilities

Namespace: `f4cf::game`

The framework's game-facing conveniences: player, weapon and menu state, the VR player nodes, Scaleform,
activation spheres and player turning. The engine facts they stand on, the game's functions, settings, scene
graph helpers and every address, are in [FO4-CommonLib](../../../external/FO4-CommonLib/README.md#what-works-on-vr)
([where each old name went](../../../docs/tech/f4vr-to-commonlib-migration.md)). Each header's doc comments are the
detail; this page is the map and the traps.

VR's own files are in [`vr/game/`](../../vr/game/) and flat's in [`flat/game/`](../../flat/game/); the table below
names each one's runtime.

> Part of the [FO4 Common Framework](../../README.md) source tree.

## Files

| File | What it has |
|------|-------------|
| [`GameUtils.h`](GameUtils.h) | The workhorse. Load a `.nif` as a UI node (`getClonedNiNodeForNifFile`). Player and weapon: `isWeaponDrawn`, `isInPowerArmor`, `getEquippedWeaponName`, `isMovementSafe`... Other actors: `startCombat`, by one of three engine entry points. Settings: `getIniSetting`. UI: `showNotification`, `showMessagebox`, `isGameMenuTakingInput`. Papyrus: `callPapyrusGlobalFunction`, `callPapyrusMethod`, `callPapyrusScriptMethod` ([Papyrus](#papyrus)). |
| [`EquippedWeaponHandler.h`](../../vr/game/EquippedWeaponHandler.h) | Detects a change of the equipped weapon or of power armor: `detectChange()` each frame, then read `weaponName()`, `weaponNameExtended()` (a "Rifle" suffix for a weapon that is both), `isMelee()`... Also the throwable, which exists only mid-throw (`detectThrowableChange()`). Detection only: the caller decides what a change does. |
| [`PlayerNodes.h`](PlayerNodes.h) | The player and its nodes on both runtimes: `isPlayerLoaded()`, `getPlayer()`, `getRootNode()`, `getFirstPersonSkeleton()`, `getWeaponNode()`... Those that read the player's 3D without a check are for while `isPlayerLoaded()`. |
| [`VRPlayerNodes.h`](../../vr/game/VRPlayerNodes.h) | VR only. `getVRPlayerNodes()`, CommonLibF4's `RE::VRPlayerNodes` (wands, HMD, Pip-Boy, scope...), and accessors such as `getPrimaryWandNode()`. |
| [`Hands.h`](../../vr/game/Hands.h) | VR only. `isPrimaryHand(hand)` by the player's handedness, and `setWandsVisibility`. |
| [`Skelly.h`](../../vr/game/Skelly.h) | `Skelly`: a bone's world transform by name, from the player's `RE::BSFlattenedBoneTree`, and a hand's index fingertip. The bone names are `RE::SkeletonBones`. |
| [`PlayerRotation.h`](../../vr/game/PlayerRotation.h) | Turns the player the way their comfort settings say, also where the game won't (dialogue, menus): `turnByThumbstick(axisX)` each frame, or `snapTurn` / `smoothTurn`. It rotates the VR room, not the actor ([design](../../../docs/tech/vr-player-rotation.md)). |
| [`ActivationSphereConfig.h`](ActivationSphereConfig.h) | An activation sphere's config section as values (`WandActivationConfig`, its visibility, orientation and icons), on both runtimes. |
| [`WandActivationSphere.h`](../../vr/game/WandActivationSphere.h) | VR only. A gesture zone around a node. See [Activation spheres](#activation-spheres). |
| [`SphereStyle.h`](SphereStyle.h) | How a sphere visual looks (activation spheres, the vrui fingertip marker): a mesh, and the color, glow, falloff and texture set on its shader at runtime. The presets (`findSphereStylePreset`). |
| [`EffectShaderMaterials.h`](EffectShaderMaterials.h) | Live values on a cloned mesh's effect shaders (glows, beams, spheres): `makeEffectShaderMaterialsPrivate` on a fresh clone, before it is attached, then `forEachEffectShaderMaterial` to tint or fade it in place. |
| [`GameThread.h`](GameThread.h) | `runOnGameThread(task)`: work from any thread, run on the game thread at the start of the mod's next frame ([Game thread](#game-thread)). Plain std. |
| [`CoSave.h`](CoSave.h) | The mod's records in F4SE's co-save, which `ModBase` hands to `onCoSaveWrite` and `onCoSaveRead`: `CoSaveWriter` (`write`, `writeText`, `writeValue`), `CoSaveReader` (`next`, `resolveFormID`), `coSaveTag` ([Co-save](#co-save)). |
| [`Console.h`](Console.h) | The game console: `startCapture()` copies every line it prints from then on, and the lines waiting in its buffer, into `lines()` (`ConsoleLines`: numbered in order, the last 4000, `since(n)` for those after a number); `executeCommand(command)` gives a command to the game as typed, which runs it on a later frame ([Console](#console)). |
| [`GameMenusHandler.h`](GameMenusHandler.h) | Menu open and close events, and `isVatsActive`, `isInScopeMenu`, `isFavoritesMenuOpen`. |
| [`GameInput.h`](../../flat/game/GameInput.h) | Flat only. `GameInput::get().wasPressed(code)`: a key, mouse or gamepad button pressed in the game's input queue since the frame before, by F4SE's code (a key's virtual-key code, the mouse from 256, the wheel 264 and 265, a gamepad button from 266 to 281 in F4SE's order), read before anything stops it, so a mod's key is seen while an ImGui canvas takes the input. `pressedKeys()`: each press of the frame with the Shift, Ctrl and Alt held as it went down (`MODIFIER_SHIFT` 1, `MODIFIER_CONTROL` 2, `MODIFIER_ALT` 4, MCM's bits), for a key the player binds. `isHeld(code)` is whether a key or button is down now, for a chord of a gamepad's buttons. `wasPressed(combo)` is an `input::KeyCombo` pressed, its key with exactly its modifiers and its held codes held: a key a mod reads from its config with `getKeyComboValue`, `"Ctrl+45"`. A stick's push is not a button: `thumbstick(left)` is where the left or right stick is pushed now. |
| [`HiddenMenu.h`](../../flat/game/HiddenMenu.h) | Flat only. A menu of the framework's own with the game's `CursorMenu.swf` loaded and never shown, taking no button event: the base of the draw host's menu and the ImGui input menu. A subclass can load another menu's movie by its name with the game's `LoadMovie` instead, so F4SE's plugins' Scaleform callbacks run on it, as MCM adds `root.mcm` to a hidden `MainMenu.swf`. |
| [`PauseMenuEntry.h`](PauseMenuEntry.h) | The mod's entry in the pause menu's Settings, after the game's categories: `PauseMenuEntry::get().add(text, onPress)` once the UI is there (`onGameLoaded`), and a press calls `onPress` on the game thread at the start of the next frame. It is put in while missing and never moved, beside MCM's, DearModdingUI's and other framework mods' entries; its `index` is from the mod's name. |
| [`GameTranslations.h`](GameTranslations.h) | `loadGameTranslations()`: a copy of the game's translation table as a [`common::Translations`](../common/Translations.h), the game's texts and every enabled plugin's translation file in the game's language, which its menus translate a `$` token with. Taken in the first `onFrameUpdate` after `onGameLoaded`, not in it: a mod without a plugin can add its own translation file on F4SE's kGameLoaded, which reaches the plugins in their load order. `gameLanguage()`: the game's `sLanguage` in lower case, for a mod's [`common::Texts`](../common/README.md#a-mods-texts). |
| [`ScaleformUtils.h`](ScaleformUtils.h) | GFx menus and the HUD: read values, show and hide, drive list menus, dispatch events, add a native function as an AS3 event listener (`addScaleformEventListener`), and find an entry of a list by its `index` and splice one in (`findScaleformListEntry`, `spliceScaleformListEntry`), as a row added to the pause menu. |
| [`ThumbstickControls.h`](../../vr/game/ThumbstickControls.h) | Turns the player's thumbstick movement off and on, through the controls' deadzone settings. |
| [`WandMovement.h`](../../vr/game/WandMovement.h) | Controller-direction movement with the offhand controller held reversed: `alignTo(key, worldForward)` each frame inverts the offhand stick the game reads while the controller points more than 90° away from that forward. A call lasts through the next frame, so stopping the calls ends it. |
| [`PapyrusGatewayBase.h`](PapyrusGatewayBase.h) | Calls Papyrus from C++, through a script that registers itself ([Papyrus](#papyrus)). |
| [`DebugDump.h`](DebugDump.h), [`DebugInventory.h`](DebugInventory.h) | `aDumpDataOnce` and `aAddItemsOnce` ([debug settings](../../../docs/debug-config.md)). `DebugInventory` also has a typed API (`ItemFilter` with a code `predicate`, `iterateObjects`). |

## Traps

- **Update after a move.** After moving or re-parenting nodes, call `RE::NiNodeUtils::UpdateWorldDataDown` /
  `UpdateTransformFromParent`, or the engine keeps the old world transforms: "the node moved, but nothing changed".
- **`startCombat` on an actor already fighting the target does nothing**, which is not a failure.
- **`isGameMenuTakingInput`** is true for a menu that pauses, uses the cursor, or is modal, which the VR
  UI stands down for. Workshop build mode sets none of those: pass `true` to count it too. The framework's own menus
  (`F4CF_` names) never count, so flat's input menu, open with the cursor while a mod's panel is, is no game menu.
- **The framework has no addresses of its own.** A game function, setting or hook site it needs goes in
  FO4-CommonLib, with a `// VR:` marker its address check reads.

## Quick reference

```cpp
#include "core/game/GameUtils.h"
using namespace f4cf::game;

// Find a node by name under the player root, then hide it (FO4-CommonLib's scene graph helpers):
if (auto* n = RE::NiNodeUtils::FindNode(playerRoot, "PrimaryWandLaserPointer")) {
    RE::NiNodeUtils::SetVisible(n, /*visible*/ false);
    RE::NiNodeUtils::UpdateTransformFromParent(n);
}

// Branch on game/player state:
if (isInPowerArmor() || isWeaponDrawn()) { /* ... */ }
if (RE::VRSettings::IsLeftHandedMode()) { /* swap hands */ }

// Tell the player something:
showNotification("Saved.");
```

The VR player nodes are CommonLibF4's `RE::VRPlayerNodes`, and [`VRPlayerNodes.h`](../../vr/game/VRPlayerNodes.h)
adds accessors such as `getPrimaryWandNode()`:

```cpp
RE::NiNode* hmd = getVRPlayerNodes()->hmdNode;
```

## Game thread

A hook the game calls on another thread, a render callback or a file watcher hands the game thread what it must not do
itself, as touching nodes, forms or the player:

```cpp
#include "core/game/GameThread.h"

void onHitOnWorkerThread(const std::uint32_t formID, const float damage)
{
    // copies of plain values: the task runs later, after this call returned
    game::runOnGameThread([formID, damage] { applyHit(formID, damage); });
}
```

- **When:** at the start of the mod's next frame, before `onFrameUpdate` and after the controllers' state of the
  frame, in the order handed. A task handed from a task runs in the frame after.
- **Refused** (false, the task dropped) while no frame takes it: a mod without the frame hook
  (`Settings::setupMainGameLoop`), and one whose frame is stopped after it threw, which also drops the tasks waiting.
- **F4SE's task interface is no substitute:** on Fallout 4 VR, `AddTask` runs tasks on worker threads, not the game
  thread.
- **A task that throws** stops the mod's frame, as any exception from its frame does.
- devbench's game-thread actions go through the same queue.

## Co-save

Per-save data goes in F4SE's co-save, the `.f4se` file beside each save, as records under the mod's ID. `ModBase` registers it
when `Settings::coSaveId` is set, and calls the mod inside the game's save and a save's load:

```cpp
// MyMod.h
MyMod()
    : ModBase(Version::PROJECT, Version::NAME, &g_config, { .coSaveId = game::coSaveTag("MYMD") })
{}

void onGameSessionUnloading() override { _favorites.clear(); } // a save without the mod's records keeps this
void onCoSaveWrite(const game::CoSaveWriter& writer) override;
void onCoSaveRead(const game::CoSaveReader& reader) override;

// MyMod.cpp
constexpr auto FAVORITES = game::coSaveTag("FAVS");

void MyMod::onCoSaveWrite(const game::CoSaveWriter& writer)
{
    for (const auto& favorite : _favorites) {
        writer.writeValue(FAVORITES, 1, favorite); // struct Favorite { std::uint32_t formID; std::int32_t slot; }
    }
}

void MyMod::onCoSaveRead(const game::CoSaveReader& reader)
{
    while (const auto record = reader.next()) {
        if (record->type != FAVORITES || record->version != 1) {
            continue; // a record of another version: read it, or leave it
        }
        auto favorite = record->value<Favorite>();
        if (!favorite) {
            continue;
        }
        if (const auto formID = reader.resolveFormID(favorite->formID)) { // its plugin may be elsewhere, or gone
            favorite->formID = *formID;
            _favorites.push_back(*favorite);
        }
    }
}
```

- **Order:** at a save's load, `onGameSessionUnloading` resets the mod, then `onCoSaveRead` reads the records, then
  `onGameSessionLoaded`. `onCoSaveRead` is not called for a save without the mod's records, as one made before the mod
  was installed, and a new game has none: the reset is what a session starts from.
- **Records:** each is read whole, in the order written, with the type and version it was written with. The version is
  the record's format: a mod that changes it reads the old one too, or skips it, rather than throwing. A record cut short,
  as in a damaged co-save, ends the reading.
- **What goes in:** plain values and text, never a pointer. A form goes in by its form ID, resolved on load, as the
  saved session's load order may differ from this one's.
- **The ID** is four characters no other plugin uses: two plugins with one ID read each other's records.
- **An exception** from either hook is logged and stops the mod's frame for the session, as from any of its hooks.

## Console

```cpp
#include "core/game/Console.h"

game::console::startCapture();                       // game thread, once; false where it could not install
const auto after = game::console::executeCommand("player.getpos x");  // its lines come after this number
for (const auto& line : game::console::lines().since(after)) { ... }  // a frame later: "player.getpos x", "GetPos: X >> 2048.00"
```

- **Copied at the call, on demand.** `startCapture` redirects the call in `ConsoleLog::Print` that hands each line to
  `AddString` (`RE::VRHookSites::ConsolePrintAddString`), through the trampoline `ModBase` allocates for the
  framework's hooks. It is installed on the first call, not at load, so a
  game that never asks pays nothing; a failed install is logged once and not tried again. On flat there is no call site
  yet: `startCapture` logs it and returns false, and `executeCommand` still gives the command.
- **Chained.** Another plugin's hook of the same call, another framework mod's too, is called through, and the log
  names it.
- **What came before.** The lines waiting in the console's buffer are taken first. The Console menu empties that buffer
  as it takes lines, so before the menu is first made it holds everything printed since the game started (up to 64 KB,
  past which `AddString` drops prints), and after it little or nothing.
- **A command runs later.** `executeCommand` is `RE::Console::ExecuteCommand`: the game prints the command at once and
  queues it, then runs it on a later frame against the console's selected reference, as a command typed into the
  console. Its output comes then, in `lines()`, after the number `executeCommand` returned, with whatever else was
  printed meanwhile. As the game runs it from its own queue, a command that leaves the world (`load`, `coc`, `qqq`)
  is safe to give from anywhere on the game thread. To have a command's output at once, devbench's `console` tool
  compiles and runs it in place (`Script::CompileAndRun`).
- **Threads.** A print can come from any thread, so `lines()` is safe from any thread. `startCapture` and
  `executeCommand` are game thread calls.
- **Text** comes in the game's ANSI code page and is kept in UTF-8; a command is given in UTF-8.

## Papyrus

Papyrus goes through FO4-CommonLib's VM, `RE::GameVM::GetSingleton()->GetVM()`, both ways. A mod on
the F4SE VR SDK's `F4SEVR` Papyrus calls ports them with the
[migration table](../../../docs/tech/f4sevr-to-commonlib-migration.md#papyrus).

**Natives a script calls** are bound with `BindNativeMethod(script, function, fn)`, in `onGameLoaded`
or in the callback `registerPapyrusNativeFunctions` takes in `onModLoaded`, which gets the VM. A global
native's first parameter is `std::monostate`; the others are `bool`, integers, `float`, a string
(`std::string`, `RE::BSFixedString`), a `std::vector<T>` for an array, a form pointer, or a
`ScriptObject` as `RE::BSTSmartPointer<RE::BSScript::Object>`:

```cpp
// Papyrus: int Function RegisterThing(float radius, string name, float[] pos, ScriptObject akObj) global native
std::uint32_t registerThing(std::monostate, float radius, std::string name, std::vector<float> pos,
    RE::BSTSmartPointer<RE::BSScript::Object> obj);

RE::GameVM::GetSingleton()->GetVM()->BindNativeMethod("MyMod:MyScript", "RegisterThing", registerThing);
```

**Calling a script** queues the call and does not wait for it. The arguments must match the Papyrus
declaration:

```cpp
// a global function
callPapyrusGlobalFunction("Game", "TurnPlayerRadioOn", true);

// a method on a form, its script object of its own type: the player as an Actor, which has ObjectReference's methods
callPapyrusMethod(static_cast<RE::Actor*>(player), "AttachModToInventoryItem", weapon, mod);

// a method of a script attached to a form, a function its own type does not have
callPapyrusScriptMethod(turret, "workshopObjectActorScript", "HandleRepair");

// a function on a script object, by the handle and name a native got from it
// (obj->GetHandle(), obj->GetTypeInfo()->GetName())
RE::GameVM::GetSingleton()->GetVM()->DispatchMethodCall(handle, scriptName, "OnMyEvent", nullptr, 1, 2.0f);
```

An argument list built at runtime goes packed: `PackVariable` each value into a
`RE::BSScrapArray<RE::BSScript::Variable>`, and pass it to `DispatchStaticCallPacked` or
`DispatchMethodCallPacked` (by handle and script name, or on a script object).

A script's `CustomEvent` is sent with `SendCustomEvent(sender, "MyMod:Sender_OnThing", args...)`, by the name the
Papyrus compiler gives it: the declaring script and the event joined by `_`, not the bare event name.

[`PapyrusGatewayBase`](PapyrusGatewayBase.h) wraps the second: a script calls the gateway's native to
register itself, and the mod then calls functions on it with `executePapyrusScript("Fn", args...)`.

- **Only the variadic calls.** `DispatchStaticCall` / `DispatchMethodCall` with the arguments listed
  build the argument callable Fallout 4 VR expects. The overloads that take a callable themselves
  (`SendEvent`, `ForEachBoundObject`, a dispatch given a lambda) don't compile on VR: its callable has
  an older layout than `std::function`, which a C++ lambda can't be made into.

## Activation spheres

An activation sphere is a gesture: a zone around a node (a wand, the HMD, a prop on the body) that a
hand reaches into and presses a binding in. The player's side, every config key and preset, is
[`docs/activation-spheres.md`](../../../docs/activation-spheres.md).

- **`WandActivationConfig`** is one config section: the zone and its power-armor variant, two bindings,
  the entry and per-binding haptics, when the sphere, the icon and the binding icon show, and their
  styles. Load it with `ConfigBase::loadWandActivationConfig(config, "Section", defaults)`.
- **`WandActivationSphere`** is the zone at runtime, one per gesture, constructed with an owner key.
  Each frame `onFrameUpdate(node, config, onActivated)` runs the proximity test, suppresses each
  `suppress` binding while a hand is inside (under that key), plays the haptics, applies a cooldown and
  draws the visuals. `onActivated(binding)` gets the binding that fired and returns whether it handled
  it; the first one handled wins the frame. `isSuppressing(binding)` tells whether a hand is in the
  zone for a `suppress` binding this frame. `mod-template/` drives one, a head gesture.
- **Gating:** a binding with no action in the current state (no weapon drawn) is passed as disabled for
  that frame through the `Frame` overload. `whenavailable` visuals then show only what will work.
- **Handedness:** the caller mirrors the zone transform for left-handed mode.
- **Where the sphere hangs:** the zone is measured from `node`, but a raw tracking node (HMD, wand)
  doesn't render children, so the sphere hangs under `sphereAttachNode` (the primary-hand UI node by
  default) and is moved to the zone each frame. Never attach it inside the player's 3D: character
  creation rebuilds that tree, and a sphere inside it crashes the game.
- **`Frame::showZone`** draws the sphere at the zone's true size whatever the config says, for a tuning
  mode that shows every zone.
- **Lit from the menu:** while the ray of [Mods Config FO4 VR](../modsconfig/README.md)'s menu is on a row
  of the sphere's section, the sphere is drawn as `showZone` draws it, with nothing for the mod to add.
  `loadWandActivationConfig` keeps the section in `WandActivationConfig::section`, and `Frame::config`
  names the config the frame is built from, which the config overload sets. A zone's row lights it only
  while that zone is the one in use (`tZonePA` in power armor, when the config has one).

The icon (`ActivationIconStyle`: texture, tint, size) faces the HMD and fades in and out, drawn on one
`render` layer shared by every sphere, so it needs no mesh. The binding icon (`ActivationBindingIconStyle`)
is drawn the same way: the `vrui::bindingIconPaths` icons of the bindings it selects, in a row placed by
its transform in the plane facing the HMD. It is fed from the frame's bindings, the first being the
primary and the second the secondary, and a binding of any hand shows the hand inside the zone. The
selection and the row are `WandActivationSphere::selectIconBindings` and `layoutIconRow`. The sphere is
a mesh restyled at runtime by a [`SphereStyle`](SphereStyle.h); a style change reloads a freshly styled
clone.

Because the sphere's texture is set by code, its mesh names no mod, and every mod ships the same files
from `mod-template`, under its own folder:

- `Meshes\<ModName>\f4cf\activation-sphere.nif`, the one mesh every preset draws on
- `Textures\<ModName>\f4cf\activation-sphere.dds` and `debug-sphere.dds`
- `Textures\<ModName>\f4cf\activation-icon-hand.dds` (the default icon), `activation-icon-ring.dds` and
  `activation-icon-circle.dds`
- `Textures\<ModName>\f4cf\bindings\`, the binding icons, which the binding icon draws
