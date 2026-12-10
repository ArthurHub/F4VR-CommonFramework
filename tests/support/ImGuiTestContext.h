#pragma once

#include <algorithm>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>

#include "core/imgui/ImGuiCanvas.h"
#include "core/imgui/ImGuiFonts.h"
#include "core/imgui/ImGuiTheme.h"
#include "core/imgui/controls/Controls.h"
#include "core/imgui/controls/Targets.h"

// An ImGui context with no game and no renderer, set up as the framework's layer sets up its own, and a canvas's frames
// drawn in it as the layer draws them: F4CF::test_imgui, for a test of controls or of a mod's panel.
namespace f4cf::test
{
    /**
     * An ImGui context as the framework's layer sets up its own: no files, every event taken in the frame it is given in,
     * ImGui's dark style under the theme's, the canvas font in the theme's body size, and the glyphs rasterized at the
     * supersample, with no renderer. A theme given is set first, else the one set is kept. The controls start with
     * nothing held from another test, as they exist once for every test, and ImGui's errors are kept in `errors`, which a
     * panel that uses ImGui as it is meant to has none of. Its end gives the controls the framework's default theme back.
     */
    class ImGuiTestContext
    {
    public:
        explicit ImGuiTestContext(const ImVec2& displaySize, const std::optional<imgui::Theme>& theme = std::nullopt, const float supersample = 1.0f)
        {
            ImGui::CreateContext();
            auto& io = ImGui::GetIO();
            io.IniFilename = nullptr;
            io.LogFilename = nullptr;
            io.ConfigInputTrickleEventQueue = false;
            io.DisplaySize = displaySize;
            io.DisplayFramebufferScale = ImVec2(supersample, supersample);
            io.DeltaTime = 1.0f / 90.0f;
            io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
            ImGui::GetCurrentContext()->ErrorCallback = [](ImGuiContext*, void* errors, const char* message) {
                static_cast<std::vector<std::string>*>(errors)->emplace_back(message);
            };
            ImGui::GetCurrentContext()->ErrorCallbackUserData = &errors;

            auto& controls = imgui::controls::get();
            if (theme) {
                controls.setTheme(*theme);
            }
            ImGui::StyleColorsDark();
            imgui::internal::loadCanvasFont(controls.theme().bodyFontSize);
            controls.applyImGuiStyle();
            controls.reset();
            controls.closePopups();
            controls.setThumbstickSide(0.0f);
            // a reset keeps a text edit, as a search outlives its page: one a test left ends before this one's frames
            controls.endTextEdit();
        }

        ImGuiTestContext(const ImGuiTestContext&) = delete;
        ImGuiTestContext& operator=(const ImGuiTestContext&) = delete;

        ~ImGuiTestContext()
        {
            // a drag, an open list or a text edit this test left would take the first press or Back of a later test
            auto& controls = imgui::controls::get();
            controls.endTextEdit();
            controls.reset();
            controls.setTheme({});
            ImGui::DestroyContext();
        }

        // the errors ImGui reported, by their messages
        std::vector<std::string> errors;
    };

    /**
     * What a renderer does with ImGui's texture requests, here with no renderer: a texture stays its pixels, which a
     * render reads, and its id is the texture, so a request is only marked done.
     */
    inline void answerTextureRequests()
    {
        for (ImTextureData* tex : ImGui::GetPlatformIO().Textures) {
            if (tex->Status == ImTextureStatus_WantCreate || tex->Status == ImTextureStatus_WantUpdates) {
                tex->SetTexID(static_cast<ImTextureID>(reinterpret_cast<std::uintptr_t>(tex)));
                tex->SetStatus(ImTextureStatus_OK);
            } else if (tex->Status == ImTextureStatus_WantDestroy && tex->UnusedFrames > 0) {
                tex->SetTexID(ImTextureID_Invalid);
                tex->SetStatus(ImTextureStatus_Destroyed);
            }
        }
    }

    /**
     * One frame of a canvas as large as the display, as the framework's layer draws it dressed in the theme
     * (`imgui::dressCanvas`): the theme's glass and its accent border, half the border in from the edge, and the content
     * in a child inside the padding, with the targets from the canvas's top left. The theme's ImGui style is set before
     * it begins, the anti-aliasing fringe is one pixel of the supersample, and the texture requests are answered after
     * it. The pointer is where the ray is on the canvas, pressed while the trigger is held. What the layer draws over the
     * content in the canvas's window, as a corner's grip, is `chrome`.
     */
    inline void drawCanvasFrame(const std::function<void()>& content, const ImVec2& pointer, const bool pressed = false, const std::function<void()>& chrome = {})
    {
        constexpr auto WINDOW_FLAGS = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                                      ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoBackground |
                                      ImGuiWindowFlags_NoScrollbar;
        auto& io = ImGui::GetIO();
        auto& controls = imgui::controls::get();
        // a frame of the headset's 90 a second
        io.DeltaTime = 1.0f / 90.0f;
        io.AddMousePosEvent(pointer.x, pointer.y);
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, pressed);
        controls.updateImGuiStyle();
        ImGui::NewFrame();
        controls.beginFrame(io.DeltaTime);
        ImGui::GetDrawListSharedData()->InitialFringeScale = 1.0f / io.DisplayFramebufferScale.x;

        const auto& theme = controls.theme();
        const auto toU32 = [](const render::Color& color) {
            return ImGui::ColorConvertFloat4ToU32(ImVec4(color.r, color.g, color.b, color.a));
        };
        const float border = theme.panelBorderUnits * imgui::CANVAS_PIXELS_PER_UNIT;
        const float padding = theme.panelPaddingUnits * imgui::CANVAS_PIXELS_PER_UNIT;
        const float halfBorder = border * 0.5f;
        const ImVec2 windowMin(halfBorder, halfBorder);
        const ImVec2 windowMax(io.DisplaySize.x - halfBorder, io.DisplaySize.y - halfBorder);
        ImGui::SetNextWindowPos(windowMin);
        ImGui::SetNextWindowSize(ImVec2(windowMax.x - windowMin.x, windowMax.y - windowMin.y));
        ImGui::PushStyleColor(ImGuiCol_Text, toU32(theme.accent));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::Begin("Canvas", nullptr, WINDOW_FLAGS);
        ImGui::PopStyleVar(2);

        auto* drawList = ImGui::GetWindowDrawList();
        const float rounding = (std::max)(0.0f, theme.panelCornerUnits * imgui::CANVAS_PIXELS_PER_UNIT - halfBorder);
        drawList->AddRectFilled(windowMin, windowMax, toU32(theme.glass), rounding);
        drawList->AddRect(windowMin, windowMax, toU32(theme.accent), rounding, border);

        const ImVec2 contentMin(windowMin.x + padding + halfBorder, windowMin.y + padding + halfBorder);
        const ImVec2 contentSize(io.DisplaySize.x - (padding + border) * 2.0f, io.DisplaySize.y - (padding + border) * 2.0f);
        ImGui::PushClipRect(contentMin, ImVec2(contentMin.x + contentSize.x, contentMin.y + contentSize.y), true);
        ImGui::SetCursorPos(ImVec2(padding + halfBorder, padding + halfBorder));
        if (ImGui::BeginChild("content", contentSize, ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground)) {
            ImGui::BeginGroup();
            imgui::controls::targets().beginCanvas(ImVec2(0.0f, 0.0f));
            content();
            ImGui::EndGroup();
        }
        ImGui::EndChild();
        ImGui::PopClipRect();
        if (chrome) {
            chrome();
        }
        ImGui::End();
        ImGui::PopStyleColor();
        controls.endFrame();
        ImGui::Render();
        answerTextureRequests();
    }
}
