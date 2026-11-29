#include "ImGuiDevBench.h"

#include <chrono>
#include <filesystem>
#include <format>

#include "ImGuiSnapshot.h"
#include "ImGuiTheme.h"
#include "controls/Controls.h"
#include "controls/Targets.h"
#include "core/ModBase.h"
#include "core/devbench/DevBench.h"

// The ImGui layer's actions of the mod's devbench tool: the canvases' texture, the controls' theme and their targets.
namespace f4cf::imgui::internal
{
    namespace
    {
        using json = nlohmann::json;

        // a snapshot of the canvases waits for the render thread to read them back, 1-3 frames, and fails as none is shown,
        // well before devbench's stall watchdog
        constexpr auto SNAPSHOT_TIMEOUT = std::chrono::milliseconds(3000);

        /**
         * Listener thread: saves the texture the mod's ImGui canvases are drawn into as a PNG, at the path asked or as a
         * new file in the mod's folder of config::modsConfigPath(). It waits here for the render thread to read it back, so neither the
         * game thread nor a frame waits for it.
         */
        json saveCanvasSnapshot(const json& args)
        {
            std::filesystem::path path = devbench::argString(args, "path");
            if (path.empty()) {
                const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
                path = std::filesystem::path(config::modsConfigPath()) / ModBase::get().getName() / "snapshots" / std::format("snapshot-{:%Y%m%d-%H%M%S}.png", now);
            }
            const auto saved = saveSnapshot(path, SNAPSHOT_TIMEOUT);
            if (!saved) {
                throw std::runtime_error(saved.error());
            }
            return { { "path", saved->path.string() }, { "width", saved->width }, { "height", saved->height }, { "dedicated", saved->dedicated } };
        }

        /**
         * Game thread, as the frames read the theme: drops the fields set here with reset, then sets those of set, and
         * answers the theme drawn. A set that is not valid is an error before anything, the reset too, is done.
         */
        json theme(const json& args)
        {
            auto& controls = imgui::controls::get();
            const auto set = args.find("set");
            const bool hasSet = set != args.end() && !set->is_null();
            if (hasSet) {
                if (const auto valid = themeWithFields({}, *set); !valid) {
                    throw std::invalid_argument(valid.error() + ": nothing is set");
                }
            }
            if (devbench::argBool(args, "reset")) {
                controls.clearThemeOverride();
            }
            if (hasSet) {
                if (const auto overridden = controls.overrideTheme(*set); !overridden) {
                    throw std::invalid_argument(overridden.error() + ": nothing is set");
                }
            }
            json overridden = json::array();
            for (const auto name : controls.overriddenThemeFields()) {
                overridden.push_back(std::string(name));
            }
            return { { "fields", themeJson(controls.theme()) }, { "overridden", overridden } };
        }

        /**
         * Game thread, as the frames record them: the targets and scrolls of the last frame. The first call starts the
         * recording, for the rest of the session, so it answers none; a frame later there are.
         */
        json readTargets(const json&)
        {
            auto& recorder = controls::targets();
            const bool recording = recorder.isRecording();
            recorder.setRecording(true);
            auto targets = json::array();
            auto scrolls = json::array();
            if (recording) {
                for (const auto& target : recorder.targets()) {
                    json entry = { { "kind", target.kind },
                        { "key", target.key },
                        { "x", target.rect.Min.x },
                        { "y", target.rect.Min.y },
                        { "width", target.rect.GetWidth() },
                        { "height", target.rect.GetHeight() } };
                    if (!target.path.empty()) {
                        entry["path"] = target.path;
                    }
                    targets.push_back(std::move(entry));
                }
                for (const auto& scroll : recorder.scrolls()) {
                    scrolls.push_back({ { "area", scroll.area }, { "y", scroll.y }, { "max", scroll.max } });
                }
            }
            return { { "recording", recording }, { "targets", std::move(targets) }, { "scrolls", std::move(scrolls) } };
        }
    }

    /**
     * Adds the ImGui layer's actions to the mod's devbench tool, once, as the first canvas is built: a mod that builds
     * none has none of them, and links none of this.
     */
    void addDevbenchActions()
    {
        using devbench::argument;
        devbench::internal::addFrameworkAction({ "snapshot",
            "save the texture the mod's ImGui canvases are drawn into as a PNG: a dedicated panel's own texture is that panel, the "
            "atlas the canvases share has each canvas in its place. Read back from the next frame that draws a canvas, so it fails "
            "while none is shown. Answers the path, width, height and dedicated",
            { { "path",
                argument("string",
                    "snapshot: the PNG file to write; by default a new one in the mod's snapshots folder under "
                    "Mods_Config in My Games") } },
            &saveCanvasSnapshot,
            devbench::RunOn::Listener });
        devbench::internal::addFrameworkAction({ "theme",
            "the theme the framework's ImGui controls are drawn in, which tunes a look live: fields, each field by its name, a color "
            "as [r, g, b, a] from 0 to 255 and a size as a number, and overridden, the names of the fields set here. reset drops "
            "them first; set sets fields over the mod's theme, which stay over each theme the mod sets until a reset. The controls, "
            "ImGui's style and the keyboard follow from the next frame; a panel's edge and background as the mod gives the panel "
            "its style again",
            { { "set",
                  argument("object",
                      "theme: the fields to set and their values, as fields answers them, e.g. {\"accent\": [255, 180, 60, 255], "
                      "\"space2\": 6}; a name that is no field, a value of the wrong shape or a number out of its range (no size below 0, "
                      "a control height or font size below 1, an opacity above 1) is an error, and nothing is set") },
                { "reset", argument("boolean", "theme: drop the fields set here first, so the mod's theme is drawn as it set it") } },
            &theme });
        devbench::internal::addFrameworkAction({ "targets",
            "where the targets of the mod's ImGui panel were in its last frame, for a test that points the controllers at them: each "
            "with its kind and key, x, y, width and height, the part of it that was shown, in the canvas's pixels from its top left, "
            "the space the ImGui pointer's place on a canvas is in, and path where it has one. The framework's controls record button (a button by its label), "
            "option (an option of the open list by its text, and the action under them), search (a search field, Field while it is "
            "not edited and Clear while it has a query), crumb (a title bar's crumb by its text), titleButton (a title bar's button "
            "by its name) and row (a labelled control's row by its label); the mod's own kinds are in its docs. "
            "scrolls has each list that was drawn with its area (list for an open list's, tree and page for a navigation pane's rows "
            "and the content's pane), y (how far it is scrolled) and max (how "
            "far it can be). The first call starts keeping them and answers recording false with none; ask again after a frame",
            json::object(),
            &readTargets });
    }
}
