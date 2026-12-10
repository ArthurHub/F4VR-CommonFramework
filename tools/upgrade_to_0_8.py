"""
Upgrades a mod's sources to FO4-CommonFramework 0.8.0's layout (docs/upgrading-to-0.8.md):

- an include of a framework header gets the header's new path under src/ (core/, vr/ or flat/)
- the namespaces f4cf::f4vr and f4cf::vrcf become f4cf::game and f4cf::input, and the type F4VRThumbstickControls
  ThumbstickControls, in code and comments, not in string literals
- what moved out of a VR class is called by its new name: getHapticPattern, DISABLED_BINDING, imgui::panelStyle(theme)
  and imgui::keyboardStyle(theme, base), and a header a moved function is in is included where it is called
- the flow flags' point and rotation are the config's debug section's flowFlagsAsPoint() and flowFlagsAsRotation()
- the alias fs, which Logger.h no longer declares, is written out as std::filesystem
- ModBase(Settings(...)) is ModBase(name, version, config, { .trampolineAllocationSize = ..., ... }), the rest of its
  arguments the Settings struct's designated initializers
- Settings::preloadRendering, which is gone, is dropped: its designated initializer and a _settings.preloadRendering
  assignment
- vrui::F4VR_PANEL_STYLE and F4VR_BUTTON_STYLE are F4CF_PANEL_STYLE and F4CF_BUTTON_STYLE, and render::SubmitFrame and
  SubmitDrawCallback are DrawFrame and DrawCallback
- the global singletons are their facades: input::VRControllers, VRHaptics and VRControllersSuppress are
  input::controllers(), haptics() and suppressor(), vrui::g_uiManager-> is vrui::uiManager()., g_mod-> is
  ModBase::get().
- MY_GAMES_PATH is config::myGamesPath()
- logger::sample is logger::sampleInfo
- the mod's CMakeLists.txt finds the framework by src/core/ModBase.h, and its CMake files link the F4CF:: targets
  and name the framework's folder external/FO4-CommonFramework, where the mod's submodule moves first

    python external/FO4-CommonFramework/tools/upgrade_to_0_8.py <mod root>

It changes the .h, .cpp, .inl, .rc and .template files under the mod's src/ and tests/, and its CMake files, in
place: run it on a clean working tree and read the diff. A string literal that names an old namespace is listed, not
changed.
"""

import pathlib
import re
import sys

# the framework's headers that moved, from their old path under src/ to their new one
HEADERS = {
    "DebugAdjuster.h": "vr/debug/DebugAdjuster.h",
    "vr/DebugAdjuster.h": "vr/debug/DebugAdjuster.h",
    "GameRuntime.h": "core/GameRuntime.h",
    "Logger.h": "core/Logger.h",
    "MainLoopHook.h": "core/MainLoopHook.h",
    "ModBase.h": "core/ModBase.h",
    "common/CommonUtils.h": "core/common/CommonUtils.h",
    "common/MatrixUtils.h": "core/common/MatrixUtils.h",
    "common/Quaternion.h": "core/common/Quaternion.h",
    "common/TomlEditor.h": "core/common/TomlEditor.h",
    "config/ConfigBase.h": "core/config/ConfigBase.h",
    "config/ConfigFile.h": "core/config/ConfigFile.h",
    "config/ConfigMigration.h": "core/config/ConfigMigration.h",
    "config/ConfigReaders.h": "core/config/ConfigReaders.h",
    "config/ConfigValue.h": "core/config/ConfigValue.h",
    "config/DebugSection.h": "core/config/DebugSection.h",
    "config/OffsetsFiles.h": "core/config/OffsetsFiles.h",
    "config/OffsetsJson.h": "core/config/OffsetsJson.h",
    "config/Overrides.h": "core/config/Overrides.h",
    "config/ReloadSubscribers.h": "core/config/ReloadSubscribers.h",
    "config/ValueParsers.h": "core/config/ValueParsers.h",
    "debug/DebugDraw.h": "vr/debug/DebugDraw.h",
    "devbench/DevBench.h": "core/devbench/DevBench.h",
    "devbench/DevBenchAPI.h": "core/devbench/DevBenchAPI.h",
    "f4vr/ActivationSphereConfig.h": "core/game/ActivationSphereConfig.h",
    "f4vr/Console.h": "core/game/Console.h",
    "f4vr/ConsoleLines.h": "core/game/ConsoleLines.h",
    "f4vr/DebugDump.h": "core/game/DebugDump.h",
    "f4vr/DebugInventory.h": "core/game/DebugInventory.h",
    "f4vr/EffectShaderMaterials.h": "core/game/EffectShaderMaterials.h",
    "f4vr/EquippedWeaponHandler.h": "vr/game/EquippedWeaponHandler.h",
    "f4vr/F4VRSkelly.h": "vr/game/Skelly.h",
    "f4vr/F4VRThumbstickControls.h": "vr/game/ThumbstickControls.h",
    "f4vr/F4VRUtils.h": "core/game/GameUtils.h",
    "f4vr/GameInput.h": "flat/game/GameInput.h",
    "f4vr/GameMenusHandler.h": "core/game/GameMenusHandler.h",
    "f4vr/HiddenMenu.h": "flat/game/HiddenMenu.h",
    "f4vr/PapyrusGatewayBase.h": "core/game/PapyrusGatewayBase.h",
    "f4vr/PlayerNodes.h": "core/game/PlayerNodes.h",
    "f4vr/PlayerRotation.h": "vr/game/PlayerRotation.h",
    "f4vr/ScaleformUtils.h": "core/game/ScaleformUtils.h",
    "f4vr/SphereStyle.h": "core/game/SphereStyle.h",
    "f4vr/WandActivationSphere.h": "vr/game/WandActivationSphere.h",
    "f4vr/WandMovement.h": "vr/game/WandMovement.h",
    "imgui/ImGuiCanvas.h": "core/imgui/ImGuiCanvas.h",
    "imgui/ImGuiCursorLogic.h": "flat/imgui/ImGuiCursorLogic.h",
    "imgui/ImGuiFonts.h": "core/imgui/ImGuiFonts.h",
    "imgui/ImGuiImage.h": "core/imgui/ImGuiImage.h",
    "imgui/ImGuiKeyboard.h": "vr/imgui/ImGuiKeyboard.h",
    "imgui/ImGuiKeyboardLogic.h": "vr/imgui/ImGuiKeyboardLogic.h",
    "imgui/ImGuiLayer.h": "core/imgui/ImGuiLayer.h",
    "imgui/ImGuiPointer.h": "vr/imgui/ImGuiPointer.h",
    "imgui/ImGuiPointerLogic.h": "vr/imgui/ImGuiPointerLogic.h",
    "imgui/ImGuiRenderer.h": "core/imgui/ImGuiRenderer.h",
    "imgui/ImGuiSettings.h": "core/imgui/ImGuiSettings.h",
    "imgui/ImGuiSnapshot.h": "core/imgui/ImGuiSnapshot.h",
    "imgui/ImGuiTextures.h": "core/imgui/ImGuiTextures.h",
    "imgui/ImGuiTheme.h": "core/imgui/ImGuiTheme.h",
    "imgui/ImGuiWindowKeys.h": "core/imgui/ImGuiWindowKeys.h",
    "imgui/InputSource.h": "core/imgui/InputSource.h",
    "imgui/UIImGuiPanel.h": "vr/imgui/UIImGuiPanel.h",
    "imgui/controls/Buttons.h": "core/imgui/controls/Buttons.h",
    "imgui/controls/Choices.h": "core/imgui/controls/Choices.h",
    "imgui/controls/Controls.h": "core/imgui/controls/Controls.h",
    "imgui/controls/Dialogs.h": "core/imgui/controls/Dialogs.h",
    "imgui/controls/Footers.h": "core/imgui/controls/Footers.h",
    "imgui/controls/Frames.h": "core/imgui/controls/Frames.h",
    "imgui/controls/Icons.h": "core/imgui/controls/Icons.h",
    "imgui/controls/Labelled.h": "core/imgui/controls/Labelled.h",
    "imgui/controls/Marks.h": "core/imgui/controls/Marks.h",
    "imgui/controls/Panes.h": "core/imgui/controls/Panes.h",
    "imgui/controls/Rows.h": "core/imgui/controls/Rows.h",
    "imgui/controls/SearchFields.h": "core/imgui/controls/SearchFields.h",
    "imgui/controls/Sliders.h": "core/imgui/controls/Sliders.h",
    "imgui/controls/Targets.h": "core/imgui/controls/Targets.h",
    "imgui/controls/Text.h": "core/imgui/controls/Text.h",
    "imgui/controls/TextInputs.h": "core/imgui/controls/TextInputs.h",
    "imgui/controls/TextRange.h": "core/imgui/controls/TextRange.h",
    "imgui/controls/TitleBars.h": "core/imgui/controls/TitleBars.h",
    "imgui/controls/Tree.h": "core/imgui/controls/Tree.h",
    "modsconfig/ConfigPreviews.h": "core/modsconfig/ConfigPreviews.h",
    "modsconfig/ModsConfigFO4Api.h": "core/modsconfig/ModsConfigFO4Api.h",
    "perf/FrameContext.h": "core/perf/FrameContext.h",
    "perf/FrameSampler.h": "core/perf/FrameSampler.h",
    "perf/GpuTimer.h": "core/perf/GpuTimer.h",
    "perf/Histogram.h": "core/perf/Histogram.h",
    "perf/Perf.h": "core/perf/Perf.h",
    "perf/Report.h": "core/perf/Report.h",
    "perf/Tracy.h": "core/perf/Tracy.h",
    "render/CallSiteHook.h": "vr/render/CallSiteHook.h",
    "render/Color.h": "core/render/Color.h",
    "render/DdsHeader.h": "core/render/DdsHeader.h",
    "render/DrawCallbacks.h": "core/render/DrawCallbacks.h",
    "render/DrawHost.h": "core/render/DrawHost.h",
    "render/PrimitiveDraw.h": "core/render/PrimitiveDraw.h",
    "render/PrimitiveDrawRenderer.h": "vr/render/PrimitiveDrawRenderer.h",
    "render/RenderUtils.h": "core/render/RenderUtils.h",
    "render/SceneDepthCapture.h": "vr/render/SceneDepthCapture.h",
    "render/SceneDepthDiagnostics.h": "vr/render/SceneDepthDiagnostics.h",
    "render/SceneDepthResample.h": "vr/render/SceneDepthResample.h",
    "render/SceneDepthShared.h": "vr/render/SceneDepthShared.h",
    "render/SubmitHook.h": "vr/render/SubmitHook.h",
    "render/TextFont.h": "core/render/TextFont.h",
    "render/Texture.h": "core/render/Texture.h",
    "vrcf/AxisRepeat.h": "vr/input/AxisRepeat.h",
    "vrcf/InputBindingParser.h": "core/input/InputBindingParser.h",
    "vrcf/VRControllersHaptic.h": "vr/input/VRControllersHaptic.h",
    "vrcf/VRControllersManager.h": "vr/input/VRControllersManager.h",
    "vrcf/VRControllersSuppressor.h": "vr/input/VRControllersSuppressor.h",
    "vrui/BindingPrompt.h": "vr/vrui/BindingPrompt.h",
    "vrui/UIButtonPanel.h": "vr/vrui/UIButtonPanel.h",
    "vrui/UIContainer.h": "vr/vrui/UIContainer.h",
    "vrui/UIDevLayout.h": "vr/vrui/UIDevLayout.h",
    "vrui/UIDevLayoutFile.h": "vr/vrui/UIDevLayoutFile.h",
    "vrui/UIElement.h": "vr/vrui/UIElement.h",
    "vrui/UIFrameUpdateContext.h": "vr/vrui/UIFrameUpdateContext.h",
    "vrui/UIHandPointing.h": "vr/vrui/UIHandPointing.h",
    "vrui/UIImagePanel.h": "vr/vrui/UIImagePanel.h",
    "vrui/UIManager.h": "vr/vrui/UIManager.h",
    "vrui/UIMultiStateToggleButtonPanel.h": "vr/vrui/UIMultiStateToggleButtonPanel.h",
    "vrui/UIPanel.h": "vr/vrui/UIPanel.h",
    "vrui/UIPanelStyle.h": "vr/vrui/UIPanelStyle.h",
    "vrui/UISkeletonHandler.h": "vr/vrui/UISkeletonHandler.h",
    "vrui/UITextPanel.h": "vr/vrui/UITextPanel.h",
    "vrui/UIToggleButtonPanel.h": "vr/vrui/UIToggleButtonPanel.h",
    "vrui/UIToggleGroupContainer.h": "vr/vrui/UIToggleGroupContainer.h",
    "vrui/UIUtils.h": "vr/vrui/UIUtils.h",
}

# a namespace's name, not part of a file name, a skill's name or a path ("f4vr-feature", "f4vr\\x.dds")
NAMESPACES = [
    (re.compile(r"(?<![-\w])f4vr(?![-\w\\])"), "game"),
    (re.compile(r"(?<![-\w])vrcf(?![-\w\\])"), "input"),
    # a type whose file lost the F4VR prefix, and the type with it
    (re.compile(r"\bF4VRThumbstickControls\b"), "ThumbstickControls"),
    # what moved out of a VR class into core: the haptic patterns and the binding that is turned off
    (re.compile(r"\bVRControllersHaptic::getPattern\b"), "getHapticPattern"),
    (re.compile(r"\bVRControllersManager::DisabledBinding\b"), "DISABLED_BINDING"),
    # the theme's look of VR's own parts, which are free functions of vr/imgui/ImGuiThemeVR.h
    (re.compile(r"([A-Za-z_][\w:]*(?:\(\))?(?:(?:\.|->)[A-Za-z_]\w*(?:\(\))?)*)\.panelStyle\(\)"), r"imgui::panelStyle(\1)"),
    (re.compile(r"([A-Za-z_][\w:]*(?:\(\))?(?:(?:\.|->)[A-Za-z_]\w*(?:\(\))?)*)\.keyboardStyle\("), r"imgui::keyboardStyle(\1, "),
    # the flow flags as a point or a rotation, which are the [Debug] section's own
    (re.compile(r"\b(?:(?:f4cf::)?common::)?getPointFromDebugFlowFlags\(\)"), "g_mod->getConfig()->debug.flowFlagsAsPoint()"),
    (re.compile(r"\b(?:(?:f4cf::)?common::)?getMatrixFromDebugFlowFlags\(\)"), "g_mod->getConfig()->debug.flowFlagsAsRotation()"),
    # the alias Logger.h no longer declares for every file that includes it
    (re.compile(r"(?<![\w:])fs::"), "std::filesystem::"),
    # the framework's names without F4VR: vrui's house look, and a draw callback's frame and type
    (re.compile(r"\bF4VR_PANEL_STYLE\b"), "F4CF_PANEL_STYLE"),
    (re.compile(r"\bF4VR_BUTTON_STYLE\b"), "F4CF_BUTTON_STYLE"),
    (re.compile(r"\bSubmitFrame\b"), "DrawFrame"),
    (re.compile(r"\bSubmitDrawCallback\b"), "DrawCallback"),
    # the global singletons, each a class of one instance with a short facade, qualified as written or by its namespace
    (re.compile(r"\b((?:f4cf::)?input::)?VRControllersSuppress\b"), lambda m: (m.group(1) or "input::") + "suppressor()"),
    (re.compile(r"\b((?:f4cf::)?input::)?VRControllers\b"), lambda m: (m.group(1) or "input::") + "controllers()"),
    (re.compile(r"\b((?:f4cf::)?input::)?VRHaptics\b"), lambda m: (m.group(1) or "input::") + "haptics()"),
    (re.compile(r"\b((?:f4cf::)?vrui::)?g_uiManager\b(->)?"), lambda m: (m.group(1) or "vrui::") + "uiManager()" + ("." if m.group(2) else "")),
    (re.compile(r"\b(?:f4cf::)?g_mod\b(->)?"), lambda m: "ModBase::get()" + ("." if m.group(1) else "")),
    # the paths of My Games, functions looked up on their first call
    (re.compile(r"\b(?:f4cf::)?MY_GAMES_PATH\b"), "config::myGamesPath()"),
    # the sampled loggers are named by their level
    (re.compile(r"\blogger::sample\b(?=\s*\()"), "logger::sampleInfo"),
]

# the CMake targets a mod links, in its CMakeLists.txt files and cmake/*.cmake
CMAKE_RULES = [
    ("/src/ModBase.h", "/src/core/ModBase.h"),
    ("F4VRCommon::", "F4CF::"),
    # the framework's submodule folder, renamed with its repo
    ("F4VR-CommonFramework", "FO4-CommonFramework"),
]

# a header a function or a value moved into, added where one of them is used and the header is not included
SYMBOL_HEADERS = {
    "vr/game/Hands.h": ["isPrimaryHand", "setWandsVisibility"],
    "vr/game/VRPlayerNodes.h": ["getVRPlayerNodes", "getPrimaryWandNode", "getThrowableWeaponNode", "getOffhandWandNode", "getPrimaryHandWandNode"],
    "core/input/InputBinding.h": ["DISABLED_BINDING"],
    "core/input/HapticPatterns.h": ["getHapticPattern"],
    "vr/render/StereoCamera.h": ["getStereoCameraConstants", "StereoCameraConstants"],
    "flat/render/ScreenSize.h": ["screenSize"],
    "vr/imgui/ImGuiThemeVR.h": ["panelStyle", "keyboardStyle"],
    "core/ModBase.h": ["flowFlagsAsPoint", "flowFlagsAsRotation"],
}
# ModBase takes the mod's name, version and config, then the Settings struct with designated initializers, in place of
# a Settings constructor of 3, 5, 6, 7 or 8 arguments, written Settings(...), Settings{...} or {...}: each argument's field
SETTINGS_ARG = r"\s*([^,(){}\s][^,(){}]*?)\s*"
SETTINGS_FIELDS = {
    3: ["name", "version", "config"],
    5: ["name", "version", "config", "trampolineAllocationSize", "setupMainGameLoop"],
    6: ["name", "version", "config", "logFileName", "trampolineAllocationSize", "setupMainGameLoop"],
    7: ["name", "f4seName", "version", "config", "logFileName", "trampolineAllocationSize", "setupMainGameLoop"],
    8: ["name", "f4seName", "version", "config", "logFileName", "trampolineAllocationSize", "setupMainGameLoop", "setupMainGameLoopLate"],
}
SETTINGS = [
    (re.compile(r"\bModBase\(\s*(?:Settings\s*[({]|\{)" + ",".join([SETTINGS_ARG] * count) + r"[)}]\s*\)"), fields) for count, fields in SETTINGS_FIELDS.items()
]
SETTINGS_REQUIRED = ("name", "version", "config")
SETTINGS_NAMES = ("f4seName", "logFileName")
# Settings::preloadRendering is gone: a designated initializer of it, and an assignment of it on a line of its own
PRELOAD_RENDERING = [
    re.compile(r"^[ \t]*_settings\.preloadRendering\s*=[^;\n]*;[ \t]*\r?\n", re.M),
    re.compile(r"\.preloadRendering\s*=[^,}\n]*,\s*"),
    re.compile(r",?\s*\.preloadRendering\s*=[^,}\n]*?(?=\s*\})"),
]
INCLUDE = re.compile(r'^(\s*#\s*include\s*")([^"]+)(")', re.M)
STRING = re.compile(r'"(?:[^"\\\n]|\\.)*"')
SUFFIXES = {".h", ".cpp", ".inl", ".rc", ".template"}


def upgrade_include(match):
    """
    An include of a framework header by its path under src/, as a mod writes it, gets the header's new path.
    """
    old = match.group(2)
    return match.group(1) + HEADERS.get(old, old) + match.group(3)


def rename_namespaces(text, path, found):
    """
    The old namespace names outside string literals become the new ones; those in a literal are noted in found.
    """
    out = []
    pos = 0
    for literal in STRING.finditer(text):
        out.append(rename_code(text[pos : literal.start()]))
        if any(rule.search(literal.group(0)) for rule, _ in NAMESPACES) and not literal.group(0).startswith('"#'):
            found.append((path, literal.group(0)))
        out.append(literal.group(0))
        pos = literal.end()
    out.append(rename_code(text[pos:]))
    return "".join(out)


def rename_code(text):
    for rule, new in NAMESPACES:
        text = rule.sub(new, text)
    return text


def rewrite_settings(text: str) -> str:
    """
    A ModBase built from a Settings constructor takes the name, version and config, then the other arguments as the
    Settings struct's designated initializers, each as it was.
    """

    def option(field: str, value: str, name: str) -> str | None:
        # a name field the same as the mod's name is its default; another that is no literal, as a string_view, is
        # made a string, which a designated initializer can't do by itself
        if field in SETTINGS_NAMES and value == name:
            return None
        if field in SETTINGS_NAMES and not value.startswith('"'):
            value = f"std::string({value})"
        return f".{field} = {value}"

    def rewritten(match: re.Match[str], fields: list[str]) -> str:
        args = dict(zip(fields, match.groups()))
        required = ", ".join(args[field] for field in SETTINGS_REQUIRED)
        given = (option(field, value, args["name"]) for field, value in args.items() if field not in SETTINGS_REQUIRED)
        options = ", ".join(text for text in given if text)
        return f"ModBase({required}, {{ {options} }})" if options else f"ModBase({required})"

    for rule, fields in SETTINGS:
        text = rule.sub(lambda match, fields=fields: rewritten(match, fields), text)
    return text


def drop_preload_rendering(text: str) -> str:
    """
    Settings::preloadRendering, set in ModBase's designated initializers or assigned in the constructor's body, is
    dropped, as the field is gone.
    """
    for rule in PRELOAD_RENDERING:
        text = rule.sub("", text)
    return text


def add_includes(text):
    """
    The headers of SYMBOL_HEADERS the text uses a symbol of and does not include, after its last include.
    """
    code = re.sub(r"//[^\n]*|/\*.*?\*/", "", text, flags=re.S)
    included = {match.group(2) for match in INCLUDE.finditer(text)}
    adds = [
        header
        for header, symbols in SYMBOL_HEADERS.items()
        if header not in included and any(re.search(r"\b" + re.escape(symbol) + r"\(", code) or re.search(r"\b" + re.escape(symbol) + r"\b", code) and symbol.isupper() for symbol in symbols)
    ]
    if not adds:
        return text
    matches = list(INCLUDE.finditer(text))
    at = matches[-1].end() if matches else 0
    newline = "\r\n" if "\r\n" in text else "\n"
    return text[:at] + "".join(f'{newline}#include "{header}"' for header in adds) + text[at:]


def main():
    if len(sys.argv) != 2:
        sys.exit("usage: upgrade_to_0_8.py <mod root>")
    root = pathlib.Path(sys.argv[1]).resolve()
    changed = []
    literals = []
    for folder in ("src", "tests"):
        for path in sorted((root / folder).rglob("*")):
            if path.suffix not in SUFFIXES or "external" in path.relative_to(root).parts:
                continue
            text = path.read_bytes().decode("utf-8")  # as it is, its line endings kept
            upgraded = INCLUDE.sub(upgrade_include, text)
            upgraded = rewrite_settings(upgraded)
            upgraded = drop_preload_rendering(upgraded)
            upgraded = rename_namespaces(upgraded, path, literals)
            upgraded = add_includes(upgraded)
            if upgraded != text:
                path.write_bytes(upgraded.encode("utf-8"))
                changed.append(path)

    cmake_files = [root / "CMakeLists.txt", *sorted((root / "tests").rglob("CMakeLists.txt")), *sorted((root / "cmake").glob("*.cmake"))]
    for cmake in cmake_files:
        if not cmake.exists() or "external" in cmake.relative_to(root).parts:
            continue
        text = cmake.read_bytes().decode("utf-8")
        upgraded = text
        for old, new in CMAKE_RULES:
            upgraded = upgraded.replace(old, new)
        if upgraded != text:
            cmake.write_bytes(upgraded.encode("utf-8"))
            changed.append(cmake)

    for path in changed:
        print("upgraded", path.relative_to(root))
    for path, literal in literals:
        print(f"check by hand, an old name in a string: {path.relative_to(root)}: {literal}")


if __name__ == "__main__":
    main()
