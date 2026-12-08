#include "core/imgui/PanelSurface.h"

#include <cmath>

#include "CanvasWindow.h"
#include "core/ModBase.h"
#include "core/game/GameUtils.h"
#include "core/imgui/ImGuiSettings.h"
#include "core/imgui/ImGuiTheme.h"
#include "core/imgui/InputSource.h"
#include "core/imgui/controls/Controls.h"
#include "flat/game/GameInput.h"
#include "flat/render/ScreenSize.h"

namespace
{
    // Esc, by F4SE's code: Back, which the framework keeps from the game while the panel takes the input
    constexpr std::uint32_t ESCAPE_KEY = 0x1B;

    // the room the badge's content is laid out in, in layout pixels: more than it takes, so the canvas follows its content
    constexpr f4cf::imgui::CanvasSize BADGE_ROOM{ .width = 640.0f, .height = 320.0f };

    /**
     * A name of one of the panel's canvases, from the mod's, which no other mod's panel has.
     */
    std::string canvasName(const char* part)
    {
        return f4cf::ModBase::get().getName() + "_" + part;
    }
}

namespace f4cf::imgui
{
    /**
     * Puts the panel on the screen: a dedicated, interactive canvas that is a window the mouse moves and resizes, which
     * takes the mouse and the keys while it is shown, and the badge of the minimized panel, hidden. A drag of the window
     * is kept as shares of the screen and told to the mod. None starts while a row waits for a key, which a press of a
     * mouse button picks.
     */
    void PanelSurface::open(PanelContent content, const PanelSettings& settings)
    {
        _content = std::move(content);
        _settings = settings;
        const float minWidth = settings.minWidth * CANVAS_PIXELS_PER_UNIT;
        const float minHeight = settings.minHeight * CANVAS_PIXELS_PER_UNIT;
        _panel = std::make_unique<Canvas>(canvasName("Panel"), static_cast<int>(minWidth), static_cast<int>(minHeight));
        // at this size it needs a texture of its own, and a list or a dialog it opens stays inside it
        _panel->setDedicated(true);
        _panel->setInteractive(true);
        setWindow(*_panel,
            { .minSize = { .width = minWidth, .height = minHeight },
                .onChanged =
                    [this](const CanvasRect& rect) {
                        const auto screen = render::screenSize();
                        const auto shares = flatPanelShares(screen.width, screen.height, rect.left, rect.top, rect.width, rect.height);
                        _settings.window = { .width = shares.width,
                            .height = shares.height,
                            .centerX = shares.centerX,
                            .centerY = shares.centerY,
                            .textSize = _settings.window.textSize };
                        if (_content.windowChanged) {
                            _content.windowChanged(_settings.window);
                        }
                    },
                .dragsAllowed =
                    [this] {
                        return !_content.keyAwaited || !_content.keyAwaited();
                    } });
        _panel->setContent(_content.draw);
        _panel->setPlacement([this](CanvasPlacement& out) {
            return placePanel(out);
        });

        _badge = std::make_unique<Canvas>(canvasName("Badge"), static_cast<int>(BADGE_ROOM.width), static_cast<int>(BADGE_ROOM.height));
        _badge->setAvailableContentSize(BADGE_ROOM);
        _badge->setContent(_content.drawBadge);
        _badge->setPlacement([this](CanvasPlacement& out) {
            return placeBadge(out);
        });
        _badgeShown = false;
        _minimizedFor.clear();
        applyLook(settings);
    }

    /**
     * Takes the panel and its badge off the screen.
     */
    void PanelSurface::close()
    {
        _panel.reset();
        _badge.reset();
        _badgeShown = false;
        _minimizedFor.clear();
    }

    /**
     * Shows or hides the panel. A show while the menu that took its input keeps it (InputSource::menuKeepsInput), as
     * DearModdingUI's or Fusion's, is refused: the panel stays hidden and the mod is told to minimize again. Under another framework
     * mod's panel it is shown, and its input menu, opened again, takes the input from that panel.
     */
    void PanelSurface::setPanelShown(const bool shown)
    {
        if (shown && !_minimizedFor.empty() && internal::InputSource::get().menuKeepsInput(_minimizedFor)) {
            logger::info("{} still takes the panel's input: kept minimized", _minimizedFor);
            _content.minimizePressed();
            return;
        }
        _panel->setVisible(shown);
    }

    void PanelSurface::setMinimizedShown(const bool shown)
    {
        _badgeShown = shown;
    }

    /**
     * Nothing on flat: the window stays where the mouse left it.
     */
    void PanelSurface::recenter()
    {}

    /**
     * Gives the panel and the badge the look of the theme that is set, and keeps the settings, whose window the panel's
     * placement follows each frame.
     */
    void PanelSurface::applyLook(const PanelSettings& settings)
    {
        _settings = settings;
        dressCanvas(*_panel, controls::get().theme());
        dressCanvas(*_badge, controls::get().theme());
    }

    /**
     * A press of Esc or of the gamepad's B while the panel is shown: the framework keeps it from the game then, so it does
     * not open the pause menu as well. While a row waits for a key, B is the key and not Back; Esc cancels the wait.
     */
    bool PanelSurface::backPressed() const
    {
        if (!_panel || !_panel->isVisible()) {
            return false;
        }
        const auto& input = game::GameInput::get();
        return input.wasPressed(ESCAPE_KEY) || (input.wasPressed(game::GameInput::GAMEPAD_B) && !(_content.keyAwaited && _content.keyAwaited()));
    }

    /**
     * The panel's window from the settings' shares of the screen, and its layout's size from it at the scale of its text
     * size, worked out each frame from the screen's size: the framework keeps it on the screen and at its least size.
     * The canvases are rasterized at that scale, so the text is sharp: the framework follows a change of it.
     */
    bool PanelSurface::placePanel(CanvasPlacement& out)
    {
        followMenuTakingInput();
        const auto screen = render::screenSize();
        const auto window = flatPanelWindow(screen.width, screen.height, _settings.window);
        _scale = window.scale;
        setSupersample(_scale);
        _panel->setPixelSize(static_cast<int>(std::lround(window.width / _scale)), static_cast<int>(std::lround(window.height / _scale)));
        out.screenX = window.left;
        out.screenY = window.top;
        out.screenScale = _scale;
        return true;
    }

    /**
     * The badge at the top right of the screen, at the panel's scale, while the panel is minimized and no game menu takes
     * the input: not over the Pip-Boy, a terminal or the pause menu. It is sized to its content once that is measured,
     * and shown from then.
     */
    bool PanelSurface::placeBadge(CanvasPlacement& out)
    {
        followMenuTakingInput();
        if (!_badgeShown || game::isGameMenuTakingInput()) {
            return false;
        }
        const auto& measured = _badge->measuredContentSize();
        if (measured) {
            const auto& padding = _badge->padding();
            const float edges = 2.0f * _badge->borderThickness();
            _badge->setPixelSize(static_cast<int>(std::ceil(measured->width + padding.left + padding.right + edges)),
                static_cast<int>(std::ceil(measured->height + padding.top + padding.bottom + edges)));
        }
        const auto screen = render::screenSize();
        const auto placement = flatBadgePlacement(screen.width, screen.height, static_cast<float>(_badge->pixelWidth()), _scale);
        out.screenX = placement.left;
        out.screenY = placement.top;
        out.screenScale = placement.scale;
        out.show = measured.has_value();
        return true;
    }

    /**
     * Minimizes the shown panel as a menu opens over it and takes its input, as another mod's, and shows it again as that
     * menu closes, through the mod's minimizePressed and restorePressed. A panel the player showed again over another
     * framework mod's panel is left shown. Run each frame from the panel's placement and the badge's, so only for a mod that gives all three.
     */
    void PanelSurface::followMenuTakingInput()
    {
        if (!_content.minimizePressed || !_content.restorePressed || !_content.drawBadge) {
            return;
        }
        if (_minimizedFor.empty()) {
            if (_panel->isVisible()) {
                auto menu = internal::InputSource::get().menuTakingInput();
                if (!menu.empty()) {
                    logger::info("{} takes the panel's input: minimized until it closes", menu);
                    _minimizedFor = std::move(menu);
                    _content.minimizePressed();
                }
            }
            return;
        }
        const auto* ui = RE::UI::GetSingleton();
        if (ui && ui->GetMenuOpen(RE::BSFixedString(_minimizedFor))) {
            return;
        }
        _minimizedFor.clear();
        if (!_panel->isVisible()) {
            logger::info("The menu that took the panel's input closed: shown again");
            _content.restorePressed();
        }
    }
}
