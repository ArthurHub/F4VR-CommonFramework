# Unit tests in a mod

A mod tests its logic with [Catch2](https://github.com/catchorg/Catch2) and CTest, built of the same pieces as
the framework's own tests. They run on the build machine, with no game. A mod made from
[`mod-template/`](../mod-template/) has them set up, with an example test of each kind; an older mod copies the
template's `tests/` folder, `catch2` in `vcpkg.json` and the `MOD_BUILD_TESTS` block at the end of its
`CMakeLists.txt`.

- **Two kinds of test executable:**
  - **plain**: a mod's game-independent `.cpp` files compiled with the tests, with no PCH, F4SE or CommonLibF4.
    The first choice: keep a mod's pure logic in plain-std files of its own, so it is tested this way.
  - **linked**: a mod's `.cpp` files that need the framework and CommonLibF4, linked with them. There is no game
    in the process, so a game address resolves into a range that cannot be used, and a test that calls the game
    fails with an access violation. Nodes, forms, the player and OpenVR stay out of reach.
- **Folders:** test files sit in a folder per area of the mod, under `tests/` and `tests/linked/`. The mod's
  name and the folder start each test's CTest name (`MyMod: linked: config: Config: ...`), and the VS Code Testing
  panel shows them as a tree. A file directly in `tests/` or `tests/linked/` has no area folder in its name. A mod
  that also builds the framework's tests (`F4CF_BUILD_TESTS`) sees those under a `framework` node of their own.
- **Needs:** `catch2` in the mod's `vcpkg.json`. Without it, the pieces below are not defined.

## The pieces

The framework defines them for any project that adds it with `add_subdirectory`, whether or not the framework's
own tests are built ([`cmake/tests.cmake`](../cmake/tests.cmake)).

| Piece                                                     | What it is                                                                                      |
| --------------------------------------------------------- | ----------------------------------------------------------------------------------------------- |
| `F4CF::test_main`                                   | The executable's `main`: Catch2's, with every test tagged by its file's name (`[#ConfigTests]`) |
| `F4CF::test_no_game`                                | Sets `REL::NO_GAME` and a console logger, for a linked executable                               |
| `F4CF::test_imgui`                                  | With the ImGui UI: the headers that draw a panel with no game ([below](#a-panel-with-no-game)) |
| `F4CF::test_texts`                                  | The checks of a mod's texts files, for a linked executable ([below](#a-mods-texts))            |
| `f4cf_discover_tests_by_folder(<target> [PREFIX <name>])` | Registers the target's tests with CTest, each name starting with `<name>` and its folder        |

`f4cf_discover_tests_by_folder` takes the folders from the target's sources named `*Tests.cpp`, relative to the
`CMakeLists.txt` that calls it. It picks a folder's tests by the tag `test_main` gives them, so the target links
`test_main`, and a test file's name is unique across the folders. `PREFIX` puts a node before the folders: the
template passes the mod's name, and the framework passes `framework` for its own tests when a mod builds them, so
the two are separate trees in one list.

## A mod's tests

The template's [`tests/CMakeLists.txt`](../mod-template/tests/CMakeLists.txt) is the working example. A new test
file goes in it, with the mod's sources it covers:

- **plain** (`${PROJECT_NAME}_tests`): the test file and the mod's plain-std `.cpp` files, linked with
  `F4CF::test_main`.
- **linked** (`${PROJECT_NAME}_linked_tests`): the test file and the mod's `.cpp` files, compiled with the mod's
  PCH and linked with `F4CF::framework`, `test_main` and `test_no_game`. The mod's `resources.rc` is among
  its sources, so `ConfigBase` reads the mod's default config from the executable as it does from the DLL.
  `openvr_api.dll` is delay-loaded: it is in the game's folder, and no test calls it.
- **No link-time optimization** in either: the template turns it on for the mod, and the framework's test pieces
  are not compiled for it.

The template's linked example, [`ConfigTests.cpp`](../mod-template/tests/linked/ConfigTests.cpp), loads the
shipped config with `loadEmbeddedDefaultOnly()`, which reads and writes no file in the user's Documents.

Build and run with `cmake --build build --config Release` and `ctest --test-dir build -C Release`; the template's
CI runs them after its build. `-DMOD_BUILD_TESTS=OFF` leaves them out.

## A mod's texts

A mod with texts (`data/strings/<Name>_en.txt`, [common README](../src/core/common/README.md#a-mods-texts)) checks them
in its linked tests, which link `F4CF::test_texts`. Its header, `TextsChecks.h`, is in `f4cf::test`, and each check
returns its problems, a line each:

```cpp
#include "TextsChecks.h"

TEST_CASE("Texts: each translation has the English's keys, values and tags")
{
    for (const auto& problem : f4cf::test::translationProblems(MY_MOD_STRINGS_EN)) {
        FAIL_CHECK(problem);
    }
}

TEST_CASE("Texts: the keys the code shows and the English's are the same")
{
    const auto files = f4cf::test::filesUnder(MY_MOD_SOURCE_DIR, { ".cpp", ".h" });
    for (const auto& problem : f4cf::test::codeKeyProblems(MY_MOD_STRINGS_EN, files)) {
        FAIL_CHECK(problem);
    }
}
```

- **`translationProblems(english)`** checks each `<Name>_<language>.txt` beside the English (`translationFiles`)
  against the mod's English and the framework's: every key with a text, no other key, and each text keeps the English
  one's values, `{}` by its place so `{1} {0}` reorders them, `{clientState:...}`, and its HTML tags. A file is read
  as the game reads it (`common::readTextsFile`), UTF-8 or UTF-16.
- **`codeKeyProblems(english, files, options)`** checks the keys the files show against the mod's English, both ways.
  A key is written whole in a file as a string literal of an area the English has (its first part, `footer` of
  `footer.save`), or as its `$` token, so a config spec's `spec.json` is one of the files. An English `<key>.flat` is
  shown where its key is. `options.pluralFunctions` names the functions whose key has `.one` and `.other`: `pluralText`, the framework's
  `common::pluralText`, unless a mod gives others.
- **A key built at run time** is shown by the literal it starts from, so a mod need not write each key whole:
  - a literal ending with a dot or with `{}` places is a pattern, and shows each English key it fills to: `"action." +
    id` shows every `action.*`, `std::format("world.month.{}", n)` every month;
  - any literal shows the English keys under it, which start with it and a dot: `"panel.close"` shows
    `panel.close.help`, which the code reads as `key + ".help"`;
  - a literal that a pattern's place takes to make an English key is an id, not a key: an action id `"player.godMode"`
    beside `"action."` and `action.player.godMode`.

  Trap: an English key under a key the code shows is never reported unused, and a built key the English lacks is not
  seen, so a mod that builds keys from ids checks those ids' texts in a test of its own. A literal shaped like a key
  that is neither (a row's id) is reported: name it so it is not one, as `"items.addAmmo:held"`.
- The test defines the paths, as `target_compile_definitions(... MY_MOD_STRINGS_EN="${ROOT_DIR}/data/strings/MyMod_en.txt")`.

## A panel with no game

A linked executable that links `F4CF::test_imgui` draws a mod's ImGui panel in frames, with no game and no renderer,
and presses it with a pointer, as the framework's tests draw its controls. Its headers are in
[`tests/support/`](../tests/support/), in `f4cf::test`:

```cpp
#include "ImGuiTestContext.h"
#include "ImGuiTestRender.h"

test::ImGuiTestContext context(ImVec2(1152.0f, 720.0f), myTheme(), 1.5f);
test::drawCanvasFrame([&] { panel.draw(); }, ImVec2(300.0f, 200.0f), /*pressed*/ true);
CHECK(context.errors.empty());
test::saveBmp(outputFolder / "panel.bmp", test::rasterize(*ImGui::GetDrawData()));
```

- **`ImGuiTestContext`** is an ImGui context as the framework's layer sets up its own, of a display size, with the
  theme given or the one set, at a supersample, which the glyphs are rasterized at. The controls start with nothing
  held from another test, and its end sets the framework's default theme back. ImGui's errors are kept in `errors`.
- **`drawCanvasFrame(content, pointer, pressed, chrome)`** draws one frame of a canvas as large as the display, as the layer
  draws one dressed in the theme: its glass, its border and its padding, the content in a child inside, and the
  targets from its top left. The pointer is where the ray is, pressed while the trigger is held. `chrome`, if given, draws over the content in
  the canvas's window, as the layer draws a corner's grip there. A frame is 1/90 s.
  `answerTextureRequests()`, which it calls after the frame, marks ImGui's texture requests done, as there is no
  renderer.
- **`rasterize(drawData, sampler)`** draws a frame into an image as a renderer does, which `saveBmp` saves: a render
  test is looked at, not checked. A texture that is not ImGui's own, as a mod's image, is read through the
  `TextureSampler` the test gives, by its id.

## The VS Code Testing panel

With the CMake Tools extension, the panel lists CTest's tests. The template's `.vscode/settings.json` splits the
names at `": "` into the tree, for up to four levels: the mod's name, `linked`, the area folder, and the
`"Prefix: "` a test's name starts with.

```json
{
  "cmake.ctest.testSuiteDelimiter": ": ",
  "cmake.ctest.testSuiteDelimiterMaxOccurrence": 4
}
```
