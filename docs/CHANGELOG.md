# Changelog

The notable changes in each version of the FO4 Common Framework. Only the big things are listed:
new modules and capabilities, and changes a consuming mod has to act on. Small fixes, refactors
and tooling tweaks are left to the git history.

Versions follow `set(VERSION ...)` in the root [`CMakeLists.txt`](../CMakeLists.txt). While the
major version is `0`, a minor bump may break the API; the **Upgrading** notes say what to change.

## Unreleased

- **Flat: a save while a panel takes the input**: the input menu allows saving (`kAllowSaving`), as the game drops a
  save asked for while a menu without it is open, so a panel's own Save, or the console's `save` over it, is written.
- **A method of a script attached to a form**: `game::callPapyrusScriptMethod(form, scriptName, function, args...)`, as
  `workshopObjectActorScript.HandleRepair` on a workshop actor: `callPapyrusMethod` binds the form's own type, where the VM
  finds no function of an attached script ([game README](../src/core/game/README.md#papyrus)).
- **FO4-CommonLib: companions**: `Actor::SetRelationshipRank` and `TESObjectREFR::MoveTo`, the engine calls behind
  Papyrus `Actor.SetRelationshipRank` and `ObjectReference.MoveTo`, tested on VR with `TESQuest::GetAliasedRef`, which
  reads the reference a quest's alias holds.
- **FO4-CommonLib: workshops**: `ExtraLinkedRefChildren` (the references linked to one, by keyword), the workshop item repair
  task (`TaskQueueInterface::QueueWorkshopItemRepair`), `ActorValueInfo::GetFlags` and `GetAVType`, which read where VR lays
  them out (`0x40` lower than the members), and `TESObjectREFR::SetLinkedRef` for any reference; `FindNearestValidWorkshop`,
  `SetLinkedRef` and `QueueWorkshopItemRepair` tested on VR.
- **FO4-CommonLib: misc stats**: `MiscStatManager::QueryStat` and `ModVal`, the calls behind Papyrus `Game.QueryStat` and
  `Game.IncrementStat`, read and change a misc stat by its name, as the "Survival Denied" lock; tested on VR.
- **FO4-CommonLib: faction reactions and the player's standing**: `TESFaction::SetFactionFightReaction`, `SetPCAnEnemy`,
  `GetPCAnEnemy`, `SetFlag` with `FACTION_DATA`'s `kPlayerExpelled` and `kPlayerEnemy`, `TESReactionForm::GetFightReaction`
  (Friend read as Friend, which Papyrus reports as Neutral) and `ProcessLists::ClearCachedFactionFightReactions`, the
  calls behind Papyrus `Faction.SetAlly`, `SetEnemy`, `SetPlayerEnemy` and `SetPlayerExpelled`, tested on VR.
  `BSSimpleList`'s const `begin()` returns its iterator, so a loop over a const list works.
- **A timed world label**: `DebugDraw::label()` takes `sec` as the shapes do, so one call shows a label that long,
  as a hit's damage where it landed ([debug README](../src/vr/debug/README.md#the-watch-table-and-labels)).
- **A debug draw layer under the panels**: `dd().layerScope(debug::Layer::UnderPanels)` draws in the game's
  player-space pass under the panels and the game's menus (`DRAW_ORDER_DEBUG_UNDER_PANELS`), so a panel stays
  readable over the world views it works with ([debug README](../src/vr/debug/README.md#usage)).
- **FO4-CommonLib: `TESObjectCELL::CELL_STATE` on VR**: Fallout 4 VR has no attach queued state, so the enum leaves
  out `kAttachQueued` there and `kAttached` is 7, as the game has it (8 on flat). A comparison with the enum now matches
  VR's attached cells.
- **An action's second button disabled alone**: with `ActionAmount::secondDisabled`, a `labelledAction`'s second button
  is dimmed and pressed by nothing while its label, main button and slot stay enabled, as Stop beside Start on a quest
  that does not run ([controls README](../src/core/imgui/controls/README.md#controls-with-their-label)).
- **FO4-CommonLib: quests**: a quest's stages and their log entries, its objectives and their states, the targets the
  compass shows for it (`PlayerCharacter::GetQuestTargetArray`), its flags and types, and the calls the console's
  `startquest`, `stopquest`, `completequest`, `resetquest` (with `BGSStoryTeller`) and objective commands make, tested
  on VR. A stage is set as `setstage` sets it through Papyrus `Quest.SetStage`.

## 0.8.0 — 2026-12-10

- **Shaders compiled at build time**: the overlay's, the scene depth copy's and the ImGui canvases' shaders are
  `.hlsl` files, compiled by the Windows SDK's `fxc` as the framework builds and embedded as their bytecode, where
  `D3DCompile` compiled them from source in the game. The overlay's pipeline is built in under a millisecond, where it
  took about 9 ms, and a mod without the ImGui layer no longer loads `d3dcompiler_47.dll`, which only ImGui's own DX11
  backend still uses ([render README](../src/core/render/README.md#zero-cost-until-used-never-removed)). The build
  needs the Windows SDK's `fxc`, which Visual Studio's C++ workload installs. **Upgrading:**
  `ModBase::Settings::preloadRendering`, which built the pipeline ahead at game loaded, is gone, as the first draw now
  builds it with no stall: drop it from the mod's settings (`tools/upgrade_to_0_8.py` does).
- **A mod's data copied into the game on each build**: `f4cf_copy_to_game(<target> DATA_DIRS <folder>...)`
  ([`cmake/copy-to-game.cmake`](../cmake/copy-to-game.cmake)) copies the DLL and its `.pdb` after they link, as the
  template's copy did, and the data folders' changed files on every build, even when the DLL is up to date, so an
  edited config spec or translation reaches the game with any build. It reads the same `POST_BUILD_COPY_PLUGIN`,
  `COPY_PLUGIN_BASE_PATH` and `COPY_PLUGIN_CONFIGURATIONS`. **Upgrading:** replace the `# >>> Post build command to
  copy plugins` block of the mod's `CMakeLists.txt` with the template's `f4cf_copy_to_game` call.
- **A mod's texts on disk, one set for both games**: `data/strings/<Name>_<language>.txt`, written into the game as
  `<target>_<language>.txt` by `f4cf_copy_to_game(... STRINGS <English file>)` and `f4cf_write_strings` for a release.
  The DLL no longer embeds the mod's English ([common README](../src/core/common/README.md#a-mods-texts)).
  **Upgrading:** `Texts::load(name, language)` drops the English argument, and the `.rc` its `IDR_STRINGS`; move the
  translations to `data/strings/`; replace `f4cf_write_strings_template` with `f4cf_write_strings`.
- **A mod's texts checked by its unit tests**: `F4CF::test_texts` (`tests/support/TextsChecks.h`) has
  `translationProblems`, each translation beside a mod's English against it and the framework's (every key and no
  other, a text for each, the `{}` values and HTML tags kept; UTF-8 or UTF-16, read as the game reads it), and
  `codeKeyProblems`, the keys the mod's code and config specs show against its English, both ways, a key built at run
  time shown by the literal it starts from (`"action." + id`, `std::format("world.month.{}", n)`, `key + ".help"`) and
  the ids such a key is built from no keys ([mod tests](mod-tests.md#a-mods-texts)). `common::readTextsFile` reads a translation file's texts in its order.
- **A plural's text**: `common::pluralText(key, count, args...)` shows `<key>.one` for 1 and `<key>.other` for any other
  count ([common README](../src/core/common/README.md#a-mods-texts)).
- **A flat panel steps aside for another menu**: a menu that opens over a `PanelSurface` and takes its input, as
  another mod's menu (DearModdingUI's, Fusion's), a message box or the console, minimizes the panel through the mod's `minimizePressed`, and its
  `restorePressed` shows it again as that menu closes ([imgui README](../src/core/imgui/README.md#a-mods-panel)). A
  mod that gives both and `drawBadge` gets it with no code. Of two framework mods' panels, the one opened last has the
  input and the other is minimized, so the one with the input is never drawn under the other; both mods need this
  version.
- **Making a mod translatable**: [the steps](translations.md), from the English file to the translators' page. It is
  optional, and the template has none.
- **A line break in a mod's texts**: `\n` in a text of a translation file is a line break, as `common::Strings` reads
  it for the mod's `common::Texts` and for Mods Config FO4 VR's tokens of a config spec; any other backslash is kept
  ([common README](../src/core/common/README.md#a-mods-texts)). **Upgrading:** a text with a literal `\n`, as a path,
  now breaks the line there.
- **Key bindings on flat**: `input::KeyCombo` (`core/input/KeyCombo.h`, plain std) is a key with its Shift, Ctrl and Alt
  and the codes held before it, as Mods Config's `keyBinding` row writes it, `"Ctrl+45"`: `parseKeyCombo` reads the text
  and `keyComboText` writes it, `keyComboName` names it as the menu does (`Ctrl-Insert`), `keyName` one key and
  `keysHeldName` the keys held so far while a key binding waits for its key (`Ctrl-...`), the config reader `getKeyComboValue` reads a key of the
  file, and `game::GameInput::wasPressed(combo)` is whether it was pressed this frame
  ([config README](../src/core/config/README.md#reading-values)).
- **Overlay text in any script**: the VR overlay's text, the VR UI's and debug draw's, draws any character
  its font has, Cyrillic, Polish or Greek as well as Latin-1: a glyph's distance field is drawn on a worker
  thread the first time text needs it, into a 2048x2048 atlas, and shows a frame or two later. Nothing is
  built ahead: `render::preloadTextFont` is gone
  ([render README](../src/core/render/README.md#text)).
- **Chinese, Japanese and Korean text**: both the overlay text and the ImGui canvases draw a CJK character the mod's
  font lacks from Windows' own fonts, Yu Gothic, Microsoft YaHei, Microsoft JhengHei and Malgun Gothic, ordered by the
  language of the mod's texts so its Han shapes win, scaled to the font's em; the canvas's bold face takes their bold
  files. Nothing loads for text with no CJK: the first CJK character maps them on Windows' thread pool and is a one-em
  blank until then, and a CJK language loads them as a renderer starts. A layout kept across frames is redone when
  `render::textFontVersion()` changes. A mod's own font files are mapped, not read whole
  ([render README](../src/core/render/README.md#text), [imgui README](../src/core/imgui/README.md#font)).
- **Typing CJK on a physical keyboard**: a Windows IME's text reaches an ImGui text field in UTF-16, read from the IME as
  its composition ends, as the game's message loop would cut it to the system's code page; on flat the IME's windows
  are put at the field. Untested in the game ([imgui README](../src/core/imgui/README.md#text-fields-and-the-keyboard)).
- **Wrapped text breaks CJK**: `common::nextLineBreak` (`core/common/LineBreaks.h`, plain std) breaks after spaces and
  between Chinese and Japanese characters, with kinsoku keeping `。` or `」` off a line's start; Korean breaks at its
  spaces. The controls' wrap, which now keeps a text's line breaks, and `vrui::UITextPanel` follow it, and
  `controls::paragraph(text)` is ImGui's `TextWrapped` by it ([controls README](../src/core/imgui/controls/README.md)).
  **Upgrading:** text wrapped with ImGui's `PushTextWrapPos` breaks no CJK: draw it with `controls::paragraph`.
- **The wrist buttons' words by key**: in VR, the words under the Restore and Exit buttons of a minimized panel are
  the framework's texts `f4cf.wrist.restore` and `f4cf.wrist.exit`, looked up as the buttons show, so they follow the
  menu's language ([common README](../src/core/common/README.md#a-mods-texts)). **Upgrading:** `PanelContent` loses
  `restoreText` and `exitText`; a mod rewords them by giving the keys in its own texts.
- **What a panel does as the player walks away**: in VR, `PanelSettings::walkAway` picks what a panel the player walks
  further than `fRecenterDistance` from does: `Recenter`, the default, as before, or `Minimize` or `Close`, which call
  the mod's new `PanelContent::minimizePressed` or its `exitPressed`. `vrui::UIManager::attachPresetToWorldAtHMD`
  takes a callback for any world UI that does something else than recenter
  ([imgui README](../src/core/imgui/README.md#a-mods-panel)).
- **A flat panel's text apart from VR's layout**: on flat, the text size 1 draws the layout 1:1 on a 1080-pixel-high
  screen (`FLAT_TEXT_REFERENCE_SCREEN_HEIGHT`), whatever the panel's layout (`fPanelWidth`, `fPanelHeight`, VR's
  alone now), so a VR layout in a file both games share leaves flat as it is. `flatPanelScale` and `flatPanelWindow`
  lose their layout height, and the default window is 0.75 of the screen's height, up from 0.667
  ([imgui README](../src/core/imgui/README.md#a-mods-panel)). **Upgrading:** a panel whose layout was not 15 units
  high draws its flat text at another size: a layout of 16, as Mods Config FO4's, draws it a fifteenth larger; its
  `fTextSize` default sets it back. A mod with no `fScreenHeight` of its own gets the taller window.
- **A mod's texts in the menu's language**: where Mods Config FO4 VR of API version 3 is installed, a mod's
  `common::Texts` load in the language of its menu, which the player can pick there, and load again as it changes. The
  client header is version 3: `ModsConfigFO4Client::language()` and the `LanguageChanged` menu event
  ([modsconfig README](../src/core/modsconfig/README.md#one-client-per-mod)).
- **A regional language reads its language's file**: a language with no `<name>_<language>.txt` of its own, as the
  game's `esmx`, reads the file of its first two letters, `es`, so one Spanish file serves both
  ([common README](../src/core/common/README.md#a-mods-texts)).

- **The framework's own texts by key**: a switcher's Off and On, where a mod gives none, and the words of the VR
  keyboard's Space, Clear and Done are `f4cf.` keys of `data/strings/f4cf_en.txt`, so a mod's translation file
  translates them too. A word too wide for its key is drawn smaller. Shift, Caps, Backspace and Enter are drawn as the
  symbols keyboards print in every language, as Left and Right are. `drawSwitcher` and `labelledSwitcher` take null labels by default for those texts
  ([common README](../src/core/common/README.md#a-mods-texts)).

- **Folded names compared, a query's text kept**: `controls::FoldedName` has `==` and `<=>` over its folded text, so a
  list finds the names a search can't tell apart and sorts as it folds; `SearchQuery::text()` is the text as typed, for
  a page that hands the search on to an action ([controls README](../src/core/imgui/controls/README.md#matching-the-query)).
- **An action's main button disabled alone**: with `ActionAmount::mainDisabled`, a `labelledAction`'s main button is
  dimmed and pressed by nothing, a press on the row included, while its label, second button and slot stay enabled, as
  Attach on the mod attached now beside its Add loose ([controls README](../src/core/imgui/controls/README.md#controls-with-their-label)).
- **An action's detail**: `ActionAmount::detail` is a short text a `labelledAction` draws muted in the detail size
  before its buttons, the label cut before it so it always shows, as when a save was made ("6 Dec 09:41") beside its
  Load ([controls README](../src/core/imgui/controls/README.md#controls-with-their-label)).
- **A Papyrus method on a form**: `game::callPapyrusMethod(form, function, args...)` queues a call to a method on the
  form's script object, of the form's own type and bound first if it has none, as the player's
  `ObjectReference.AttachModToInventoryItem` ([game README](../src/core/game/README.md#papyrus)).
- **License: GPL-3.0-or-later with the Modding Exception and the GPL-3.0 Linking Exception** ([`EXCEPTIONS.md`](../EXCEPTIONS.md)),
  for the framework and `mod-template/`. The exceptions let a GPL mod link with Fallout 4 and Fallout 4 VR, F4SE and F4SEVR, and Windows; they
  don't cover mod code, so a mod that links the framework stays GPL-compatible and releases its source with its
  binaries ([License](../README.md#license)). **FO4-CommonLib 2.0.0** is relicensed from MIT to the same terms.
  Every mod binary carries both license notices with their versions, and writes them to the debugger output
  (DebugView) when the mod loads. **Upgrading:** copy `mod-template/EXCEPTIONS.md` beside the mod's `LICENSE`,
  and its README's License section into the mod's README.
- **A mod's texts, translated**: `common::Texts::get().load(name, english, language)` reads a mod's texts by key from
  its embedded English and from `Data\Interface\Translations\<name>_<language>.txt` on disk, in the game's
  translation file format; `common::text(key)` and `common::formatText(key, args...)` show them. A text worded
  otherwise on flat is a `<key>.flat` key in the same file. The framework's own English is `data/strings/f4cf_en.txt`,
  looked up after the mod's, and `f4cf_write_strings_template` (`cmake/strings.cmake`) writes both into a release's
  `<name>_en.txt` for translators. `game::gameLanguage()` is the game's `sLanguage`
  ([common README](../src/core/common/README.md#a-mods-texts)).
- **A slider's value is typed**: a press on a slider's value box types a value on the framework's keyboard, put in the
  range; the arrows step from a value between two steps to the step on its side. `SliderTyping`, `sliderEdit`'s last
  parameter, is on by default, with `snap` off, and takes a caller's start text and conversion for a value shown in
  other units; `labelledSlider` types to its `decimals`, and not with a `format` or `SliderText::typed` off.
  `TextOptions::selectAll` starts any text edit with its text selected. **Upgrading:** set `SliderRow::pressed` (the
  row let go on) where a mod calls `sliderEdit` itself, or pass `{ .enabled = false }` to keep its box a display
  ([controls README](../src/core/imgui/controls/README.md#the-slider)).
- **A slider's own text**: `SliderText::format` writes a `labelledSlider`'s whole value text from the value shown,
  also during a drag, as a time "21:14", in place of the number with its decimals and unit
  ([controls README](../src/core/imgui/controls/README.md#controls-with-their-label)).
- **A second button on an action's row**: `ActionAmount::secondText` puts a second button before a plain
  `labelledAction`'s, as Discover before Go; a press on it is its own (`ActionPressed::second`, the ray on it
  `onSecond`); a press anywhere else on the row is still the main button's, or with `ActionAmount::wholeRow` off
  only one on it; with `ActionAmount::secondWhileDisabled`, the second button stays enabled on a disabled row, as
  Remove beside a Go that cannot run
  ([controls README](../src/core/imgui/controls/README.md#controls-with-their-label)).
- **A row's tag**: `Labelled::tag`, a short word in a tag after a labelled row's label, its mark and its dot, as
  "Not discovered"; the label is cut before it, so it always shows
  ([controls README](../src/core/imgui/controls/README.md#controls-with-their-label)).
- **A destructive button**: `ButtonLook::Destructive`, outlined in the error color and a solid error fill while
  pressed, for an action that cannot be undone and asks first; a row's button (`labelledAction`, `labelledButton`) has
  its frame in the row's tone too, so the `Error` tone draws it the same way
  ([controls README](../src/core/imgui/controls/README.md#buttons-and-dialogs)).
- **F4SE's messages**: `ModBase::onF4SEMessage(msg)` gets every F4SE message after the lifecycle hooks, as a
  plugin has one listener per sender and `ModBase` holds it: a post-save's name, for a mod that waits for a save it
  asked for. Optional: the default does nothing.
- **Fallout 4 1.11.240 on flat**: a `FLAT` build runs on 1.11.240, the current Steam build, beside 1.10.163 and
  1.10.984. Its version data sets F4SE's 1.11.x flags, so F4SE for 1.11.x loads it, on any 1.11.x build; the IDs are
  checked for 1.11.240 alone. FO4-CommonLib resolves an address on 1.11.x by its 1.11.x ID, or its 1.10.984 one where
  1.11.x kept it.
- **A splitter between the panes**: `controls::paneSplitter(id, width, minWidth, maxWidth, height, draggable)` is the gap
  between a navigation pane and the content's pane; draggable, a press on it drags the navigation pane's width, and it
  says when the drag is let go ([controls README](../src/core/imgui/controls/README.md#panes)). It can replace the
  `ImGui::SameLine(0.0f, theme.space4)` between the panes.
- **A window on flat**: `imgui::setWindow(canvas, { minSize, onChanged, dragsAllowed })` (`flat/imgui/CanvasWindow.h`)
  makes an interactive canvas a window the player moves by a press on its empty space and resizes by the grips of its
  bottom corners, with more room for its content at the same scale. It is drawn wholly on the screen and at least its least size, and `onChanged` hands the mod
  the rectangle a drag leaves ([imgui README](../src/core/imgui/README.md#a-window-on-flat)).
- **The gamepad's buttons in ImGui** (flat): X is the right mouse button, as A and RT are the left one, and every
  button is ImGui's gamepad key too, with ImGui's gamepad navigation off. A search field's `shortcut` starts its edit
  on Y as well as Ctrl+F ([imgui README](../src/core/imgui/README.md#input-on-flat)). `GameInput::GAMEPAD_X` and
  `GAMEPAD_Y` name their F4SE codes.
- **A pause menu entry**: `game::PauseMenuEntry::get().add(text, onPress)` (`core/game/PauseMenuEntry.h`) puts the mod's
  entry in the pause menu's Settings, in both games, after the game's categories, and calls `onPress` on the game thread when it is pressed
  ([game README](../src/core/game/README.md#files)). `ScaleformUtils` adds a native function as an AS3 event listener,
  and finds and splices a list's entry by its `index`.
- **Warning dialogs**: `controls::dialogTitle(title, tone)` puts the tone's mark before a dialog's title, and
  `dialogHighlight(text, tone)` sets what it warns of on a line of its own in the tone's color, beside `dialogText`
  ([controls README](../src/core/imgui/controls/README.md#buttons-and-dialogs)).
- **A hidden game movie with the plugins' callbacks** (flat): `game::HiddenMenu(name, "MainMenu")` loads a menu's movie of
  the game with the game's own `LoadMovie`, which F4SE hooks, so the plugins' Scaleform callbacks run on it, as MCM adds its
  `root.mcm` calls to a hidden `MainMenu.swf`.
- **Mods Config FO4 on flat**: the client header finds the menu of the running game, `ModsConfigFO4VR` in VR and
  `ModsConfigFO4` on flat, and the config previews' owner is that name. **Upgrading:** a mod that names the menu's
  DLL or F4SE plugin calls `modsConfigDll()` or `modsConfigF4SEName()`, in place of the constants
  `MODS_CONFIG_FO4_DLL` and `MODS_CONFIG_FO4_F4SE_NAME`.
- **The config spec checker**: `tools/config-spec-check/ModsConfigSpecCheck.exe`, Mods Config FO4 VR's own reading of a
  config spec with no game, checks the mod's `spec.json` against the config it ships: what the menu would report, a
  missing key, and a value that is not its setting's default ([README](../tools/config-spec-check/README.md)). The
  template's pre-commit runs it as `config-spec-check`, and its build workflow on Windows, as the Linux maintenance job
  skips it. **Upgrading:** copy the `config-spec-check` hook into the mod's `.pre-commit-config.yaml`, the `SKIP` of
  `maintenance.yml` and the "Check the config spec" step of `build.yml`, with the mod's paths.
- **`game::runOnGameThread(task)`** hands work from any thread to the game thread, run at the start of the mod's next
  frame, before `onFrameUpdate`. It needs the frame hook, and refuses tasks while the mod's frame is stopped. devbench's
  game-thread actions go through it, and fail at once while the frame is stopped, where they waited for their timeout
  ([game README](../src/core/game/README.md#game-thread)).
- **Shared structs keep one layout**: `ModsConfigFO4Api.h` and the scene depth copy every framework mod shares
  (`SharedSceneDepthV1`) pin x64's default packing with `#pragma pack(push, 8)`, so a mod that includes them under
  another `#pragma pack` reads the layout the other DLLs write. The layout is unchanged, and a test holds it.
- **Per-save data in F4SE's co-save**: with `ModBase::Settings::coSaveId` set (`game::coSaveTag("MYMD")`), the mod
  writes records in `onCoSaveWrite` and reads them back in `onCoSaveRead`, between `onGameSessionUnloading` and
  `onGameSessionLoaded` of a save's load ([co-save](../src/core/game/README.md#co-save)). A frame stopped after the mod
  threw now runs again when the next session starts, at `onGameSessionUnloading`, so a stop from reading the co-save
  lasts the session.
- **The game runs on when the mod throws**: an exception from a lifecycle hook (`onGameLoaded`, `onGameSessionLoaded`, ...) or the frame is
  logged with its stack trace and stops the mod's frame, where it was thrown into the game, which crashed: after
  `onGameLoaded` for the rest of the game, after the others until the next save load or new game. The input it held is
  reset, and devbench's `health` says why, in `frameStopped`.
- **`onGameSessionUnloading`**, optional: before each save load (F4SE's pre-load) and new game, while the old world is
  still there, to drop pointers into it. The controllers' input starts over then, where it did after the load.
- **`common::writeCallHook`** hooks a game call, chained onto another plugin's hook of it, after checking the function's
  prologue and the call, and logs whose hook it chained onto. Every framework hook goes through it; the main loop hook
  now checks its call on VR too. `inspectCallSite` and `describeHookOwner` move from `render::internal` to `common`.
- **The plugin version F4SE is told** in the query is packed as `F4SEPlugin_Version` packs it, where its digits were
  joined, which made 1.10.0 and 11.0.0 the same number.
- **A change of the config file is applied on the game thread**: with the frame hook (`setupMainGameLoop`), the file
  watcher reads and parses a change, and the next frame applies it, right before the config's subscribers, so a mod's
  config members never change while the game thread reads them. A mod without the frame hook has it applied on the
  watcher's thread, as before; an override still loads on its setter's thread
  ([config README](../src/core/config/README.md#loads-and-their-threads)).
- **Less for a mod to write**: `F4CF_PLUGIN_EXPORTS()` writes the DLL's F4SE exports, the version data among them.
  `ConfigBase(name, resourceId)` loads `Mods_Config\<name>\<name>.toml`, the path every mod wrote itself. The paths of
  `My Games` are functions looked up on their first call, `config::myGamesPath()` and `config::modsConfigPath()`, in
  place of `MY_GAMES_PATH` and `BASE_PATH`, which were made as the DLL loaded, before a mod's statics could read them.
  **Upgrading:** `tools/upgrade_to_0_8.py` renames `MY_GAMES_PATH`; `BASE_PATH` is renamed by hand. The template's
  `MyMod.cpp` and `Config.h` use the macro and the constructor; the old exports and constructor keep working.
- **The main loop hook's check**: a session load logs an error only when the mod's frame never ran, as when another
  mod's hook replaced this one without calling on to it, in place of a warning whenever another mod hooked the call
  after this one, which every framework mod's chained hook does.
- **Small API fixes**: `game::isPlayerLoaded()` is whether the player's 3D is loaded, which a mod's `onFrameUpdate`
  checks, as it runs at the main menu and while a game loads too; the template's docs said otherwise.
  `vrui::uiManager().detachElement` releases safely by default, as every call passed. `getEmbededResourceAsString` is
  spelled `getEmbeddedResourceAsString`. **Upgrading:** the template's `onFrameUpdate` checks `isPlayerLoaded()`.
- **`Hand::Any` in every button query**: `input::controllers()`'s button queries (`isPressed`, `isPressHeldDown`,
  `isTap`, ...) are true on either hand for `Hand::Any`, and the suppressor's setters and queries act on both hands,
  where both read the right hand only. **Upgrading:** removed, as nothing calls them: `getControllerState_DEPRECATED`
  and `TrackerType`, the `triggerHaptic` forwarders (`input::haptics().trigger`), `getHMDHeading`, the `VRButtonId`
  copy of OpenVR's buttons and its `ButtonMaskFromId` (`vr::EVRButtonId` and `vr::ButtonMaskFromId`), and
  `game::getEquippedWeaponNameLegacy`.
- **The framework's hooks have a trampoline of their own**: `ModBase` allocates 64 bytes for its hooks (the main loop,
  the overlays' player-space pass, the scene depth capture, the console capture) beside `trampolineAllocationSize`,
  which is the mod's own hooks' now. The framework finds the mod's DLL, whose embedded resources it reads, by an address
  in it rather than by the mod's name, and has no `Version.h` of its own. **Upgrading:** a mod that counted the
  framework's hooks in `trampolineAllocationSize` can lower it by them.
- **Sampled logs**: one per level, `sampleTrace`, `sampleDebug`, `sampleInfo`, `sampleWarn` and `sampleError`, each at
  its level, and the framework's sampled failures are warnings. The message logged after some were dropped ends with how
  many, `(+N more since the last)`, in place of the `[SAMPLE]` prefix. A `SampleKey` before the format samples each key
  at its own rate, as a client's name for one message per client. A format made at runtime (`fmt::runtime`) is sampled
  by its text, where its key was left pointing at freed memory and the line could log every time. An `iLogLevel`
  outside 0 to 6 is info, with a warning, where it turned the log off. **Upgrading:** `logger::sample` is
  `logger::sampleInfo`, renamed by `tools/upgrade_to_0_8.py`.
- **`ModBase` needs a config**: a mod that gives it none is logged and not loaded, where it crashed on its first load.
- **`MY_GAMES_PATH` and `BASE_PATH` are `inline`**: one value for the DLL, where each file that included
  `ConfigBase.h` had its own. **Upgrading:** optional, as the template does: the paths of a mod's `Config.h` `inline const`
  in place of `static const`, and the `Boost_*` settings out of its `CMakeLists.txt`, which nothing reads.
- **Smaller cleanups**: `DebugAdjuster` is in `vr/debug/`, namespace `f4cf::debug`. The flow flags' point and
  rotation are the `[Debug]` section's own, `config.debug.flowFlagsAsPoint()` and `flowFlagsAsRotation()`, in place
  of `common::getPointFromDebugFlowFlags()` and `getMatrixFromDebugFlowFlags()`. `Logger.h` no longer declares
  `namespace fs = std::filesystem;` for every file that includes it. **Upgrading:** `tools/upgrade_to_0_8.py` makes
  these changes ([upgrading to 0.8](upgrading-to-0.8.md)).
- **The framework's names**: it is the FO4 Common Framework, its CMake project `FO4CommonFramework`, and a mod links
  `F4CF::framework`, `F4CF::test_main` and `F4CF::test_no_game`. `vrui::F4VR_PANEL_STYLE` and `F4VR_BUTTON_STYLE` are
  `F4CF_PANEL_STYLE` and `F4CF_BUTTON_STYLE`, and a draw callback's `render::SubmitFrame` and `SubmitDrawCallback` are
  `DrawFrame` and `DrawCallback`. The options `F4VR_BUILD_SHARED`, whose DLL exported nothing, and `F4VR_WITH_OPENVR`,
  without which a VR build does not work, are gone. **Upgrading:** `tools/upgrade_to_0_8.py` rewrites a mod's names and
  its CMake files ([upgrading to 0.8](upgrading-to-0.8.md)).
- **The repos' names**: the framework is [FO4-CommonFramework](https://github.com/ArthurHub/FO4-CommonFramework), on
  [FO4-CommonLib](https://github.com/ArthurHub/FO4-CommonLib), and Mods Config FO4 VR is
  [FO4-Mods-Config](https://github.com/ArthurHub/FO4-Mods-Config); the old URLs lead to them. The framework's
  CommonLib is at `external/FO4-CommonLib`, and the template's framework at `external/FO4-CommonFramework`.
  **Upgrading:** move the mod's submodule to `external/FO4-CommonFramework` before running
  `tools/upgrade_to_0_8.py`, which rewrites the folder in the mod's CMake files ([upgrading to 0.8](upgrading-to-0.8.md#upgrade)).
- **`ModBase`'s constructor**: `ModBase(name, version, config, settings)`, where `Settings` is a struct of the rest,
  given with designated initializers (`{ .trampolineAllocationSize = 64, .setupMainGameLoop = true }`) in place of its
  positional constructors; `getVersion()` beside `getName()` and `getConfig()`. **Upgrading:** `tools/upgrade_to_0_8.py`
  rewrites a `ModBase(Settings(...))` ([upgrading to 0.8](upgrading-to-0.8.md)).
- **One instance each**: the framework's singletons are classes made on first use, each with `get()` and a short
  facade: `input::controllers()`, `input::haptics()` and `input::suppressor()` in place of the globals
  `VRControllers`, `VRHaptics` and `VRControllersSuppress`, `vrui::uiManager()` in place of `g_uiManager`, which
  exists before the game has loaded and needs no null check, and `ModBase::get()` in place of `g_mod`.
  **Upgrading:** `tools/upgrade_to_0_8.py` rewrites a mod's uses; a null check of `g_uiManager` is removed by hand
  ([upgrading to 0.8](upgrading-to-0.8.md)).
- **devbench's framework actions come with their subsystem**: `snapshot`, `theme` and `targets` from the mod's first
  ImGui canvas, `keyboard` once the ImGui layer is up, `input` from the game's load, so a mod has only the actions of
  what it uses; devbench tells its clients the tool changed. `devbench::argument`, `argString` and `argBool`, which
  read an action's arguments, are public, for a mod's own actions ([devbench README](../src/core/devbench/README.md)).
- **The source layout**: `src/core/` runs in both games, `src/vr/` in Fallout 4 VR only and `src/flat/` in flat
  Fallout 4 only, and a build leaves out the other game's folder. `f4vr/` is `game/` (`f4cf::game`) and `vrcf/` is
  `input/` (`f4cf::input`), and `F4VRUtils`, `F4VRSkelly` and `F4VRThumbstickControls` are `GameUtils`, `Skelly` and
  `ThumbstickControls`. A VR file's values have their own `core/` file (the bindings, the haptic patterns), and its VR
  functions a `vr/` one (the VR player nodes, the hands, the stereo camera, the theme's VR styles). **Upgrading:** a mod's includes, those two namespaces and its `CMakeLists.txt`'s check
  for the framework change; `tools/upgrade_to_0_8.py` makes the change ([upgrading to 0.8](upgrading-to-0.8.md)).
- **The game a build is for**: the `F4CF_RUNTIME` CMake option is `VR`, the default, or `FLAT`, which builds
  FO4-CommonLib for flat Fallout 4 (1.10.163 and 1.10.984), links no OpenVR and leaves the VR-only files out
  ([README](../README.md#build-the-framework-standalone)). An activation sphere's config values are `core/game/ActivationSphereConfig.h`,
  which `WandActivationSphere.h` includes. `f4cf::pluginVersionData` builds the `F4SEPlugin_Version` that flat F4SE
  for 1.10.980 and later loads a plugin by. **Upgrading:** a mod for flat exports it beside `F4SEPlugin_Query`, as the
  template's `MyMod.cpp` does. FO4-CommonLib is upstream's latest, whose NiObject virtuals from 0x15 on and those
  its subclasses add are called through each runtime's slot and can't be overridden. **Upgrading:** a mod that
  overrides one of them calls it instead, or patches the vtable.
- **The frame tick on flat**: a flat build runs the mod's frame from `Main::OnIdle`'s call of `DemoteQueuedActors`, VR's
  place in the frame, or on from another mod's frame hook there. What differs per runtime in `ModBase` is `GameRuntime`.
  **Upgrading:** `ModBase`'s unused `_debugAdjuster` member is gone; `DebugAdjuster` is static.
- **Drawing on flat**: the draw callbacks of `core/render/DrawHost.h` draw in the game's screen-space UI pass, over the HUD
  and the game's menus and under its cursor, through a hidden menu of the framework's own, `F4CF_<mod name>`, and
  `CursorMenu`'s render condition ([render README](../src/core/render/README.md#on-flat)).
- **ImGui canvases on flat**: a canvas is a rectangle of the screen, drawn 1:1 at its pixel size and rasterized
  at 1x. `CanvasPlacement` has `screenX` and `screenY`, its top-left corner in screen pixels, in place of the
  world fields, which are VR-only; `render::screenSize()` is the screen's size
  ([imgui README](../src/core/imgui/README.md#a-canvas-on-the-flat-screen)). `screenScale` in the placement draws a
  canvas at a scale, and `imgui::setSupersample`, 1 on flat and down to 0.5, rasterizes it at the same scale; a change of it is
  followed at the next frame, on both runtimes, where it was read once. `imgui::dressCanvas(canvas, theme)` gives a
  canvas the theme's panel look, as `panelStyle` gives a VR panel. `CANVAS_PIXELS_PER_UNIT` moves to
  `core/imgui/ImGuiCanvas.h`.
- **ImGui input on flat**: an interactive canvas takes the game's cursor, the mouse buttons and wheel and the keys
  and typed text, and a gamepad's right stick moves the cursor, its left one scrolls and steps a slider, and its A and RT click, at the speeds
  of `imgui::setGamepadCursor`, while a menu of the framework's own, `F4CF_<mod name>_Input`, shows the cursor and the game's input
  queue is stopped for the player, unpaused ([imgui README](../src/core/imgui/README.md#input-on-flat)).
  `game::GameInput::get().wasPressed` is a key, mouse or gamepad button pressed in the queue, by F4SE's code, for a mod's own
  keys and for Esc as Back, and `pressedKeys()` each press with the Shift, Ctrl and Alt held, for a key the player
  binds, in MCM's bits, `isHeld(code)` whether one is down now, for a chord, and `thumbstick(left)` where a stick is pushed. On both runtimes the game window's keys reach ImGui only while a canvas takes input.
- **The configs' folder on flat**: a flat build's configs are in `Documents\My Games\Fallout4\Mods_Config`, VR's stay
  in `My Games\Fallout4VR`. `MY_GAMES_PATH` (`core/config/ConfigBase.h`) is the build's game's folder of `My Games`, named
  by `MY_GAMES_FOLDER`, for a mod's other files there.
- **The game console**: `game::console` copies every line the console prints, from the first `startCapture()`, with
  the lines waiting in its buffer, into a numbered ring that any thread reads, and `executeCommand` gives a command to
  the game, which runs it on a later frame, its output coming into the ring then. It chains onto another plugin's hook of the same call
  ([game README](../src/core/game/README.md#console)).
- FO4-CommonLib: `VRHookSites::ConsolePrintAddString`, and the console's functions tagged for VR.
- FO4-CommonLib: the player's god mode and immortality (`PlayerCharacter::SetGodMode`, `SetImmortal`, `IsImmortal` on VR), no clip (`TES::IsCollisionDisabled`, `ToggleCollision`), the level (`RaiseLevelTo`), perk points (`SetPerkCount`), `Actor::RestoreFullHealthAndConditions`, and a derived value computed again (`ActorValueStorage::RemoveBaseActorValue` with `Actor::ClearCachedActorValues`), tested on VR.
- FO4-CommonLib: a perk's ranks (`Actor::AddPerk`, `GetPerkRank`, `RemovePerk`) tested on VR; a removal takes effect on a later frame.
- FO4-CommonLib: a perk rank's text (`TESDescription::GetDescription`) tested on VR.
- FO4-CommonLib: map markers on VR: `MapMarkerData`'s flags (visible, fast travel, hidden), original flags and type, `TESObjectREFR::GetMapMarkerData`, the cell's reference lock (`TESObjectCELL::CellRefLockEnter`, `CellRefLockLeave`) and the map's notice of a change (`TravelMarkerStateChange::NotifyOfChange`); the console's coc (`PlayerCharacter::CenterOnCell`) and `AIProcess::GetOccupiedFurniture`, tested on VR.
- FO4-CommonLib: placing a form, as the console's placeatme, at a position and angle (`ScriptUtil::PlaceAtMeFunctionBase`), an actor's faction rank (`Actor::SetFactionRank`, `GetFactionRank`; a Unique actor's is its base record's), `Actor::GetHostileToActor` and `TESObjectREFR::SetWantsDelete`, tested on VR.
- FO4-CommonLib: `BSInputEventQueue` queues key, mouse, cursor, character and thumbstick events that every input
  receiver picks up on its next pass, on every runtime; `MessageBoxMenu::GetCurrentMessage` reads the shown message on
  every runtime, where the plain member is right on 1.10.x alone.
- **A list's details, leads and rule**: `ListExtras` has a muted `details` text at each option's right (a count),
  `leads` in the room of its mark (a load-order index, shown on the chosen option in place of the check), and
  `ruleAfter`, a rule that sets the options up to it apart; `drawDropdown` takes a `detail` at its right, before the
  arrow ([controls README](../src/core/imgui/controls/README.md#the-stepper-and-the-dropdown)).
- **A count with no mark**: `CountMark::None` ends a folding heading's rule with a count alone, as how many rows
  its section holds.
- **Star icons**: `Icon::Star` and `Icon::StarFilled`, a five-point star's outline and the star filled, as a
  favorite's off and on.
- **A labelled row's dot, slot and key**: `Labelled::dot` draws the amber dot after the label while the value is
  changed, `Labelled::slot` keeps room at the row's right for a mod's own control, as a favorite's star, which a press in
  it does not reach the row's control through, and `Labelled::key` is the row's ID and target key in place of its label.
  `labelledSwitcher` takes its off and on texts, as a mod's translated ones
  ([controls README](../src/core/imgui/controls/README.md#controls-with-their-label)).
- **A labelled dropdown's extras**: `labelledDropdown` takes the list's `ListExtras` (counts, leads, a rule), shows the
  chosen option's count in its closed box, and tells the option the ray is on in the open list, for a help line.
- **A result's mark**: `ResultMark` keeps a row's last result as the mark after its label, the info mark until the ray
  leaves the row after being on it, a warning or an error until the next, as a button row's run
  ([controls README](../src/core/imgui/controls/README.md#drawing)).
- **An action's row**: `labelledAction` is an amount over round stops with the action's button in the slider's value
  place ("Add 25"), or a plain button there, a long press on it typing an exact amount on the keyboard where asked
  ([controls README](../src/core/imgui/controls/README.md#controls-with-their-label)).
- **Matching a search field's query**: `controls::SearchQuery`, `FoldedName`, `matches` and `matchRanges` match a query
  to names, word by word at the start of a word, with case and accents of Latin, Greek and Cyrillic folded and CJK
  matched anywhere, and give the ranges to underline; plain std
  ([controls README](../src/core/imgui/controls/README.md#matching-the-query)).
- **The game's translations**: `common::Translations`, the texts of a language by their `$` tokens, plain std, and
  `game::loadGameTranslations()`, a copy of the game's translation table with every enabled plugin's file
  ([common README](../src/core/common/README.md#files), [game README](../src/core/game/README.md#files)).
- **A help line's text**: `controls::drawHelpText` fits a help line's pieces in a footer's `left`, in up to two body
  lines, else up to three detail lines cut with an ellipsis, in the middle of its height
  ([controls README](../src/core/imgui/controls/README.md#the-footer)).
- **A panel tested with no game**: the test piece `F4CF::test_imgui` has `test::ImGuiTestContext`, an ImGui context
  set up as the framework's layer sets up its own, `test::drawCanvasFrame`, a canvas's frame drawn as the layer draws
  it, and `test::rasterize` and `saveBmp`, a frame drawn into a .bmp file, with a mod's images through a sampler
  ([mod tests](mod-tests.md#a-panel-with-no-game)).
- **The default theme is the UI mods' look**: `imgui::Theme`'s defaults take the glass (alpha 217, from 166) and the
  panel's edge (border 0.08, corner 0.5, padding 0.3 units, from 0.05, 0.2 and 0.15) the framework's UI mods' panels
  are drawn in, and the VR keyboard's default background follows the glass; `vrui::F4CF_PANEL_STYLE` keeps its look
  ([imgui README](../src/core/imgui/README.md#theme)). **Upgrading:** a mod that sets no theme draws its ImGui panels
  and the keyboard in the new glass and edge; one that sets every field, as from a design system, is unchanged.
- **A mod's panel**: `imgui::PanelSurface` puts a mod's ImGui panel in the game, in VR a dedicated panel in the world
  with Restore and Exit on the offhand wrist while minimized, on flat a window the mouse moves and resizes with a badge
  while minimized, and reads Back; `PanelSettings` and `readPanelSettings` read the [Panel] keys over a mod's defaults,
  and `savePanelWindow` writes a dragged window. The mod keeps when the panel opens, closes and is minimized
  ([imgui README](../src/core/imgui/README.md#a-mods-panel)). **Upgrading:** a mod that uses it copies
  `mod-template/data/mod/Textures/MyMod/f4cf/vrui/restore.DDS`.
- **A numeric VR keyboard**: a text field that takes a number has a numpad's digits on a smaller panel, its point
  dimmed where the field takes no decimals and its minus where its range has no negative. The field tells it with
  `imgui::setItemNumberField(NumberField{ decimals, min, max })` after `ImGui::InputText`; ImGui's `CharsDecimal` and
  `CharsScientific` fields have it too ([imgui README](../src/core/imgui/README.md#text-fields-and-the-keyboard),
  [VR keyboard](tech/vr-keyboard.md)). Devbench's `keyboard` action reports the `numeric` page and each key's
  `enabled`, and refuses a dimmed key. A dimmed key, Enter on a one-line field too, is drawn whole at
  `KeyboardStyle::disabledOpacity`, the theme's `disabledOpacity`; both keyboards open higher, their top over the
  field's canvas's bottom edge, and a little nearer the player than the canvas, so they are in front where they
  overlap, also moved over it. **Upgrading:** `controls::TextChars` is gone: `TextOptions::chars` is
  `std::optional<imgui::NumberField> number` (`TextChars::Integer` is `{ .decimals = false }`, `Decimal` is `{}`), and
  `SliderTyping::chars` is `NumberField number`, the slider's range where it has none; give the range a field takes,
  so a field with no negative drops a minus.
- **A VR panel resized by its corner**: the trigger on the grip of an interactive `UIImGuiPanel`'s bottom right
  corner resizes it, its content laid out again each frame, and a panel in the world keeps its top left corner where
  it was, along its curve: `UIImGuiPanel::setCornerResize({ minWidth, minHeight, maxWidth, maxHeight, resizing, resized,
  allowed })`, and for a mod's panel `PanelContent::panelResized`, which gives the size to keep, up to
  `PanelSettings::maxWidth` and `maxHeight`, which keep `fPanelWidth` and `fPanelHeight` too ([imgui README](../src/core/imgui/README.md#a-panel-the-player-resizes)).
  Its grip is flat's window's, larger, 38 pixels a side in a 72-pixel square for the wand
  (`PANEL_GRIP_PIXELS`, `PANEL_GRIP_HIT_PIXELS`); the grips of both are
  devbench `grip` targets, by their corner. `WINDOW_GRIP_PIXELS` and `WINDOW_GRIP_HIT_PIXELS` are in
  `core/imgui/CanvasGrip.h`, which `flat/imgui/CanvasWindow.h` includes.

## 0.7.0 — 2026-11-26

- **One theme for a mod's look**: `imgui::Theme` holds the colors by role, the sizes, the font sizes, the spacing
  scale and a panel's edge, and `controls::get().setTheme` sets it, at any time: the next frame is drawn in it. The
  controls draw in it, ImGui's style of every canvas but the keyboard's is set from it, the keyboard takes its colors,
  and `theme().panelStyle()` is a panel's look in it. Its defaults are the framework's green
  ([imgui README](../src/core/imgui/README.md#theme)). **Upgrading:**
  - `controls::ControlsStyle` is `imgui::Theme`, `controls::get().setStyle(style)` is `setTheme(theme)`, and
    `controls::get().style()` is `theme()`. `colors()` and `tone(t)` are the same, and `colors()` has `glass`,
    `plate` and `important` too.
  - `imgui::setFontSizePixels` is gone: the body font size is the theme's `bodyFontSize`, 21 px where no theme is set,
    not 24.
  - Every canvas of the main context gets the theme's ImGui style over ImGui's dark one, where it had the dark one.
    The theme's fields are set as the first frame begins and after each `setTheme`, over what a mod set itself: a mod
    that styled ImGui itself sets its theme instead.
  - The keyboard's default background is the default theme's glass, alpha 166 and not 235, and the text of a key in
    the accent is the default `onAccent`.
- **The controls' gaps are the theme's spacing scale**, and a slider's grab its `grabWidth` and `grabRounding`, so a
  mod's design sets them too; the default theme's steps are the gaps of before. `imgui::themeFields()` lists the
  theme's fields by name. **Upgrading:** `controls::HEADING_TEXT_INSET`, `SLIDER_VALUE_PADDING`,
  `TEXT_INPUT_PADDING` and `TREE_INDENT` are the functions `headingTextInset()`, `sliderValuePadding()`,
  `textInputPadding()` and `treeIndent()`.
- **A look tuned live**: devbench's `theme` action answers the theme's fields and sets them over the mod's theme,
  drawn from the next frame and kept over each `setTheme` until its `reset`; a number out of its field's range, as
  a control height of 0, is refused ([devbench README](../src/core/devbench/README.md)). The tool's contract is 7.
- **A panel's targets**: `controls::targets()` keeps where the last frame's buttons, an open list's options and a
  mod's own rows were, in the canvas's pixels, and how far its lists were scrolled, and devbench's `targets` action
  tells them, so a test with the controllers points at a button or a row by its key
  ([controls README](../src/core/imgui/controls/README.md#targets)). The tool's contract is 8. **Upgrading:** a mod's own
  devbench action named `targets` is ignored beside the built-in one: the mod records with `controls::targets().add`.
- **The search field**: `controls::searchField` draws a header's search, with its magnifier, a placeholder or the query
  typed live on the keyboard, how many match, and Clear; the caller keeps the query
  ([controls README](../src/core/imgui/controls/README.md#the-search-field)). It is a `search` target, `Field` and `Clear`.
- **Icons and a row's popup**: `controls::drawIcon` draws the panel's icons and a button's as one set, each in a box of
  any size from the box it is designed in ([controls README](../src/core/imgui/controls/README.md#icons)), and
  `controls::beginRowPopup` opens an editor's popup on a row, under or over it, inside its window.
- **A panel body's panes**: `controls::beginNavPane` and `beginNavRows` make a navigation pane, a plate with a header
  that stays and rows that scroll, and `beginContentPane` the pane beside it; each records its scroll for devbench
  ([controls README](../src/core/imgui/controls/README.md#panes)).
- **A panel's title bar**: `controls::titleBar` draws breadcrumbs that shorten to fit, an ellipsis for the middle ones,
  and buttons at the right, one of which can stand out; crumbs and buttons are `crumb` and `titleButton` targets
  ([controls README](../src/core/imgui/controls/README.md#the-title-bar)).
- **A panel's footer**: `controls::footer` draws a rule and its buttons at the right, each enabled or not, and gives the
  room at their left for a help line ([controls README](../src/core/imgui/controls/README.md#the-footer)).
- **Controls with their label**: `controls::labelledSwitcher`, `labelledSlider`, `labelledStepper`, `labelledDropdown`,
  `labelledText`, `labelledButton` and `labelledValue` add a row, edit its value and draw it with its label in one call,
  for a plain page; each row is a `row` target ([controls README](../src/core/imgui/controls/README.md#controls-with-their-label)).
- **The press pulse**: `controls::get().pulse()` asks for a press's pulse, which the ImGui layer plays once after the
  frame on the pointing hand; `setPressPulse` sets its pattern, `Tick` by default, or none
  ([controls README](../src/core/imgui/controls/README.md#the-press-pulse)).
- **A long list's rows**: `controls::clippedRows` draws only the rows a window shows, scrolled as for all of them, and
  a row kept while it is scrolled out ([controls README](../src/core/imgui/controls/README.md#rows-and-headings)).
- **The VR UI's NIF widgets are gone**: every vrui element is a panel. **Upgrading:** `UIWidget`, `UIButton`,
  `UIToggleButton` and `UIMultiStateToggleButton` are `UIButtonPanel`, `UIToggleButtonPanel` and
  `UIMultiStateToggleButtonPanel`, whose face is text and an image
  ([vrui README](../src/vr/vrui/README.md#assets)). `UIPressable` and `UIToggleable` are folded into
  `UIButtonPanel` and `UIToggleButtonPanel`, and a `UIToggleGroupContainer` holds `UIToggleButtonPanel`s. The `ui-common` and `ui-example` meshes and atlases, their source
  PNGs and `nif-tools/vrui_atlas.py` are gone too: delete `Meshes\<ModName>\ui-common\`, `ui-example\` and their
  `.DDS` from the mod's data.
- **`mod-template/` ships a config spec and a gesture**: `data/mod/ModsConfigFO4/Config/MyMod/spec.json` gives a new
  mod a page in Mods Config FO4 VR, and the example activation sphere section is now a head gesture the template's
  code reads and drives ([creating a new mod](creating-a-new-mod.md)). **Upgrading:** optional; a mod without a config
  spec copies the template's and makes it its own.

## 0.6.1 — 2026-11-26, released with 0.7.0

- **The small controls of an ImGui panel**: `imgui::controls` draws a panel's text, marks and frames in one look, so
  a panel is built from them rather than drawn by hand. It has one line of text cut with an ellipsis, underlined
  ranges, pieces of text in their own looks wrapped as one text, the warning, error and info marks, the Reset and Undo
  icons, arrows, a control's frame, outlines, a button's frame, the selected bar, a row under the ray, a tag, where
  a popup opens, buttons in four looks, an icon button, the switcher, a dialog with its buttons, the slider, which
  the trigger drags and the arrows and the pointing hand's thumbstick step, read by the framework, the stepper, the
  dropdown with its list of options, and the text input, typed on the framework's keyboard, which writes as it is left
  or, live, as it is typed, and keeps a live text through a physical keyboard's Escape. A list is built of rows as
  wide as its rows whether or not its scroll bar shows, with section headings and headings that fold, which show the
  counts of what they hide, and a tree of rows set in by their levels, with their arrows, tags, counts and dots, and
  rows of groups.
  `controls::get().setStyle` sets their colors by role and their sizes; the defaults are the framework's green
  ([controls README](../src/core/imgui/controls/README.md)).

## 0.6.0 — 2026-11-26, released with 0.7.0

- **The game RE is CommonLibF4VR's**: the framework has no game addresses of its own. `F4VROffsets.h`,
  `MiscStructs.h`, `BSFlattenedBoneTree.h` and `CollisionLayers.h` are gone, and the `f4vr::` helpers that were
  engine facts are CommonLibF4VR members: the VR settings (`RE::VRSettings`: left-handed mode, the Pip-Boy's
  placement...), the scene graph helpers (`RE::NiNodeUtils`), actor queries (`Actor::IsSwimming`,
  `IsInActiveCombat`, `GetFacingAngleTo`...), the bone tree and its bone names, the VR room rotation and render
  camera, and the call sites mods hook (`RE::VRHookSites`). CommonLibF4VR marks each address with how it is known
  to work on VR. The helpers that are the framework's own (`isInPowerArmor`, `getEquippedWeapon`, `startCombat`,
  the `.nif` loading) keep their names. **Upgrading:** replace each removed name by its row in the
  [migration table](tech/f4vr-to-commonlib-migration.md).
- **The framework's own VR keyboard replaces SteamVR's**: while ImGui edits a text field on an interactive canvas, the
  framework shows a keyboard under that canvas, typed with the rays of both hands at once, on every runtime
  (OpenComposite and xrizer, which have no keyboard of their own, too). It has QWERTY with digits, symbols and accented
  letters, a line that shows the field's text, where a press puts the caret, Enter for a multiline field, and Done.
  The player moves it with the world-move binding, and it keeps that place beside the canvas for the session
  ([VR keyboard](tech/vr-keyboard.md)). `imgui::keyboard()` has its style (`setStyle`), the binding that closes it as
  Done does (`setCloseBinding`, a mod's Back) and `isOpen()`. **Upgrading:** nothing to call for typing; a mod whose
  Back steps its menu skips that while `isOpen()`, and gives its Back as the close binding.
- **devbench drives the VR keyboard**: every mod's tool has a `keyboard` action, which reports the keyboard, its
  keys and the hands on it, and presses a key as a pull does. The tool's `contract` is 6.
- **Papyrus through CommonLibF4VR**: the framework calls scripts and binds natives through CommonLibF4VR's VM
  ([Papyrus](../src/core/game/README.md#papyrus)), whose `DispatchStaticCall` / `DispatchMethodCall` now work on VR, and
  natives can take a `ScriptObject`. `f4vr::callPapyrusGlobalFunction(script, function, args...)` calls a global
  function. The `f4sevr/` folder, the F4SE VR SDK's Papyrus layer, is gone.
  **Upgrading:** a `PapyrusGatewayBase` subclass passes its arguments to `executePapyrusScript("Fn", args...)` instead
  of an `F4SEVR::VMArray`. A mod that includes an `f4sevr/` header moves to CommonLibF4VR with the
  [migration table](tech/f4sevr-to-commonlib-migration.md#papyrus); `BSFlattenedBoneTree`'s bone names are
  `RE::BSStringPool::Entry*`.
- **The Mods Config FO4 VR client closes the menu**: `closeMenu()` closes it as the player's Exit does, which asks
  first while the shown mod has unsaved changes, and `closeMenu(true)` drops them. The header is API version 2; on an
  older menu the call does nothing.
- **Mods Config FO4 VR shows a setting another mod overrides**: the client tells the menu every session override of
  a setting of the mod's config file, who set it and to what, so the menu says why a change of it does nothing. No
  code of the mod's; one with overrides of its own adds them with `addOverrides`. `ConfigBase::getConfigOverrides(section,
  key)` gives every owner's override of one key, the one that applies first.
- **`TomlEditor::remove` removes a table, and the sections it empties**: a path to a table takes all of its lines,
  its values and the `[header]` of it and of the sections under it, as a key's are. A section or a table of dotted
  keys that a removal leaves with no keys now goes too, with its `[header]`, up to the root. **Upgrading:** a caller
  that wants an emptied section kept sets a key back in it.
- **`TomlEditor::set` sets a table written as a section**: a `[header]` table or a table of dotted keys set to a
  table keeps its form, its keys set in place and the ones the new table lacks removed. It was refused before, so a
  color, a transform or a binding a file has as a section could not be saved.

## 0.5.1 — 2026-11-13
- **An activation sphere can show its bindings' icons**: a third visual, the icons of the bindings that fire the
  gesture (the binding prompt icons of `vrui`), in a row facing the player. `sShowBindingIcon` says when (the
  visibility values, `never` by default), `sBindingIcons` which bindings (`inside` by default: those whose hand is
  in the zone; or `all`, `primary`, `secondary`), `tBindingIcon` where (x right, y up, z toward the HMD from the
  zone's center; its scale is each icon's size) and `cBindingIconColor` the tint. With `sShowIcon = "never"` the
  icons take the icon's place. **Upgrading:** a mod that builds its sphere's `Frame` itself sets `.showBindingIcon`
  and `.bindingIconStyle` to show them; the `onFrameUpdate(node, config, ...)` overload sets both.
- **`TomlEditor::remove` takes a key out of a TOML file**: the lines its value is written on go, and every other
  byte stays. It is checked as a set is: the document has to be the old one less that key, so a key that shares its
  line with another, as in an inline table, is refused. A key the file does not have is already removed.
- **An activation sphere lights while Mods Config FO4 VR's menu points at it**: while the ray is on a row of the
  section `loadWandActivationConfig` read it from, the sphere is drawn as `showZone` draws it, at the zone's true
  size. A zone's row lights it only while that zone is the one in use, in power armor or not. The client header's
  `subscribeToPointing` and `isPointedAt` tell a mod the same for its other items. **Upgrading:** a mod that builds
  its sphere's `Frame` itself sets `.config` to the sphere's config; the `onFrameUpdate(node, config, ...)` overload
  sets it.
- **Unit tests in a mod**: the framework defines the pieces of a Catch2 test executable for the project that adds
  it, when the project has `catch2` in its `vcpkg.json`: `F4VRCommon::test_main`, `F4VRCommon::test_no_game` for
  an executable linked with the framework and no game, and `f4cf_discover_tests_by_folder`, which starts each
  test's CTest name with its folder and an optional `PREFIX` node, so the VS Code Testing panel shows them as a
  tree. The framework's own tests, built with a mod's, are under a `framework` node. `mod-template/` has them
  set up, a plain and a linked executable with an example each, run by its CI. See
  [Unit tests in a mod](mod-tests.md). **Upgrading:** optional; a mod that wants them copies the template's
  `tests/`, `catch2` in `vcpkg.json`, the `MOD_BUILD_TESTS` block of `CMakeLists.txt` and the `cmake.ctest.*`
  settings of `.vscode/settings.json`.
- **A reload of a config file that did not change parses nothing**: the parse of the content the mod last loaded or
  saved is kept and copied, so a Mods Config FO4 VR preview that is discarded, and every clear of an override, reads
  the file but no longer parses it. A preview dragged through its saved value costs about half.
- **perf times the ImGui canvases' and the vrui panels' frame end**: `imguiCanvases`, with its placing, pointer,
  ImGui frame, the mod's `content`, texture writes, draw data copy and quads under it, and `vruiPanels`, each under
  `frameEndCallbacks`, so a mod sees what its panel costs the frame beside its own update.
- **devbench saves the ImGui canvases as a PNG**: every mod's tool has a `snapshot` action, which writes the
  texture its ImGui canvases are drawn into, a dedicated panel's own or the shared atlas, without stalling a frame.
- **devbench's `input` action reads the controller input a mod suppresses**, each owner's and the union, in place
  of the `input.suppression` event, which the ImGui pointer fired each time its ray came onto a panel or left it.
  **Upgrading:** a client that read the event calls the action. The tool's `contract` is 5.
- **Controller-direction movement with the offhand controller held reversed**: `f4vr::WandMovement::alignTo(key,
  worldForward)`, called each frame, inverts the offhand stick the game reads while the offhand controller points
  more than 90° away from the forward the mod passes, as when it holds a flashlight in an overhand grip. Built on
  `VRControllersSuppress.setAxisInverted(key, hand, axis, inverted)`, an owner-keyed axis inversion beside axis
  suppression, which devbench's `input` action lists as `invertedAxes`.
- **The thumbstick's prompt icon has its L or R inside**: the controller's letter sits in the stick's ring,
  where its knob was, as the game's own prompts draw it, and the small L or R circle over its top left is
  gone; the other buttons keep theirs. **Upgrading:** re-copy the `*thumbstick*.dds` icons of
  `Textures\MyMod\f4cf\bindings\` from `mod-template/`.
- **A Mods Config button opens the dev layout file**: the mod's client has the function `openDevLayoutFile`,
  which opens the VR UI dev layout's file on the desktop, for a config spec's `CallNativeFunction` button.
- **A text panel row can end on the right edge**: a `'\v'` (`vrui::TEXT_PANEL_RIGHT_TAB`) in its text or
  spans moves the rest of the row to the panel's right edge, at least a space past what precedes it, so a
  label and its value or binding prompt sit on either side of one row.
- **A text panel scales its images**: `UITextPanel::setImageScale` multiplies every image span's height,
  and the dev layout tunes it live as `Img:(scale)` on the panel's line.
- **devbench actions of a mod without a frame update run on the game thread on Fallout 4 VR**: they go
  through devbench's own main-thread queue, as F4SE's task interface runs tasks on worker threads there.
  F4SE's queue stays the fallback for a devbench without that queue.
- **An edit a mod's UI hands to Mods Config FO4 VR costs no reload**: its change comes back marked
  `handedOver` (client header of Mods Config FO4 VR), and the live preview records the override without
  reloading the config, so the mod can hand over a value every frame. `setConfigOverrides` and
  `clearConfigOverrides` take `reload = false` for the same, and a set no longer parses the file.
  **Upgrading:** a mod applies a value in its own config before it calls `setPendingValue`, as the change
  no longer reloads the config for it, and no config-changed subscriber is told of it.
- **Activation spheres have their own player guide**, [`activation-spheres.md`](activation-spheres.md),
  and [`input-binding.md`](input-binding.md) keeps the binding alone. **Upgrading:** a mod's docs that link
  `input-binding.md#activation-spheres` link `activation-spheres.md` instead.
- **A held thumbstick scrolls faster**: an axis push (`check()` of an axis binding, `isAxisPressed`,
  `isThumbstickPressed`, `getAxisPressedDirection`, `getThumbstickPressedDirection`) steps at once on a fresh
  push, repeats first after `max(cooldown, 0.35s)`, then every `cooldown`, halved after 1s and quartered after
  2.5s of holding. A binding's `accelerate = false` (the `accelerate` parameter of the calls) keeps the repeat
  at `cooldown`. **Upgrading:** the feel changes with no code change: a quick second flick within the cooldown
  now steps, a flick shorter than 0.35s is one step where it could be two, and a long hold speeds up; a push
  past the threshold on both components reads as the larger one, which only a threshold under 0.71 allows.

- **Asset paths of the Data folder**: a texture or nif path can be written from the Data folder, as
  `Textures\MyMod\f4cf\activation-icon-hand.dds`, which `resolveTexturePath` and `resolveNifPath` try after the
  path as given. `mod-template`'s config and the docs write `sIcon`, `sSphereNif` and `sSphereTexture` so, as
  Mods Config FO4 VR's choices of the framework's files write them; the short `f4cf\...` form still resolves.
  **Upgrading:** a mod whose config sets `sIcon` writes it in this form, or its row in Mods Config FO4 VR is
  invalid until the player picks an icon.
- **A binding of the stick moved**: an axis binding's `direction` can be `any` (also `move`), `updown` or
  `rightleft` (`vrcf::Direction::Any`, `UpDown`, `RightLeft`), which fires on a push past the threshold in
  any direction it accepts. It is for a binding that names the stick to walk, aim or adjust with, whose
  analog value the mod reads from the binding's hand, and its prompt shows the stick with arrowheads around
  its rim, so it never reads as a push or a click. **Upgrading:** re-copy `Textures\MyMod\f4cf\bindings\`
  from `mod-template/` for the six new `<side>-thumbstick-{move,updown,rightleft}.dds` icons; a mod that
  switches over `vrcf::Direction` has three more values, which the getters of a pushed direction never return.

## 0.5.0 — 2026-10-29

- **A binding of any hand**: a binding's `hand` can be `any`, which fires on whichever controller works
  it. `VRControllers.check(binding, hand)` asks whether a binding fires on one hand, for an input of the
  hand that points at a UI, and an activation sphere takes `any` as the hand in its zone.
- **Boxed vrui containers**: `UIContainer::setBoxStyle` draws a panel's chrome (background, border,
  rounding) around the elements a container lays out, with the style's padding inside it, so several
  panels read as one box, such as a two-line label beside a binding's icon.
- **Mods Config FO4 VR client**: `ModBase` connects every mod as a client of [Mods Config FO4 VR](https://github.com/ArthurHub/F4VR-Mods-Config)'s
  native API at `kPostLoad`, under `Settings::name`, when the menu is installed, so the mod's config spec is
  matched to it. A mod adds its functions, states, choice options, quick launch entries and menu-event
  handlers to `mods_config::api::ModsConfigFO4Client::get()` of the vendored client header, in C++, at any
  time, and opens the menu at its page; `Settings::modsConfigClient = false` opts out, and
  `Settings::modsConfigMinVersion` refuses a Mods Config FO4 VR whose API is older than the mod needs. **Upgrading:** a mod that registers a client of its own
  under its name opts out, or uses the framework's handle.
- **The config file's path for Mods Config FO4 VR**: the mod's client answers the `configFile` state with the
  path of the config file the mod loaded, so a config spec's file that names it in `pathFromClientState`
  follows a mod that switches its file at runtime (`switchConfigFile`), as FRIK does for Fallout London VR.
- **Config subscribers of keys**: `subscribeForConfigChangedEvent` takes a list of config keys, a value or a
  whole section or table, and calls its callback only for a load that changed one of them, with the ones
  that did, whatever made the load: the file, an override or `reload()`. A mod does there what more a value
  needs to take effect.
- **Mods Config FO4 VR live preview**: a `live` setting of a mod's config spec that is kept in the mod's own
  config file is previewed with no code of the mod's, as a session override under the owner `ModsConfigFO4VR`,
  which a discard and a Save clear. A mod's own handlers are told each change and each Save too
  (`subscribeToChanges`, `subscribeToSaves`).
- **TOML config**: `ConfigBase` loads a TOML file in place of an INI, through toml++. A save changes only
  the values in the file and keeps its comments and layout (`common::TomlEditor`), and does not write a
  file that already holds them. A value given as text, by a session override, devbench `set` or a save,
  takes the type the file has for the key. A file that is not TOML, as one a player is in the middle of
  editing, is logged with its line and what is wrong at it, and is never written over: the values loaded
  before it stay, and before any were the embedded default's apply. A section and a key are TOML dotted
  keys, so a value in a nested table is saved, overridden and read by its path: `hand.x` is x in
  `[Main.hand]`. **Upgrading:**
  - Ship the default config as `<Mod>.toml` (embedded as RCDATA as before), and pass a `.toml` path.
    A player's `<Mod>.ini` moves to it by itself: on a load with no `<Mod>.toml`, the INI beside it is
    written as `<Mod>.toml` at version 0, each value read as the mod read it, by SimpleIni's getter of
    the type the default has for the key, and is then updated as any older version. Ship the TOML at
    `iVersion = 1` or above, and move what it changed from the INI (a renamed key, a string that is now
    an array) in `updateConfigToLatestVersionCustom` from version 0. The INI is kept as
    `<Mod>_backup_v<N>.ini`, and the version 0 file as `<Mod>_backup_v0.toml`.
  - `loadIniConfigInternal(const CSimpleIniA&)` is `loadConfigInternal(const toml::table&)`: read a value
    as `config[section][key].value_or(default)`, and pass the table to the readers
    (`getTransformValue(config, ...)`, `getInputBindingValue`, `loadWandActivationConfig`, ...).
  - `saveIniConfigInternal` is gone: override `save()` and write the values with one `saveConfigValues`.
    Each save reads and writes the whole file, so save values together: `saveConfigValues` takes the keys
    of one section, or `config::ConfigEntry` values of any sections, in place or as a list made at runtime.
  - `_iniFilePath` and `stopIniConfigFileWatch` are private: a mod that moves to another config file at
    runtime calls `switchConfigFile(path)`, which stops the watch, loads the new file and watches it.
  - Renamed: `saveIniConfigValue(s)` → `saveConfigValue(s)`, `getIniFilePath` → `getConfigFilePath`,
    `loadIniConfig` → `loadConfig`, `subscribeForIniChangedEvent` / `unsubscribeFromIniChangedEvent` →
    `subscribeForConfigChangedEvent` / `unsubscribeFromConfigChangedEvent`, `readIni*Value` → `read*Value`,
    `applyIniConfigWithOverride` → `applyConfigWithOverride`, `INI_SECTION_DEBUG` → `CONFIG_SECTION_DEBUG`,
    `config::IniValue` / `IniKey` / `IniOverride` → `ConfigValue` / `ConfigKey` / `ConfigEntry`, and
    `config::IniReaders` → `ConfigReaders`.
- **`[Debug]` lists are TOML arrays**: `aDumpDataOnce = ["skelly", "perf"]` in place of
  `sDumpDataOnceNames`, and `aDebugDrawDisabledChannels` in place of `sDebugDrawDisabledChannels`.
  `aAddItemsOnce` in place of `sAddItemsOnceNames` is an array of requests, each a table
  (`{ op = "print", category = ["weapons", "armor"], keyword = "laser" }`), so one edit can run
  several operations. A request that is not valid is logged with the key that is wrong, and then
  none of them runs. `ConfigReaders::getStringListValue` reads an array of strings. **Upgrading:**
  - Rename the three keys in the mod's TOML, as the template has them, and bump its `iVersion`:
    the old values are not moved.
  - `consumeDebugAddItemsOnce` returns a `toml::array`, and
    `f4vr::DebugInventory::iterateObjects(std::string_view)` is
    `iterateObjects(const toml::array&)`, with `parseRequest` for one request.
- **Transforms are TOML tables**: a `t` value is `{ pos = [x, y, z], rot = [heading, roll, attitude],
  scale = s }` (rotation in degrees), each key optional, in place of the text
  `"x,y,z;heading,roll,attitude;scale"`, which is no longer read. A misspelled key or an array that is
  not three numbers is logged and the default applies. `DebugAdjuster` saves the table. The INI import
  writes a player's transform text as the table, for a key the shipped TOML has as a transform, so it is
  carried as any value. **Upgrading:** write the transforms of the mod's TOML as tables, as the template
  has them.
- **Bindings are TOML tables**: a controller binding is a `k` value, `{ hand = "offhand", type = "tap",
  button = "grip" }`, with `duration`, `suppress` and `modifier = { button, hand }` optional, and
  `{ hand, type = "axis", direction, axis, threshold }` for a thumbstick or an axis, in place of the line
  `"offhand tap grip"`, which only the INI import reads now. `{ type = "none" }` disables one. Every key and
  word is checked, and the warning names the one that is wrong. `vrcf::inputBindingTomlText` writes a
  binding as its table, for a UI that rebinds. The INI import converts a player's binding line into the
  table, and matches an INI key to a TOML key of another type prefix (`sOpenButton` to `kOpenButton`), so
  a binding renamed with its prefix keeps the player's value. A table saved or migrated keeps the order its
  keys are written in. **Upgrading:**
  - Rename the mod's binding keys from `s` to `k` and write them as tables, as the template has them.
    An activation sphere's are `kPrimaryBinding` / `kSecondaryBinding`, and `[Debug]` has
    `kDebugDrawToggleBinding` (not moved from `sDebugDrawToggleBinding`).
  - `DebugSection::drawToggleBinding` is a `vrcf::InputBinding`.
- **A caller of the time values were text still sets them**: a session override, a save and devbench `set`
  of a binding take its line (`"offhand tap grip"`, `"none"`) and write it as its table, and an override,
  its clear and `getConfigValue` of a key the file does not have reach the one key beside it with another
  type prefix (`sOpenButton` for `kOpenButton`, `config::keyWithOtherPrefix`), so a mod that overrides
  another's binding by its old key and text keeps working.
- **Hand poses are TOML tables**: an `h` value is `{ thumb = [prox, mid, dist, splay], index = [..],
  middle = [..], ring = [..], pinky = [..], palm = [pitch, yaw] }`, a finger or the palm left out being
  zeros, in place of the 22 numbers of `"p,m,d,s;...;pitch,yaw"`, which only the INI import reads now.
  `DebugAdjuster` saves the table. The INI import converts a player's pose into the table, for a key the
  shipped TOML has as a hand pose. **Upgrading:** write the hand poses of the mod's TOML as tables.
- **Colors are TOML tables**: a color is a `c` value, `{ rgb = [r, g, b], alpha = a }`, each a whole
  number in 0..255, read by `getColorValue` in place of the text `"r,g,b,a"`. A key left out keeps the
  default's channels, so `{ alpha = 60 }` changes only the opacity. An activation sphere's look is
  `cSphereColor`, `cIconColor` and `aSphereFalloff = [center, rim]` in place of `sSphereColor`,
  `sIconColor` and `sSphereFalloff`. **Upgrading:** rename those keys in the mod's TOML and write their
  values in the new form: a player's value of an old key is not moved.
- **A binding that is not valid says why**: the warning names the word that is wrong and the words that
  fit there (`'thumbstik' is not a button, one of trigger, grip, ...`). Nothing on a line is skipped any
  more: a duration or threshold that is not a number, a word past the end of the line, and a second
  modifier or suppress make it invalid, where they were dropped, and the mod's default applies.
  **Upgrading:** `vrcf::parseInputBinding` returns `std::expected<InputBinding, std::string>`; code that
  stored it in a `std::optional` takes the value when there is one.
  - `updateIniConfigToLatestVersionCustom` is `updateConfigToLatestVersionCustom(currentVersion,
    latestVersion, const toml::table& old, common::TomlEditor& latest)`. The generic migration carries a
    value only into a key of the same type (an integer into a float too): one whose type changed is left
    to it.
  - `setConfigOverride(s)` return `std::expected<void, std::string>`: a value that is not of the type
    the file has for the key is refused, with the rest of its set, and the error says why. An override is read back as it applies
    (`getConfigValue`, `getConfigOverrides`, devbench `config`): `no` over a bool is `false`.
  - `ConfigBase.h` no longer includes SimpleIni, and with it Windows' `min` / `max` macros: write
    `(std::min)(a, b)`.
- **A binding prompt has an icon for every binding**: the binding icons are drawn again in one style, by
  `tools/gen_binding_icons.py`: the button as the controller prints it, an L or R circle over its top left
  for the controller, and a solid mark over its bottom left for how it is worked (a clock for a long press,
  an arrow down onto a bar for a hold, 2x for a double press, an arrow up off a bar for a release, ripples
  for a touch). A touch, a release and a double press have their icons, the thumbstick is held and long
  pressed, a thumbstick push has its direction's arrow, a pull of the trigger or the grip axis is that
  button, and a chord is its two icons with " + " between them (`vrui::bindingIconPaths`). Every icon is
  80 px tall with the button in its middle, so a prompt draws every button at one scale. Only the system button falls back to words. **Upgrading:** re-copy
  `Textures\MyMod\f4cf\bindings\` from `mod-template/`: the icons a mod has are replaced, and the new ones
  are what `bindingIconPath` now names (`left-thumbstick-up.dds` for a push, where it was
  `left-thumbstick.dds`).
- **TOML editing**: `common::TomlEditor` sets values in the text of a TOML file and keeps every other
  byte (comments, blank lines, key order, how the other values are written), which toml++'s own writer
  doesn't. The framework depends on toml++, compiled once into it: **Upgrading:** add `"tomlplusplus"`
  to your mod's `vcpkg.json`.
- **vrui rotation**: an element takes a rotation relative to its parent (`UIElement::setRotation`),
  and everything under it turns with it. On a root it is relative to the attach node, so a UI no
  longer has to face the way its node faces. The dev layout tunes it live as `Rot`.
- **vrui on the offhand**: `UIManager::attachPresetToOffhandWandTop` and
  `attachPresetToOffhandWandRight` attach a UI to the offhand controller, as the primary wand's top
  and left presets do for the primary hand. `attachPresetToOffhandWrist` lays a UI on the inner
  wrist and keeps it on the forearm as the arm moves, when an arm is drawn at the controller (FRIK).
- **vrui in the world**: `UIManager::attachPresetToWorldAtHMD` puts a UI where the HMD is and leaves
  it there, so it stays in the world while the player walks and turns. `recenterWorldElement` puts
  it where the HMD is now, back in front of the player. Given a distance, the preset does that by
  itself when the player walks further than that from the UI.
- **vrui finds the finger**: the fingertip that presses a button is read from the player's skeleton,
  and either hand can press: a UI on a hand is pressed by the other hand, any other UI by the nearer
  finger, and the hand that presses points and gets the haptic. Without a hand drawn at
  the controller, the controller presses the button and a small gold sphere marks where.
  `[Debug] bVRUIShowFingerTip` shows the sphere on the fingertip too. `f4vr::Skelly` maps the
  skeleton's bones by itself, so its fingertip and bone reads no longer need `initBoneTreeMap`
  called first, and its fingertip is 2.0 units past the last finger bone, up from 1.8.
- **vrui points the hand**: the hand whose finger is near a button is pointed through FRIK's API by
  the framework, under the tag `<mod name>_UI`, so a mod with a vrui UI no longer writes an adapter
  for it. With FRIK's second API table (FRIK 0.79) the pose is set a little above the default
  priority, to win over a pose the mod itself holds on that hand.
- **vrui presses from the front**: a finger interacts with a button only when it comes to it from
  in front of the button's face while the player looks at the button. A hand behind a UI, or near
  a UI the player does not look at, no longer points and cannot push a button, and a hand that
  comes out from behind a UI points only once its finger turns back toward a button. A hand that
  points keeps pointing while its finger is near a button, so it holds the pose between presses.
  A button is pushed only by a finger that crossed its face from the front, so a finger coming up
  from behind a button no longer moves it.
- **vrui updates itself**: `ModBase` runs the UI manager's frame update after the mod's
  `onFrameUpdate()`, while the player is loaded, so a mod no longer calls it. A press handler then
  runs after the mod's frame. A mod that needs the UI updated at a certain point of its frame calls
  `g_uiManager->onFrameUpdate()` there, and the framework skips its own call in that frame.
- **vrui dev layout by a flag**: the dev layout is turned on with `[Debug] bVRUIDevLayout`, with
  nothing for the mod to call, and keeps its lines in `<mod>_DevLayout.ini` beside the mod's INI, a
  section for each attached root. The lines of a detached root stay, so what was tuned on a screen
  is still there after going to another screen and back.
- **imgui pointer**: an ImGui canvas can be operated. `Canvas::setInteractive` and
  `UIImGuiPanel::setInteractive` make a wand's ray the pointer of the canvas and its trigger the
  mouse button, so buttons, checkboxes, sliders and lists work as ImGui does them. One hand owns the
  pointer at a time: the one that pressed last, and the primary hand before either has.
  `imgui::pointer()` is that pointer: `state()` says what it does, and `setHands` limits pointing to
  one hand. While the pointer is on a canvas its ray is drawn, up to a set length and with a fade at
  both ends, and a mark with a border on the canvas, over the panels and not hidden by the world.
  The ray of the other hand is drawn fainter, and with no mark, while it is on a canvas too.
  `setStyle` takes a `PointerStyle`: where the ray is on the hand and the whole look, or the look
  turned off for a mod that draws its own.
- **imgui pointer hides the wand**: while a hand's ray is on an interactive canvas, its whole wand is
  hidden from the game and from other mods, so a pull of the trigger on a canvas fires no weapon. A
  press that began on a canvas stays on that canvas and stays hidden from the game until the trigger
  is released, also when the ray slides off the canvas or the canvas is hidden. A trigger that is
  already down when the ray comes to a canvas stays the game's until it is released.
- **imgui pointer scrolls**: the thumbstick of the hand that owns the pointer is ImGui's mouse wheel,
  so a list or a child window that is longer than its room scrolls while the ray is on it, and the
  player does not move. `PointerStyle::scrollSpeed` is the speed at a full push, in lines of text a
  second.
- **imgui content has ImGui's padding**: the zero padding and border of the canvas window no longer
  reach what the content opens. A combo's list, a popup, a dialog and a bordered child window have
  ImGui's own window padding and border, where they had none, so the content of a bordered child
  moves in by that padding.
- **imgui dedicated panel**: `UIImGuiPanel::setDedicated` and `Canvas::setDedicated` are for the one
  large panel that is a mod's whole UI. It has a texture of its own size in place of a part of the
  shared atlas, so it keeps 48 pixels per vrui unit up to 4096 pixels a side, where a panel in the
  atlas is scaled down past 1024. While it is shown it is ImGui's display, so a combo's list, a
  popup and a dialog that its content opens stay inside the panel, and a dialog is centered on it.
  ImGui has one display, so while a dedicated panel is shown it is the only canvas the mod draws.
  The atlas texture is now created when a canvas is first drawn into it, so a mod with only a
  dedicated panel does not have it.
- **imgui curved panel**: `UIImGuiPanel::setCurveRadius` bends a panel toward the player, around a
  cylinder of that radius whose axis runs along the panel's height in front of its middle
  (`CanvasPlacement::curveRadius` for a canvas placed by hand). With the radius as the distance the
  panel stands at, its sides are as far from the player as its middle and face them, so a wide panel
  reads the same all over. The pointer meets the panel where it is drawn, and the dev layout tunes
  the radius live as `Curve`.
- **vrui in the world moved by the player**: `UIManager::setWorldMoveBinding` lets the player move a
  UI that stays in the world. They point at it and work that binding on the hand that points, and the
  UI moves and turns with the hand, kept level, until the binding's button is released. It follows the
  hand smoothly, which steadies the hand's shake: `setWorldMoveSmoothing` is how smoothly. It stays
  there until `recenterWorldElement` or the recenter distance puts it in front of the player again. A
  UI is moved by a ray on it, which an interactive `UIImGuiPanel` tells vrui of by itself. The move
  takes hold when the binding fires, so with a long press a short press of the button is the mod's
  to use.
- **config color**: `ConfigBase::getColorValue` reads a color from the INI, written as `r,g,b` or
  `r,g,b,a` in 0 to 255, as `getTransformValue` reads a transform.
- **config loads one at a time**: a change of the INI on disk is loaded on the file watcher's
  thread and a session override on its caller's, and the two could run at the same time. A load now
  holds a lock from the read of the file to the last value set, so `loadIniConfigInternal` never
  runs twice at once, and the load that read the file last is the one whose values stay.
- **config tells its own save by the file's content**: the file watcher loads the INI only when it
  holds something else than the mod last loaded or saved. Before, the mod's save set a flag for the
  next event of the file, which could stay set after two saves close together, and the next change
  by someone else was then not loaded. A second write within 200 ms of another was dropped too, and
  is now loaded. A write that leaves the file as it was loads nothing.
- **config overrides at preview rates**: `ConfigBase::setConfigOverrides` and `clearConfigOverrides`
  set and clear several session overrides with one reload. A set no longer reads the INI from disk:
  it loads the file as the mod last loaded or saved it, so a value can be set many times a second
  while a setting is previewed. Only a key that becomes overridden is logged at the info level and
  is a `config.override` devbench event. A new value for a key that is already overridden is logged
  at the debug level, with no event. A clear reads the file, as before.
- **config subscribers on the game thread**: the callbacks of
  `ConfigBase::subscribeForIniChangedEvent` are called by `ModBase` at the start of the next frame,
  on the game thread and before the mod's `onFrameUpdate()`, so they can call into the engine. They
  are called once for all the loads of the values since the frame before, and for every kind of
  load: a change of the INI on disk, a session override set or cleared, `reload()`, and the load
  when a game session starts. Before, they were called on the file watcher's thread, and only for
  a change on disk.
- **config overrides have an owner**: a session override is set and cleared under the name of its
  owner, and an owner clears only its own. The devbench tool, another mod through the mod's API and
  the mod itself then override the same config and none removes another's. When two owners override
  the same key, the one that was set last applies, and when that one is cleared the other applies
  again. The devbench tool's owner is `devbench`: its `clear` drops only what its `set` made, and
  `overrides` says who set each.
- **render gradients**: a fill takes a color for each corner and blends between them
  (`PrimitiveDraw::addTriangle` and `addQuad` with a color per corner), so a gradient or a fade is
  one shape. Every vertex carries its color, so a change of color no longer starts a new draw call:
  the lines of a layer go out in one draw, its screen text in one, and its fills and world text in
  one for each texture.
- **render texture from pixels**: `render::Texture::fromPixels` makes a texture from RGBA pixels in
  memory, for an image that is no file the engine can load. It is drawn as a loaded texture is, by
  `PrimitiveDraw::addImage` and by `UIImagePanel::setImage`.
- **imgui images**: the content of a canvas draws a `render::Texture` with `imgui::image`, an item at
  the cursor as `ImGui::Image` is, and `imgui::addImage`, a rectangle of a draw list. The texture can
  be dropped while its panel is shown: the frame that draws it keeps it until it has been drawn.
- **imgui bold and italic**: the canvas font has a bold and an italic face beside its regular one,
  for a run of text in the content: `imgui::canvasFont(FontStyle)`. They are the embedded Roboto
  Black and Roboto Medium Italic, or a mod's own `<ModName>-Bold.ttf` and `<ModName>-Italic.ttf`
  beside its `<ModName>.ttf`.
- **imgui on Dear ImGui 1.92.9**: text of every size is sharp. ImGui rasterizes each size the first
  time it is drawn, at the supersample factor, where it used to resample one raster of the default
  size. Content pushes a size with `ImGui::PushFont(nullptr, size)`. The font texture ImGui keeps
  growing is created on the game thread and written by the render thread before each frame it draws.
- **imgui takes the keys of the game's window**: a focused `ImGui::InputText` in a canvas is typed
  with a physical keyboard, or with a keyboard overlay that sends keys to the game's window. The
  window's keyboard messages are handed to Dear ImGui's Win32 backend, and go on to the game as
  before.
- **imgui shows SteamVR's keyboard while a text field is edited**: what is typed on it is sent to the
  field as ImGui's keys and characters, Done leaves the field with its text, and the close button gives
  it back the text it had. The content calls `ImGui::InputText` as on a screen. While the keyboard is
  shown the pointer presses nothing. A runtime with no keyboard (OpenComposite, xrizer) is logged once,
  and its fields are typed with the keys of the game's window.
- **vcpkg baseline of 2026-09-09**: the framework and the mod template pin vcpkg `5cd4931b`, with
  fmt 12, spdlog 1.17, nlohmann-json 3.12, xbyak 7.28, cpptrace 1.0.4 and Dear ImGui 1.92.9, and
  pin no version in `overrides`. A mod still on the old `b4a3d89` baseline keeps building with its
  `overrides` of `cpptrace` 1.0.0 and `imgui` 1.92.9, and moves to the new one when it chooses.

**Upgrading**

- A mod that moves its `builtin-baseline` to `5cd4931b` may need two changes in its own code. fmt 12
  refuses `%z` and `%Z` for a `std::tm` at compile time (MSVC's has no `tm_gmtoff`): format a local
  time with its offset through `common::toDateTimeString`. nlohmann-json 3.12 converts a `json` to
  `std::optional<json>` by itself, so returning a `json` where an optional is expected is ambiguous:
  construct it, `std::optional<json>(value)`.
- The ImGui layer needs Dear ImGui 1.92.9: move the mod's `builtin-baseline` to `5cd4931b`, as the
  template has it, or on the old `b4a3d89` add `{ "name": "imgui", "version": "1.92.9" }` to its
  `overrides`.
- The ImGui layer needs Dear ImGui's Win32 backend: add `win32-binding` to the features of `imgui`
  in the mod's `vcpkg.json`, beside `dx11-binding`, as the template has it.
- ImGui's own API changed between 1.90 and 1.92 (its
  [changelog](https://github.com/ocornut/imgui/blob/master/docs/CHANGELOG.txt) has each change). For
  content code the usual ones: `ImGui::SetWindowFontScale(f)` becomes
  `ImGui::PushFont(nullptr, size)` and `PopFont()`, `PushFont(font)` takes a size (`0` keeps the
  current one), and a font's `FontSize`, `Ascent`, `Descent` and `FindGlyph` are on
  `font->GetFontBaked(size)`. `imgui::internal::loadCanvasFont` takes no raster scale.
- The embedded Roboto is Google Fonts' build, 2.137. Its line is shorter, and ImGui sizes a font by
  its line, so the text of an ImGui canvas is drawn 12.5% larger at the same `setFontSizePixels`:
  21.3 is now as large as 24 was. The text of vrui keeps its size, and kerns more pairs of letters.
- `vrui::UIModAdapter` is removed: delete the mod's adapter and its
  `g_uiManager->onFrameUpdate(&adapter)` call, which the framework now makes. A mod that keeps the
  call, to have the UI updated at a certain point of its frame, passes no argument.
  `vrui/UIModAdapter.h` is now `vrui/UIFrameUpdateContext.h`. A mod that poses the hands itself
  gives `g_uiManager->setHandPointingHandler(...)` a function that points a hand and releases it,
  in place of the adapter.
- A mod's own pressable element finds its finger with `UIElement::updateFinger`, which also reports
  it for the hand to point, in place of `getInteractionFingerTip` and
  `UIFrameUpdateContext::markAnyPressableCloseToInteraction`.
- `UIUtils::triggerInteractionHeptic` takes the hand to buzz: pass `true` for the primary hand.
- `vrui::UIDebugWidget` is removed. To mark a point in the world use the debug draw overlay
  (`debug::dd().sphere(...)`).
- `UIManager::enableDevLayoutViaConfig` is removed: delete the call, and add `bVRUIDevLayout = true`
  to the INI's `[Debug]` section while tuning. `ConfigBase::debugVRUIProperties` is removed with it,
  and a `[VRUI_DevLayout]` section left in an INI is no longer read.
- `render::FillTriangle` has a color for each corner, `colorA`, `colorB` and `colorC`, in place of
  `color`. `addTriangle` and `addQuad` with one color are unchanged.
- A `subscribeForIniChangedEvent` callback now runs on the game thread, at the start of the next
  frame, and also after a session override and `reload()`. Work it handed to the game thread can be
  done in it. A mod that sets a flag of its own in `loadIniConfigInternal`, to apply a reload in
  `onFrameUpdate()`, can subscribe instead. A mod that does not use `ModBase`'s frame update calls
  `notifySubscribersOfReload()` on its config in its own.
- `ConfigBase.h` is now `config/ConfigBase.h`: change the `#include` in the mod's `Config.h`. The
  class is as it was, in the `f4cf` namespace.
- `ConfigBase::setConfigOverride`, `clearConfigOverride` and `clearAllConfigOverrides` take the
  owner's name as their first argument. A mod's API that sets overrides for its callers passes the
  caller's name. `clearConfigOverride` returns whether the owner had the override, and
  `getConfigOverrides` returns a list of `config::AppliedOverride`, each with its owner, in place
  of a map.

- `f4vr::PlayerNodes` and `getPlayerNodes()`, deprecated in 0.4.0, are removed. Use
  `getVRPlayerNodes()`, which returns CommonLibF4's `RE::VRPlayerNodes`: the same table with
  camelCase member names, some of them corrected (e.g. `HmdNode` → `hmdNode`,
  `SecondaryWandNode` → `secondaryWandNode`, `unk750` → `equippedWeaponNode`).

## 0.4.1 — 2026-10-01

- **`f4cf::devbench`**: every mod gets its own [devbench](https://github.com/ArthurHub/devbench)
  tool, so an AI agent or a script can drive it in the running game over MCP or REST. `ModBase`
  registers it, named after the mod, with generic actions for health, the mod's state as of its
  last frame, session config overrides and every perf site as a tree per thread, read without
  the game thread; a mod adds its own
  actions with `devbench::addAction`, its state with `devbench::setStateProvider`, and publishes
  events with `devbench::emit`; the framework publishes its own for session loads, config reloads
  and overrides, and input suppression changes. Opt out with `Settings::devbenchTool = false`.
- **`f4cf::perf`**: `PerfMonitor` is replaced by sites. `F4CF_PERF_FUNCTION()` and
  `F4CF_PERF_SCOPE("label")` time a function or a block on any thread into a lock-free histogram
  (p50/p95/p99 within ~3%, no sample cap), and each site records the site it ran inside, so they
  nest into a tree with self time. Every read comes with the frame context of the same window:
  the frame interval, the budget at the headset's refresh rate, and the VR compositor's GPU time,
  late starts and reprojected frames. The framework times its own per-frame work, every
  controller-state poll of its own and overlay drawing in the
  Submit hook. Recording is off until `perf::setEnabled(true)`, which the
  devbench tool does on first use; the log level no longer turns it on. Without devbench, the
  `sDumpDataOnceNames` names `perf_reset` and `perf` start a window and log it as a table.
- **GPU time**: GPU sites and `perf::GpuTimer` time the GPU work a mod issues itself, from
  timestamps read back 1-3 frames later without waiting. The Submit host times every overlay layer
  this way, the shared setup and each draw callback by name, shown as a `gpu` tree in the perf
  report and as plots in a Tracy build. The host also names its drawing for frame capture tools
  (RenderDoc, PIX) while one is attached.
- **Tracy**: a `Tracy` build configuration next to Debug and Release, a Release build with the
  [Tracy](https://github.com/wolfpld/tracy) profiler client v0.14.1 in it. Every perf site is also
  a Tracy zone, each frame is marked, the frame interval and the compositor's timing of each frame
  are plots, and devbench events are messages, so the Tracy viewer shows the timeline, frame by
  frame and thread by thread. The client is on demand and listens on localhost only; the other
  configurations never compile it in. The mod template builds it with its `tracy` build preset.

**Upgrading**

- `common::PerfMonitor` is gone: replace `static PerfMonitor perf("Name");` and
  `const auto timer = perf.scope();` with `F4CF_PERF_FUNCTION();` (or `F4CF_PERF_SCOPE("label")`
  for a block) from `perf/Perf.h`. Debug logging no longer turns timing on and nothing is logged
  any more; read the sites through the mod's devbench tool (`perf` action).
- The `Tracy` configuration gets only what your `CMakeLists.txt` gives it: change the Release-only
  `$<CONFIG:RELEASE>` settings to `$<CONFIG:Release,Tracy>`, and repeat the `/Ob2` to `/Ob3` fix for
  `CMAKE_CXX_FLAGS_TRACY`, as the mod template does. Add a `tracy` build preset
  (`"configuration": "Tracy"`) to build it. Configuring now downloads Tracy's source once;
  `-DF4CF_WITH_TRACY=OFF` drops the configuration and the download.

## 0.4.0 — 2026-09-25

**Rendering in VR, built into the framework.**

- **`f4cf::render`**: one shared OpenVR `Submit` hook that every framework overlay draws through,
  with lines, filled triangles, game-texture images and text in an embedded Roboto
  distance-field font. It can capture the engine's scene depth so overlays are hidden behind world
  geometry instead of always drawing on top ([design](tech/scene-depth-occlusion.md)).
- **`f4cf::debug`**: an in-world debug-draw overlay (shapes, labels, and a watch table in front of
  the HMD) for seeing what a mod is doing live ([design](tech/debug-draw-overlay.md)).
- **vrui panels**: UI elements drawn by the primitive renderer instead of one NIF per button:
  `UITextPanel`, `UIImagePanel`, `UIButtonPanel`, `UIToggleButtonPanel` and
  `UIMultiStateToggleButtonPanel`. They size themselves to their content, wrap text, share one
  panel style, and can show controller prompts generated from the actual input binding.
- **`f4cf::imgui`**: Dear ImGui windows drawn as world-space panels that fit into vrui layouts
  (`UIImGuiPanel`). Controlled by the `F4CF_WITH_IMGUI_UI` build option (on by default).
- **Activation spheres**: `WandActivationSphere` is now driven by a `WandActivationConfig` loaded
  from one INI section: a zone with an optional power-armor variant, two bindings, suppression you
  opt into per binding, configurable haptics, and a visual shown never / always / when inside /
  when available. The visual is a single mesh styled at runtime (preset + per-value overrides),
  and a zone can also be marked by an icon.
- **Player turning**: `f4vr::PlayerRotation` snap/smooth-turns the player the way the game's VR
  comfort settings say, even where vanilla turning is taken away ([design](tech/vr-player-rotation.md)).
- **Game-state helpers**: actor range and projectile queries, Havok collision layers, actor
  perception / combat / light-level access, live light refresh entry points, and
  `getVRPlayerNodes()` typed by CommonLibF4.
- **Input**: `VRControllers.setControllerStateAdjuster()` lets a mod correct the polled controller
  state when another mod remaps it for every reader (e.g. ROCK's trigger remap).

**Upgrading**

- Assets the framework ships now live in an `f4cf` folder inside the mod's own folders (sphere
  visuals, binding prompt icons, shared vrui icons). Re-copy them from `mod-template/`.
- The per-look sphere NIF variants are replaced by one mesh plus an `sSphereStyle` preset.
- A mod using `f4cf::imgui` must declare `imgui` (feature `dx11-binding`) in its own `vcpkg.json`.
  The mod template already does.
- **Deprecated, removed in 0.5.0:** `f4vr::PlayerNodes` and `getPlayerNodes()`. Use
  `getVRPlayerNodes()`, which returns CommonLibF4's `RE::VRPlayerNodes`. That struct is the same
  table, but its member names are camelCase and some are corrected (e.g. `HmdNode` → `hmdNode`,
  `SecondaryWandNode` → `secondaryWandNode`, `unk750` → `equippedWeaponNode`).

## 0.3.0 — 2026-07-02

**Configurable input, haptics, and in-game tuning.**

- **License**: relicensed from MIT to **GPL-3.0-or-later**, and `mod-template/` along with it.
- **CommonLibF4VR types throughout**: the framework no longer uses F4SEVR's `Forms.h`. All
  game types are CommonLibF4VR `RE::` types.
- **Input bindings**: `InputBinding` + `VRControllersManager::check()` evaluate a binding
  described as data (hand, tap / press / long-press / double-press, button or axis, cross-hand
  modifier), parsed from a readable INI string ([guide](input-binding.md)).
- **Input suppression**: `VRControllersSuppressor` hides chosen buttons and axes from the game
  and other mods while a gesture owns them.
- **Haptics**: `VRControllersHaptic` with a library of named haptic patterns.
- **Interaction and state helpers**: `WandActivationSphere` (a proximity zone for gestures) and
  `EquippedWeaponHandler` (tracks equipped-weapon changes).
- **Config**: `NiTransform` and hand-pose INI values, INI change subscriptions, and
  session-only value overrides.
- **Debugging**: `DebugAdjuster` for tuning transforms, hand poses and INI values in-game with the
  controllers, `DebugInventory` for adding items in bulk, `PerfMonitor` for profiling hot paths,
  and a guide to the `[Debug]` settings ([guide](debug-config.md)).
- **vrui**: elements sized from their real texture dimensions, a disabled state, and atlas
  pack/unpack tools in `nif-tools`.
- **Main loop**: early and late frame-update hooks, so a mod that moves the body (FRIK) can run
  before the others.
- **Build**: moved to Visual Studio 2026, with CI build and maintenance workflows.

## 0.2.0 — 2025-11-27

**A reusable library with a mod template.**

- Built on **CommonLibF4VR** instead of CommonLibF4.
- A CMake target that a mod adds with `add_subdirectory(...)`, rather than a DLL.
- **`ModBase`**: the shared plugin lifecycle (`onModLoaded` / `onGameLoaded` /
  `onGameSessionLoaded` / `onFrameUpdate`) on a common main-loop hook, with exception handling.
- **`mod-template/`**: a starting point for a new mod.
- **vrui**: a multi-state toggle button, and layout values read from config so a UI can be tuned
  without rebuilding.

**Upgrading**

- Everything moved under the `f4cf` namespace (`f4cf::f4vr`, `f4cf::vrcf`, `f4cf::vrui`), and
  the controller and UI code moved to `vrcf/` and `vrui/`.

## 0.1.0 — 2025-09-09

- First version: the common code built up across FRIK and other mods (`common`, `f4vr`,
  `f4sevr`, `ui`), collected into one repository.
