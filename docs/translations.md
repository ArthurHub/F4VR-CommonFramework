# Making a mod translatable

A mod built on the framework can show its texts in the player's language, translated by files a translator writes and
the mod ships, with no change to the code. It is optional: a mod that writes its texts in the code keeps working, and
the template has none. This page is the steps; the API and its rules are in the
[common README](../src/core/common/README.md#a-mods-texts).

What a mod gets:

- One English file and a translation file per language, the same for the VR and the flat build.
- Its texts in the game's language, or in the one picked in Mods Config FO4 VR's menu, which the mod follows with no
  code ([modsconfig README](../src/core/modsconfig/README.md)).
- Its page in Mods Config translated by the same files.
- Unit tests that catch a key missing from a translation, a lost `{}` or tag, and a key the code shows that the English
  doesn't have.

## 1. Write the English file

`data/strings/<Name>_en.txt`, UTF-8, one text a line: a `$` token, a tab, the text. Any other line, as a `;` comment,
is skipped. `<Name>` is the mod's name, the one the build's target has.

```text
; MyMod's texts. A key is <area>.<name>: notify. for the HUD messages, config. for its Mods Config page
$notify.greeting	Hello from MyMod
$notify.found.one	Found one item
$notify.found.other	Found {} items
$notify.saved	Saved to {}, version {1}
$notify.greeting.flat	Hello from MyMod on flat
```

- **Keys** are `<area>.<name>`, and the area is their first part (`notify`). The texts test finds a key in the code by
  its area, so every key has one, and each area is a word of its own.
- **Values** are `std::format`'s: `{}` the next value, `{0}` `{1}` by place, so a translation may reorder them.
- **A line break** is `\n`. Trap: a path in a text with a folder starting with `n`, as `Data\new`, breaks there.
- **A plural** is two keys, `<key>.one` and `<key>.other` (step 3).
- **Flat wording** is a second key, `<key>.flat`, which the flat build reads first. A translation without it still
  shows its language.
- **A mod with a game plugin of the same name** prefixes its keys with its name (`mymod.notify.greeting`): F4SE loads
  that plugin's translation files into the game's one table for every mod, MCM and the game itself.

## 2. Write the files into the game

The build writes the English, with the framework's after it, and each translation into
`Interface\Translations\<target>_<language>.txt`, where the mod and Mods Config read them. In `CMakeLists.txt`:

```cmake
f4cf_copy_to_game(${PROJECT_NAME} DATA_DIRS "${ROOT_DIR}/data/mod" STRINGS "${ROOT_DIR}/data/strings/MyMod_en.txt")
```

and in the packaging, `cmake/package.cmake`:

```cmake
include("${FRAMEWORK_DIR}/cmake/strings.cmake")
f4cf_write_strings("${ROOT_DIR}/data/strings/MyMod_en.txt" "${PACKAGE_STAGE_DIR}/Interface/Translations" ${PROJECT_NAME})
```

A mod with a VR and a flat build keeps one `data/strings/` and gets each build's files under that build's name
(`MyModVR_de.txt`, `MyMod_de.txt`).

## 3. Load the texts and show them

Load them once, in `onGameLoaded`, and show each by its key:

```cpp
#include "core/common/Texts.h"
#include "core/game/GameTranslations.h"

void MyMod::onGameLoaded()
{
    common::Texts::get().load(Version::PROJECT, game::gameLanguage());
}

game::showNotification(common::text("notify.greeting"));
game::showNotification(common::pluralText("notify.found", count, count));
game::showNotification(common::formatText("notify.saved", path, version));
```

- **Write the key whole** in the call, a string literal: the texts test finds the keys the code shows by them, and a
  key put together at runtime is one it can't see.
- `pluralText(key, count, args...)` picks `<key>.one` for 1 and `<key>.other` for any other count. The count is one of
  the values only where the text shows it.
- A key no file has shows as its token, `$notify.greeting`, so a missing one is seen in the game.
- With Mods Config FO4 VR installed, the framework's client of it loads the texts again in the menu's language when
  the player picks another.

## 4. Translate the Mods Config page

A config spec's texts are `$` tokens of the same file, so the English file translates the mod's Mods Config page too.
Mods Config reads them from `<modName>_<language>.txt`, and a CommonFramework mod's `modName` is its framework name,
the build's target: the files of step 2.

```json
{ "text": "$config.greeting", "help": "$config.greeting.help" }
```

## 5. Test the texts

In the mod's linked tests ([unit tests in a mod](mod-tests.md#a-mods-texts)), link `F4CF::test_texts` and add the two
checks: every translation against the English, and the keys the code and the config spec show against the English,
both ways.

```cmake
target_link_libraries(${PROJECT_NAME}_linked_tests PRIVATE ... F4CF::test_texts)
target_compile_definitions(${PROJECT_NAME}_linked_tests PRIVATE
  MY_MOD_STRINGS_EN="${ROOT_DIR}/data/strings/MyMod_en.txt" MY_MOD_SOURCE_DIR="${SOURCE_DIR}"
  MY_MOD_DATA_DIR="${ROOT_DIR}/data/mod")
```

```cpp
#include "TextsChecks.h"

TEST_CASE("Texts: each translation has the English's keys, values and tags")
{
    for (const auto& problem : f4cf::test::translationProblems(MY_MOD_STRINGS_EN)) {
        FAIL_CHECK(problem);
    }
}

TEST_CASE("Texts: the keys the code and the config spec show and the English's are the same")
{
    auto files = f4cf::test::filesUnder(MY_MOD_SOURCE_DIR, { ".cpp", ".h" });
    for (auto& spec : f4cf::test::filesUnder(MY_MOD_DATA_DIR, { "spec.json" })) {
        files.push_back(std::move(spec));
    }
    for (const auto& problem : f4cf::test::codeKeyProblems(MY_MOD_STRINGS_EN, files)) {
        FAIL_CHECK(problem);
    }
}
```

## 6. Tell translators how

A page for the mod's players, as Mods Config FO4 VR's and Immersive Flashlight VR's `docs/translating.md`:

- Copy `<target>_en.txt`, which the mod installs in `Data\Interface\Translations`, to `<target>_<language>.txt`, with
  the game's code for the language, as its own `Fallout4_<language>.txt` (`de`, `fr`, `ru`).
- Change the text after each tab, keep the key, `{}`, `\n` and any tags, and save it as UTF-8.
- Put it in `Data\Interface\Translations`, or in a mod of its own loaded after this one.
- The keys starting with `f4cf.` are the framework's words, as the VR keyboard's: they are in the file to translate too.
- A text the file lacks shows in English, and the log names the keys it misses at the debug level.

## Traps

- **An older release's `<target>_en.txt`** left in `Data` shows a newer DLL's new keys as their tokens: the English is
  only on disk, and the release's file replaces it.
- **A language shows only where the font has its letters**: a character the overlay's text font lacks draws as `?`,
  but Chinese, Japanese and Korean, which come from Windows' fonts ([render README](../src/core/render/README.md)).
