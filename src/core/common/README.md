# `core/common/` — math & shared utilities

Namespace: `f4cf::common`

Engine-light helpers that don't depend on the rest of the framework: 3D math, string/file/resource
utilities, and time helpers. Everything here is usable from any other subsystem.

> Part of the [FO4 Common Framework](../../README.md) source tree.

## Files

| File | Contents |
|------|----------|
| [`Quaternion.h`](Quaternion.h) | `Quaternion` class — normalize, conjugate, slerp, angle-axis, vector-to-vector, matrix conversion, and operators. Header-only. |
| [`MatrixUtils.h`](MatrixUtils.h) | `MatrixUtils` — vector math (`vec3Norm`/`vec3Dot`/`vec3Cross`), Euler↔matrix conversion, `NiTransform` builders, relocation/delta/target transforms. |
| [`CommonUtils.h`](CommonUtils.h) | Free functions: float compare, string trim/lower, embedded-resource extraction, filesystem helpers, time (`nowMillis`/`nowNanosec`), and the `Documents\My Games` path resolver. |
| [`TomlEditor.h`](TomlEditor.h) | `TomlEditor` — sets and removes values in the text of a TOML file and keeps every other byte: comments, blank lines, key order, how the other values are written. Plain std and toml++, unit tested. |
| [`Translations.h`](Translations.h) | `Translations` — the texts of a language by their `$` tokens, as the game's translation files have them: `translate(text, fallback)` gives a token's text, else the fallback, and a text that is no token as it is. The game's own table is `game::loadGameTranslations()`. Plain std, unit tested. |
| [`Strings.h`](Strings.h) | `Strings` — a mod's texts by key from its translation files, each file a layer looked up before the next, `.flat` keys on flat; `format(key, args...)`; `decodeTextFile`, a text file's bytes as UTF-8. Plain std, unit tested. |
| [`LineBreaks.h`](LineBreaks.h) | `nextLineBreak(text, start)` — where a line of UTF-8 text may break: after its spaces, and between Chinese and Japanese characters, which write none, with kinsoku keeping a closing mark (`。`, `」`, small kana) off a line's start and an opening one off its end; Korean breaks at spaces. `isCjk`, the scripts the search matches inside a word. Plain std, unit tested. |
| [`Texts.h`](Texts.h) | `Texts` — the texts the player sees of the mod and of the framework in the language loaded, which exist once: `common::text(key)`, `common::formatText(key, args...)`. See [A mod's texts](#a-mods-texts). |
| [`CallSiteHook.h`](CallSiteHook.h) | `writeCallHook` — redirects a game call to a hook, chained onto another plugin's hook of the same call; `inspectCallSite` and `describeHookOwner`, what it checks with. |

## Quick reference

```cpp
#include "core/common/CommonUtils.h"
#include "core/common/MatrixUtils.h"
#include "core/common/Quaternion.h"

using namespace f4cf::common;

// Float-safe comparison (avoid == on floats)
if (fEqual(a, b)) { /* ... */ }

// Build a transform from position + Euler degrees
RE::NiTransform t = MatrixUtils::getTransform(x, y, z, heading, roll, attitude, /*scale*/ 1.0f);

// Smoothly blend two rotations
Quaternion q; q.fromMatrix(node->world.rotate);
q.slerp(0.25f, targetQ);              // 25% toward target
node->local.rotate = q.getMatrix();

// Resolve a path under the user's Documents folder
const auto cfgDir = getRelativePathInDocuments(R"(\My Games\Fallout4VR\Mods_Config)");
```

## Editing a TOML file

toml++ reads TOML, but its writer drops comments and blank lines and sorts the keys, so a file a person
edits by hand can't be written back with it. `TomlEditor` writes by replacing the text of one value where
toml++ read it, and leaves the rest of the text alone:

```cpp
#include "core/common/TomlEditor.h"

common::TomlEditor editor(fileText, "MyMod.toml");
if (!editor.ok()) {
    logger::warn("Not TOML: {}", editor.error());   // what is wrong, at which line and column
}
editor.set({ "Main", "fScale" }, 1.25f);             // the old value's text replaced, nothing else
editor.set({ "Main", "sButton" }, "primary tap a");
editor.set({ "Main", "colors" }, toml::array{ 255, 128, 0 });
if (!editor.set({ "New", "key" }, true)) {           // a missing section is added at the end
    logger::warn("Not saved: {}", editor.error());
}

// several values: the same result as a set of each, in about the time of one
editor.set({ { { "Main", "fScale" }, 1.25f }, { { "Main", "bFlag" }, true } });

editor.remove({ "Main", "sOld" });                   // its lines taken out; one it does not have stays so
editor.remove({ "Main", "color" });                  // a table: its values and [header] lines too
writeFile(path, editor.text());
```

- **Cost:** a set parses the whole text back, about 0.4 ms for a 370-line file. Set several values
  with one `set(edits)`: the existing ones are replaced in one pass and parsed back once (31 values
  in 0.43 ms, where a set of each is 6.7 ms). The parse and both sets are perf sites.
- **Errors** are for a log: a parse error says what is wrong, the line and column, and quotes the
  line (`... at line 12, column 15 of 'MyMod.toml': sButton = offhand tap grip`). The editor logs
  nothing itself; the caller logs `error()`.

- A **missing key** goes on a line after the last value of its section (as a dotted key in a table of
  dotted keys, before the closing brace in an inline table); a **missing section** goes at the end with
  a `[header]`.
- A value the file already holds is left as it is written (`71.000` for 71.0f, `0x10` for 16), so a
  save of unchanged values changes nothing, and the caller can skip writing the file.
- A float is written from its own shortest text (`8.7`, not `8.6999998`), a whole one with `.0` so it
  stays a float. A replaced literal string (`'C:\path'`) stays literal when the new string can be one.
- A value that is rewritten takes this formatting: a multi-line string becomes one line, `0x1F`
  becomes `31`.
- A **table on lines of its own**, a `[header]` section or a table of dotted keys, set to a table keeps
  its form: each key of the new table is set in it, the keys it no longer has are removed, and its
  comments and key order stay. An empty table is refused.
- A **removed key** takes the lines its value is written on out of the text, with a comment at the end
  of them; comments and blank lines elsewhere stay. A removed **table** takes all of its lines: its
  values, its `[header]` and those of the sections under it. A section or a table of dotted keys the
  removal leaves with no keys goes too, its `[header]` with it, up to the root. A key that shares its
  line with another, as in an inline table, is refused, and so is a table holding an array of tables.
- Every edit is parsed back and kept only when the document holds the new value and nothing else
  changed. Otherwise `set` returns false, the text stays, and `error()` says why: a path that is a
  section set to a value that is not a table, or that goes through a value, an array of tables
  (`[[name]]`), a value TOML can't hold.

## A mod's texts

The texts a mod shows are keys, and their English is a file of the mod, so a translation is a file of its own that
needs no change to the code. It is optional; the steps for a mod are in
[making a mod translatable](../../../docs/translations.md).

```cpp
#include "core/common/Texts.h"
#include "core/game/GameTranslations.h"

common::Texts::get().load(Version::PROJECT, game::gameLanguage());   // once, as the mod loads

controls::text(common::text("footer.save"));               // "Save", or the language's text
common::formatText("changes.saved", path);                  // "Saved to {}": std::format placeholders, {0} {1} to reorder
common::pluralText("changes.count", count, count);          // changes.count.one for 1, changes.count.other else
```

- **One set for both games**: `data/strings/<Name>_en.txt` and its translations `<Name>_<language>.txt` beside it.
  The build writes them as `Interface\Translations\<target>_<language>.txt`: `f4cf_copy_to_game(... STRINGS
  <the English file>)` ([copy-to-game.cmake](../../../cmake/copy-to-game.cmake)), and `f4cf_write_strings` of
  [strings.cmake](../../../cmake/strings.cmake) in the packaging.
- **The files** are the game's translation file format: a line is a `$` token, a tab and the text (`$footer.save`, a tab, `Save`),
  and any other line, as a `;` comment, is skipped. A file is UTF-8, or UTF-16 with its byte order mark, as the game's
  own files are. The mod's English is kept UTF-8, for a readable diff.
- **A line break** in a text is `\n`, as a text is one line of the file: `$notify.noWeapon`, a tab, `No weapon in
  hand,\nthe beam shows from your hand`. Any other backslash is kept as it is. Trap: a path written in a text with a
  folder starting with `n`, as `Data\new`, breaks the line there.
- **The lookup**, file by file: `Data\Interface\Translations\<name>_<language>.txt` (for a regional language with no
  file of its own, as the game's `esmx`, the file of its first two letters, `es`), then `<name>_en.txt` there, then
  the framework's English (`data/strings/f4cf_en.txt`, keys `f4cf.`, embedded in the library). The mod's English is
  only on disk. A key no file has shows as its token (`$footer.none`), so it is seen. A mod rewords a framework text by giving its key in its own file. The framework's
  texts are the words its controls say where a mod gives none, a switcher's `f4cf.switcher.off` and `on`, and the VR
  keyboard's Space, Clear and Done, `f4cf.keyboard.*`, and the words under the VR wrist buttons of a minimized panel,
  `f4cf.wrist.restore` and `f4cf.wrist.exit`; a test checks that the code's
  keys and the file's are the same.
- **A game plugin of the same name**: F4SE loads `<plugin>_<language>.txt` of each enabled plugin into the game's
  translations, one table for every mod, MCM menus and the game's own texts. A mod whose plugin has its texts' name
  prefixes its keys with its name (`mymod.footer.save`), or names its texts otherwise, so no key of it takes the place
  of another's there. The mod's own lookup reads its files and is not touched by it.
- **Flat wording**: a text worded otherwise on flat is a second key, `<key>.flat`, in the same file. The flat build
  asks each file for `<key>.flat` before `<key>`, so a translation without the flat wording still shows its language.
- **A plural** is two keys, `<key>.one` and `<key>.other`, which `pluralText(key, count, args...)` picks by the count.
- **The language** is `game::gameLanguage()`, the game's `sLanguage` in lower case, or one the mod's config sets, as
  one the game has no translation of (`uk`). A load replaces the texts loaded, so a change of language is a new load.
  Where Mods Config FO4 VR is installed, the language of its menu beats the one a load gives, and the framework's
  client of it loads the texts again (`reload`) as the player picks another
  ([modsconfig README](../modsconfig/README.md#one-client-per-mod)).
- **A translator** gets every key, the mod's and the framework's, in `<name>_en.txt`. The log names the keys a file
  misses (at debug). Mods Config FO4 VR reads a config spec's tokens from the same files.
- **A mod checks its texts in its unit tests** with `F4CF::test_texts`: its translations against its English, and the
  keys its code shows against its English ([mod tests](../../../docs/mod-tests.md#a-mods-texts)).
- **Threads**: loaded and read on the game thread. Before a load, `Texts` has the framework's English.
- Trap: an older release's `<name>_en.txt` left in Data shows a newer DLL's new keys as tokens.

## Hooking a game call

`writeCallHook` redirects a 5-byte `call` to the hook through the mod's trampoline and returns what the hook calls on
to, or 0 when it wrote nothing. Every framework hook goes through it: the main loop, the overlays' player-space pass, the
scene depth capture, the console capture.

```cpp
#include "core/common/CallSiteHook.h"

using UpdateFn = void (*)(void*);
UpdateFn s_original = nullptr;
// the called function's first bytes in this runtime, which prove the build and the address
constexpr std::array<std::uint8_t, 8> UPDATE_PROLOGUE{ /* ... */ };

void hookedUpdate(void* self)
{
    // ... the mod's work, which never throws into the game
    s_original(self);
}

// in onModLoaded; the site's function and call from CommonLibF4VR's VRHookSites or FlatHookSites
const auto& site = RE::VRHookSites::MainUpdateSwap;
s_original = reinterpret_cast<UpdateFn>(common::writeCallHook(site.address(), site.callee(),
    reinterpret_cast<std::uintptr_t>(&hookedUpdate), "Swap hook", UPDATE_PROLOGUE));
if (!s_original) {
    // not installed, and logged why: the feature stays off, the game runs on
}
```

- **Checked first:** the function starts with the given prologue (an empty span skips it), and the call lands on the
  function or on executable code outside the game's image, which can only be another plugin's hook of this call. Anything
  else is not the call expected, as in another runtime, and nothing is written.
- **Chained:** a call another plugin hooked already is written over, and the hook calls on to that plugin's hook, which
  calls the function in turn. The log names that plugin's DLL.
- **Room:** each hook takes 14 bytes of the trampoline, the mod's `trampolineAllocationSize`; with too little it is not
  written, as F4SE's write to a full trampoline is fatal.

## Notes

- `Quaternion` and `MatrixUtils` operate on CommonLibF4VR's `RE::NiPoint3` / `RE::NiMatrix3` /
  `RE::NiTransform`, so include `RE/Fallout.h` (already in the [PCH](../../PCH.h)) before use.
- Angle helpers come in radians and `...Degrees` variants — pick the matching pair to avoid
  unit bugs. Config transforms (`ConfigBase`) store rotations in **degrees**.
- `slerp` math is adapted from VRIK (credit: prog).
