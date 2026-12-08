# Unit tests for the framework's game-independent logic, in two executables:
# - The files of this folder test sources under src/ that are plain std: each is compiled here by itself, with no
#   PCH, F4SE or CommonLibF4. Keep pure logic in such headers and standalone .cpp files, so it is tested this way.
# - The files of linked/ test code that needs the framework and CommonLibF4 to compile and link, and not the game
#   to run. They link the framework as a mod does, see the second executable below.
# Test files sit in a folder per src/ area (config/, linked/config/, ...), and the folder starts each test's CTest name.
# The executables are made of the pieces a mod's are, see cmake/tests.cmake.

# vcpkg manifest mode reads the TOP-LEVEL project's vcpkg.json, so a mod that turns the tests on must declare catch2 itself
if(NOT TARGET F4CF::test_main)
  message(FATAL_ERROR ">> Catch2 not found for the framework's unit tests. Add \"catch2\" to your mod's vcpkg.json dependencies,\n"
                      ">> or configure with -DF4CF_BUILD_TESTS=OFF.")
endif()

# Built with a mod's tests, the framework's start their CTest names with "framework: ", so the two are separate trees
set(discover_prefix "")
if(NOT PROJECT_IS_TOP_LEVEL)
  set(discover_prefix PREFIX framework)
endif()

add_executable(${PROJECT_NAME}_tests
  core/common/LineBreaksTests.cpp
  core/common/TomlEditorTests.cpp
  core/common/StringsTests.cpp
  core/common/TranslationsTests.cpp
  core/config/ConfigFileTests.cpp
  core/config/ConfigMigrationTests.cpp
  core/config/ConfigOffsetsJsonTests.cpp
  core/config/ConfigOverridesTests.cpp
  core/config/ConfigReloadSubscribersTests.cpp
  core/config/ConfigValueParsersTests.cpp
  core/config/ConfigValueTests.cpp
  flat/imgui/CanvasWindowLogicTests.cpp
  flat/imgui/ImGuiCursorLogicTests.cpp
  core/game/ConsoleLinesTests.cpp
  core/game/GameThreadTests.cpp
  core/imgui/CanvasGripLogicTests.cpp
  core/imgui/FlatPlacementTests.cpp
  core/imgui/controls/TextSearchTests.cpp
  vr/imgui/ImGuiKeyboardLogicTests.cpp
  vr/imgui/ImGuiPointerLogicTests.cpp
  vr/imgui/PanelResizeLogicTests.cpp
  core/perf/FrameContextTests.cpp
  core/perf/HistogramTests.cpp
  core/perf/PerfReportTests.cpp
  core/perf/PerfSiteTests.cpp
  core/render/CjkFontChainTests.cpp
  core/render/DdsHeaderTests.cpp
  core/render/FontTablesTests.cpp
  vr/render/SceneDepthLayoutTests.cpp
  vr/render/SceneDepthSharedTests.cpp
  vr/input/AxisRepeatTests.cpp
  core/input/InputBindingParserTests.cpp
  core/input/KeyComboTests.cpp
  vr/vrui/UIDevLayoutFileTests.cpp
  # the plain-std sources under test
  ${SOURCE_DIR}/core/common/LineBreaks.cpp
  ${SOURCE_DIR}/core/common/TomlEditor.cpp
  ${SOURCE_DIR}/core/common/Strings.cpp
  ${SOURCE_DIR}/core/common/Translations.cpp
  ${SOURCE_DIR}/core/config/ConfigFile.cpp
  ${SOURCE_DIR}/core/config/ConfigMigration.cpp
  ${SOURCE_DIR}/core/config/ConfigValue.cpp
  ${SOURCE_DIR}/core/config/Overrides.cpp
  ${SOURCE_DIR}/core/config/ReloadSubscribers.cpp
  ${SOURCE_DIR}/core/config/ValueParsers.cpp
  ${SOURCE_DIR}/flat/imgui/CanvasWindowLogic.cpp
  ${SOURCE_DIR}/flat/imgui/ImGuiCursorLogic.cpp
  ${SOURCE_DIR}/core/game/ConsoleLines.cpp
  ${SOURCE_DIR}/core/game/GameThread.cpp
  ${SOURCE_DIR}/core/imgui/CanvasGripLogic.cpp
  ${SOURCE_DIR}/core/imgui/FlatPlacement.cpp
  ${SOURCE_DIR}/core/imgui/controls/TextSearch.cpp
  ${SOURCE_DIR}/vr/imgui/ImGuiKeyboardLogic.cpp
  ${SOURCE_DIR}/vr/imgui/PanelResizeLogic.cpp
  ${SOURCE_DIR}/core/perf/FrameContext.cpp
  ${SOURCE_DIR}/core/perf/Perf.cpp
  ${SOURCE_DIR}/core/perf/Report.cpp
  ${SOURCE_DIR}/core/render/CjkFontChain.cpp
  ${SOURCE_DIR}/core/render/DdsHeader.cpp
  ${SOURCE_DIR}/core/render/FontTables.cpp
  ${SOURCE_DIR}/vr/render/SceneDepthShared.cpp
  ${SOURCE_DIR}/vr/input/AxisRepeat.cpp
  ${SOURCE_DIR}/core/input/InputBindingParser.cpp
  ${SOURCE_DIR}/core/input/KeyCombo.cpp
  ${SOURCE_DIR}/vr/vrui/UIDevLayoutFile.cpp
)

# EXCLUDE_FROM_ALL FALSE: built with a mod's own build too, which add_subdirectory(... EXCLUDE_FROM_ALL) would leave it out of.
# No link-time optimization: the tests don't need it, and MSVC's link-time code generation of perf/Perf.cpp has
# crashed (C1001) on a test binary.
set_target_properties(${PROJECT_NAME}_tests PROPERTIES EXCLUDE_FROM_ALL FALSE INTERPROCEDURAL_OPTIMIZATION OFF)

target_compile_features(${PROJECT_NAME}_tests PRIVATE cxx_std_23)
# tests/ for the helpers some plain tests share with linked/, which are plain std ("linked/TestFiles.h")
target_include_directories(${PROJECT_NAME}_tests PRIVATE ${SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})

# SimpleIni, for vrui/UIDevLayoutFile, is one header with no CMake target of its own
find_path(SIMPLEINI_INCLUDE_DIR "SimpleIni.h" REQUIRED)
target_include_directories(${PROJECT_NAME}_tests SYSTEM PRIVATE ${SIMPLEINI_INCLUDE_DIR})
# toml++ for core/common/TomlEditor, header-only here: the test binary does not link the framework's compiled toml++
find_path(TOMLPLUSPLUS_INCLUDE_DIR "toml++/toml.hpp" REQUIRED)
target_include_directories(${PROJECT_NAME}_tests SYSTEM PRIVATE ${TOMLPLUSPLUS_INCLUDE_DIR})
target_compile_options(${PROJECT_NAME}_tests PRIVATE /utf-8 /permissive- /W4 /external:anglebrackets /external:W0)

# for config/OffsetsJson.h
find_package(nlohmann_json CONFIG REQUIRED)
target_link_libraries(${PROJECT_NAME}_tests PRIVATE F4CF::test_main nlohmann_json::nlohmann_json)

f4cf_discover_tests_by_folder(${PROJECT_NAME}_tests ${discover_prefix})


# >>> The tests of linked/, linked with the framework and CommonLibF4. There is no game in the process:
# F4CF::test_no_game sets REL::NO_GAME, so CommonLibF4 resolves every game address into a range that cannot be
# used. The addresses the framework resolves when the executable starts are then harmless, and a test that calls the
# game fails with an access violation.
add_executable(${PROJECT_NAME}_linked_tests
  linked/core/common/CommonUtilsTests.cpp
  linked/core/common/MatrixUtilsTests.cpp
  linked/core/common/QuaternionTests.cpp
  linked/core/common/TextsTests.cpp
  linked/core/LoggerTests.cpp
  linked/core/config/ConfigBaseTests.cpp
  linked/core/config/ConfigReadersTests.cpp
  linked/core/config/DebugSectionTests.cpp
  linked/core/config/OffsetsFilesTests.cpp
  linked/core/game/CoSaveTests.cpp
  linked/core/game/DebugInventoryTests.cpp
  linked/core/modsconfig/ConfigPreviewsTests.cpp
  linked/core/render/CjkFontsTests.cpp
  linked/core/render/DrawCallbacksTests.cpp
  linked/core/render/TextFontTests.cpp
  linked/core/render/TextureTests.cpp
  linked/core/input/HapticPatternsTests.cpp
  linked/support/TextsChecksTests.cpp
  # the files the tests read from the executable, embedded as a mod's are in its DLL
  linked/Resources.rc
)

# see the first executable for both properties
set_target_properties(${PROJECT_NAME}_linked_tests PROPERTIES EXCLUDE_FROM_ALL FALSE INTERPROCEDURAL_OPTIMIZATION OFF)

target_precompile_headers(${PROJECT_NAME}_linked_tests PRIVATE ${SOURCE_DIR}/PCH.h)
# linked/ for the helpers its tests share ("TestMath.h"), which sit beside the area folders
target_include_directories(${PROJECT_NAME}_linked_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/linked)
target_compile_options(${PROJECT_NAME}_linked_tests PRIVATE /utf-8 /permissive- /W4 /external:anglebrackets /external:W0)
target_link_libraries(${PROJECT_NAME}_linked_tests PRIVATE ${PROJECT_NAME} F4CF::test_main F4CF::test_no_game F4CF::test_texts delayimp)
# the framework's code and its English, which a test checks the keys of against each other
target_compile_definitions(${PROJECT_NAME}_linked_tests PRIVATE F4CF_SOURCE_DIR="${SOURCE_DIR}" F4CF_STRINGS_EN="${ROOT_DIR}/data/strings/f4cf_en.txt")

# the tests of the VR-only files, which the flat build does not have
if(F4CF_RUNTIME STREQUAL "VR")
  target_sources(${PROJECT_NAME}_linked_tests PRIVATE linked/core/game/SphereStyleTests.cpp linked/vr/game/WandActivationSphereTests.cpp linked/vr/input/VRControllersHapticTests.cpp linked/vr/input/VRControllersSuppressorTests.cpp
    linked/vr/vrui/BindingPromptTests.cpp linked/vr/vrui/UIContainerTests.cpp linked/vr/vrui/UIToggleGroupContainerTests.cpp)
  # openvr_api.dll is in the game's folder and not here, and the executable would not start without it. So it is
  # loaded on its first call, which no test makes. Release drops the unused import whole, hence the ignored warning.
  target_link_options(${PROJECT_NAME}_linked_tests PRIVATE /DELAYLOAD:openvr_api.dll /IGNORE:4199)
endif()

# the tests of the Dear ImGui UI layer, which a build without it does not have
if(F4CF_WITH_IMGUI_UI)
  target_sources(${PROJECT_NAME}_linked_tests PRIVATE linked/core/imgui/ImGuiFontsTests.cpp linked/core/imgui/ImGuiImageTests.cpp linked/core/imgui/ImGuiTexturesTests.cpp linked/core/imgui/ImGuiThemeTests.cpp
    linked/core/imgui/PanelSettingsTests.cpp
    linked/core/imgui/controls/ControlsTests.cpp linked/core/imgui/controls/ControlsTextTests.cpp
    linked/core/imgui/controls/ControlsButtonsTests.cpp linked/core/imgui/controls/ControlsSlidersTests.cpp
    linked/core/imgui/controls/ControlsChoicesTests.cpp
    linked/core/imgui/controls/ControlsTextInputsTests.cpp
    linked/core/imgui/controls/ControlsRowsTests.cpp
    linked/core/imgui/controls/ControlsTreeTests.cpp
    linked/core/imgui/controls/ControlsThemeTests.cpp
    linked/core/imgui/controls/ControlsThemeUseTests.cpp
    linked/core/imgui/controls/ControlsTargetsTests.cpp
    linked/core/imgui/controls/ControlsSearchFieldsTests.cpp
    linked/core/imgui/controls/ControlsIconsTests.cpp
    linked/core/imgui/controls/ControlsPanesTests.cpp
    linked/core/imgui/controls/ControlsTitleBarsTests.cpp
    linked/core/imgui/controls/ControlsFootersTests.cpp
    linked/core/imgui/controls/ControlsLabelledTests.cpp
    linked/support/ImGuiTestSupportTests.cpp)
  target_link_libraries(${PROJECT_NAME}_linked_tests PRIVATE F4CF::test_imgui)
  # the theme's look of VR's own parts
  if(F4CF_RUNTIME STREQUAL "VR")
    target_sources(${PROJECT_NAME}_linked_tests PRIVATE linked/vr/imgui/ImGuiThemeVRTests.cpp)
  endif()
endif()

f4cf_discover_tests_by_folder(${PROJECT_NAME}_linked_tests ${discover_prefix})
