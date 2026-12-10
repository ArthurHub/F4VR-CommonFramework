#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "FlatPlacement.h"
#include "ImGuiCanvas.h"
#include "core/config/ConfigBase.h"
#include "core/input/InputBinding.h"

#ifdef ENABLE_FALLOUT_VR
namespace f4cf::vrui
{
    class UIButtonPanel;
    class UIContainer;
}
#endif

namespace f4cf::imgui
{
#ifdef ENABLE_FALLOUT_VR
    class UIImGuiPanel;
#endif

    /**
     * What a VR panel does when the player walks further than its recenter distance from it: comes back in front of
     * them, or is minimized or closed as the mod does it (PanelContent::minimizePressed, PanelContent::exitPressed).
     */
    enum class PanelWalkAway : std::uint8_t
    {
        Recenter,
        Minimize,
        Close
    };

    /**
     * A mod's panel as its config has it: the layout's size, where it stands in VR and how it is moved there, and its
     * window on the flat screen. A mod gives its defaults, and readPanelSettings reads the [Panel] keys over them.
     */
    struct PanelSettings
    {
        // VR: the room for the panel's rows, in vrui units of 48 layout pixels, which the scale makes larger; flat's
        // window is its shares of the screen, and its text its text size's
        float width = 24.0f;
        float height = 15.0f;

        // the least layout, which a key smaller than it is kept at, and the least window on flat
        float minWidth = 16.0f;
        float minHeight = 10.0f;

        // VR: the most layout, which a key larger than it and a drag of the corner are kept at; 0 for the most the
        // panel's texture may have, 85 units a side
        float maxWidth = 0.0f;
        float maxHeight = 0.0f;

        // VR: how large the panel is and where it stands from the player as it is put in front of them: game units ahead,
        // above the eyes (below for a negative one), and degrees its top is tilted back
        float scale = 6.0f;
        float distance = 160.0f;
        float elevation = -40.0f;
        float tilt = 6.0f;

        // VR: how much it curves toward the player, as its radius over its distance: at 1 its sides are as far from the
        // player as its middle, higher is flatter, and 0 is flat
        float curve = 1.0f;

        // VR: past this many game units from the player, the panel does what walkAway says; the mod's own choice, which
        // readPanelSettings keeps as the defaults have it
        float recenterDistance = 350.0f;
        PanelWalkAway walkAway = PanelWalkAway::Recenter;

        // VR: the binding held on the panel that moves it, and the seconds the panel takes to catch up with the hand
        // (vrui's WORLD_MOVE_SMOOTH_SECONDS)
        input::InputBinding moveBinding{ .hand = input::Hand::Any, .type = input::ActivationType::HoldDown, .button = vr::k_EButton_Grip, .duration = 0.3f };
        float moveSmoothing = 0.05f;

        // VR: the binding that puts the panel in front of the player again, which the mod checks as it sees fit
        input::InputBinding recenterBinding{ .hand = input::Hand::Offhand, .type = input::ActivationType::LongPress, .button = vr::k_EButton_SteamVR_Touchpad };

        // VR: Back, on the hand that points at the panel, which closes the keyboard too. The mod's own key, which
        // readPanelSettings keeps as the defaults have it
        input::InputBinding backBinding{ .hand = input::Hand::Any, .type = input::ActivationType::Tap, .button = vr::k_EButton_Grip };

        // flat: the window, as shares of the screen, and its text size
        FlatPanelShares window;
    };

    PanelSettings readPanelSettings(const toml::table& config, const PanelSettings& defaults);
    void savePanelWindow(ConfigBase& config, const FlatPanelShares& shares);

    /**
     * What a panel draws and what its parts tell the mod. The draws and the presses come while the game builds a frame or
     * goes over its UI elements, so each only draws or asks, and the mod does what is asked in its frame update.
     */
    struct PanelContent
    {
        // the panel's content
        std::function<void()> draw;

        // VR: the title over the wrist buttons that stand in for the minimized panel, and their presses; their words are
        // the framework's texts f4cf.wrist.restore and f4cf.wrist.exit. On flat, restorePressed comes as a menu that
        // took the panel's input closes, with minimizePressed as it opened (PanelSurface).
        std::string wristTitle;
        std::function<void()> restorePressed;
        std::function<void()> exitPressed;

        // VR: the player walked away from the panel and PanelSettings::walkAway minimizes it, which the mod does, as its
        // own Minimize does; Close calls exitPressed. Flat: another menu took the panel's input.
        std::function<void()> minimizePressed;

        // flat: the content of the badge that stands in for the minimized panel, as ImGui items, which size it
        std::function<void()> drawBadge;

        // flat: a drag of the window left it at these shares, which the surface keeps, with its text size
        std::function<void(const FlatPanelShares& shares)> windowChanged;

        // VR: the trigger on the panel's bottom right corner resized it to this size, in vrui units, which the surface
        // keeps, with the panel where the drag left it. With none the panel has no grip and is not resized.
        std::function<void(float width, float height)> panelResized;

        // while it is true, a row waits for a key: no drag of the window (flat) or the panel's corner (VR) starts, and on
        // flat the gamepad's B is that key and not Back
        std::function<bool()> keyAwaited;
    };

    /**
     * A mod's ImGui panel in the game and what stands in for it while it is minimized. In VR, one dedicated panel put in
     * front of the player and left in the world, which a hold of the move binding moves and the trigger on its bottom
     * right corner resizes (PanelContent::panelResized), and the row of Restore and Exit
     * on the offhand wrist; on flat, a window on the screen the mouse moves and resizes, at a scale of the screen's
     * height, and a badge at the screen's top right, and a menu that opens over the panel and takes its input, as another
     * mod's, minimizes it until that menu closes. The mod keeps its own lifecycle (when the panel opens, closes and is
     * minimized) and tells the surface; the game thread calls it. Its elements are named from the mod's name.
     */
    class PanelSurface
    {
    public:
        PanelSurface() = default;
        PanelSurface(const PanelSurface&) = delete;
        PanelSurface& operator=(const PanelSurface&) = delete;

        void open(PanelContent content, const PanelSettings& settings);
        void close();
        void setPanelShown(bool shown);
        void setMinimizedShown(bool shown);
        void recenter();
        void applyLook(const PanelSettings& settings);
        [[nodiscard]] bool backPressed() const;

        [[nodiscard]] bool isOpen() const
        {
            return _panel != nullptr;
        }

    private:
        PanelContent _content;
        PanelSettings _settings;

#ifdef ENABLE_FALLOUT_VR
        void createWristButtons();
        std::function<void()> walkedAwayHandler(PanelWalkAway walkAway);

        std::shared_ptr<UIImGuiPanel> _panel;
        std::shared_ptr<vrui::UIContainer> _wristButtons;
        std::shared_ptr<vrui::UIButtonPanel> _restoreButton;
        std::shared_ptr<vrui::UIButtonPanel> _exitButton;
#else
        bool placePanel(CanvasPlacement& out);
        bool placeBadge(CanvasPlacement& out);
        void followMenuTakingInput();

        std::unique_ptr<Canvas> _panel;
        std::unique_ptr<Canvas> _badge;

        // the scale the panel is drawn at this frame, which the badge is drawn at too
        float _scale = 1.0f;
        bool _badgeShown = false;

        // the menu that took the panel's input and minimized it, by its name, until it closes
        std::string _minimizedFor;
#endif
    };
}
