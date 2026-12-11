#pragma once

#include <array>
#include <atomic>
#include <format>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "vr/render/PrimitiveDrawRenderer.h"

namespace f4cf::input
{
    struct InputBinding;
}

namespace f4cf::debug
{
    // The overlay's colors and its frame buffer are the framework's generic primitive-drawing types;
    // aliased here so mods keep writing debug::Color / debug::colors::Red.
    using Color = render::Color;
    namespace colors = render::colors;

    /**
     * Immediate-mode in-world debug draw overlay: boxes, spheres, lines, arrows, axes, cones, HUD
     * text, and a value-watch table drawn on top of the VR view via a D3D11 wire renderer injected
     * at the OpenVR IVRCompositor::Submit hook.
     *
     * Contract (same semantics as Unreal DrawDebug* / Bullet debug draw):
     * - Call a draw method EVERY FRAME you want the shape visible (from onFrameUpdate); the command
     *   list auto-clears at each frame boundary. To make a shape disappear just stop calling.
     * - Pass sec > 0 to fire once and have the helper re-emit the shape for that many seconds
     *   (event flashes: "show a red sphere where the hit landed for 2s").
     * - All inputs are game-world coordinates (NiPoint3/NiTransform); physics callers convert via
     *   havokToGame() first.
     * - Game thread only (draw from the mod's onFrameUpdate); rendering happens on the render
     *   thread from a double-buffered snapshot.
     *
     * Zero cost until used: no hook is installed and the per-frame driver early-returns until the
     * first draw/watch call of the session; the OpenVR Submit hook + D3D resources are then
     * installed lazily. When the overlay is disabled (config bDebugDrawEnabled, setEnabled(false), or
     * the kDebugDrawToggleBinding hotkey) appends are skipped at the call site.
     *
     * Channels: setChannel()/channelScope() tags subsequent draws with a name so independent systems
     * can be toggled separately (config aDebugDrawDisabledChannels or setChannelEnabled()).
     *
     * Design + provenance: reference library knowledge-base/debug_draw_overlay.md (a generalization
     * of ROCK's DebugBodyOverlay).
     *
     * Credit: based on brunocatani work in https://github.com/brunocatani/ROCK
     */
    /**
     * Where a draw goes: Top, at Submit over everything, the game's menus and the panels too; UnderPanels, in the
     * game's player-space pass under the panels and the game's menus, still over the world, for views a panel works
     * with. The watch table is always on top.
     */
    enum class Layer : std::uint8_t
    {
        Top,
        UnderPanels
    };

    class DebugDraw
    {
    public:
        static DebugDraw& get();

        /**
         * RAII channel tag: draws issued while alive are tagged with the given channel; restores the
         * previous channel on destruction.
         */
        class ChannelScope
        {
        public:
            ChannelScope(DebugDraw& owner, const std::string_view channel)
                : _owner(owner),
                  _previous(owner._channel)
            {
                owner.setChannel(channel);
            }

            ~ChannelScope()
            {
                _owner.setChannel(_previous);
            }

            ChannelScope(const ChannelScope&) = delete;
            ChannelScope& operator=(const ChannelScope&) = delete;

        private:
            DebugDraw& _owner;
            std::string _previous;
        };

        /**
         * RAII layer: draws issued while alive go to the given layer, and their sec > 0 re-emits with them; restores
         * the previous layer on destruction.
         */
        class LayerScope
        {
        public:
            LayerScope(DebugDraw& owner, const Layer layer)
                : _owner(owner),
                  _previous(owner._layer)
            {
                owner._layer = layer;
            }

            ~LayerScope()
            {
                _owner._layer = _previous;
            }

            LayerScope(const LayerScope&) = delete;
            LayerScope& operator=(const LayerScope&) = delete;

        private:
            DebugDraw& _owner;
            Layer _previous;
        };

        LayerScope layerScope(const Layer layer)
        {
            return { *this, layer };
        }

        // --- master switch + channels ---
        void setEnabled(bool enabled);
        bool isEnabled() const;
        void setChannel(std::string_view channel);

        ChannelScope channelScope(const std::string_view channel)
        {
            return { *this, channel };
        }

        void setChannelEnabled(std::string_view channel, bool enabled);

        // --- parametric primitives (game-world coords; optional persist seconds) ---
        void line(const RE::NiPoint3& start, const RE::NiPoint3& end, const Color& color, float sec = 0);
        void point(const RE::NiPoint3& pos, float size, bool distanceScaled, const Color& color, float sec = 0);
        void arrow(const RE::NiPoint3& origin, const RE::NiPoint3& dir, float len, const Color& color, float sec = 0);
        void boxAabb(const RE::NiPoint3& center, const RE::NiPoint3& halfExtents, bool distanceScaled, const Color& color, float sec = 0);
        void boxObb(const RE::NiTransform& transform, const RE::NiPoint3& halfExtents, bool distanceScaled, const Color& color, float sec = 0);
        void sphere(const RE::NiPoint3& center, float radius, bool distanceScaled, const Color& color, float sec = 0, int rings = 3);
        void capsule(const RE::NiPoint3& start, const RE::NiPoint3& end, float radius, const Color& color, float sec = 0);
        void cone(const RE::NiPoint3& apex, const RE::NiPoint3& dir, float len, float fullAngleDeg, const Color& color, float sec = 0);
        void axes(const RE::NiTransform& transform, float len, float sec = 0);
        void grid(const RE::NiPoint3& center, float extent, float step, const Color& color, float sec = 0);

        // --- raw escape hatch: "any shape anywhere" ---
        void polyline(std::span<const RE::NiPoint3> points, const Color& color, bool closed = false, float sec = 0);
        void mesh(std::span<const RE::NiPoint3> vertices, std::span<const std::uint16_t> indices, const Color& color, float sec = 0);

        // --- convenience (resolve the node's world transform for you) ---
        void nodeAxes(const RE::NiAVObject* node, float len = 5.0f);
        void nodeBounds(const RE::NiAVObject* node, const Color& color, float sec = 0);

        // --- HUD ---
        void text(std::string_view str, float x, float y, const Color& color = colors::White, float size = 2.0f);
        void label(std::string_view str, const RE::NiPoint3& worldPos, const Color& color = colors::White, float size = 2.0f, float sec = 0);
        void watch(std::string_view name, std::string_view value, const Color& color = colors::White);

        /**
         * Watch any formattable value in the HUD table, auto-laid-out as a name column and a value
         * column, with rows grouped under a header for the channel they were watched on. color tints
         * the value only (e.g. red for a failing state); names are always dim. By default the table
         * floats a short distance in front of the HMD (horizontally centred, a little below the look
         * axis) so it reads in VR; watchAnchor / watchAnchorNode re-home it to any world point.
         */
        template <class T>
        void watch(const std::string_view name, const T& value, const Color& color = colors::White)
        {
            watch(name, std::string_view(std::format("{}", value)), color);
        }

        /**
         * Float the watch table at a world position instead of the default in-front-of-HMD spot, e.g.
         * pinned to the offhand controller as a wrist display. Immediate-mode: call each frame (it
         * resets every frame); unset falls back to the head HUD.
         */
        void watchAnchor(const RE::NiPoint3& worldPos);

        /**
         * Anchor the watch table to a node's world transform (typically the offhand wand). Convenience
         * over watchAnchor that resolves node->world.translate for you; no-op if node is null.
         */
        void watchAnchorNode(const RE::NiAVObject* node);

        /**
         * Convert a Havok-space point to game-world units for drawing (positions read from
         * hknpWorld/motion state). Not baked into the core API — most callers work in game space.
         */
        static RE::NiPoint3 havokToGame(const RE::NiPoint3& point);

        // --- per-frame driver, called by the framework only, GameRuntimeVR.cpp (no-ops until the first draw call) ---
        static void onFrameStart();
        static void onFrameEnd();

    private:
        DebugDraw() = default;

        /**
         * Where the default watch-table HUD sits in the view (config sDebugDrawHudPlacement). Bottom
         * row sits a little below centre; the Top row sits higher above it; the horizontal variants
         * bias the block left/right of centre.
         */
        enum class HudPlacement : std::uint8_t
        {
            Center,
            CenterLeft,
            CenterRight,
            CenterTop,
            CenterTopLeft,
            CenterTopRight,
        };

        bool isAppendActive() const
        {
            return _appendActive;
        }

        // this frame's draws of the current layer
        render::PrimitiveDraw& building()
        {
            return _layers[static_cast<std::size_t>(_layer)];
        }

        void refreshAppendActive();
        bool effectiveEnabled() const;
        void addLine(const RE::NiPoint3& start, const RE::NiPoint3& end, const Color& color, float sec);
        void circle(const RE::NiPoint3& center, const RE::NiPoint3& axisU, const RE::NiPoint3& axisV, float radius, const Color& color, float sec, int segments = 24);
        float distanceScale(const RE::NiPoint3& p) const;
        void handleToggleHotkey(const input::InputBinding& toggleBinding);
        void layoutWatchTable();
        bool isChannelEnabled(const std::string& channel) const;
        static HudPlacement parseHudPlacement(const std::string& text);
        // World point in front of the HMD for the default HUD, placed per _hudPlacement, when no
        // explicit watchAnchor is set; nullopt while the HMD node isn't available.
        std::optional<RE::NiPoint3> defaultHudAnchor() const;

        /**
         * A sec>0 shape segment retained on the game thread and re-emitted each frame until expiry.
         */
        struct TimedLine
        {
            render::LineSegment segment;
            Layer layer = Layer::Top;
            uint64_t expiryMs = 0;
        };

        /**
         * A sec>0 world label retained on the game thread and re-emitted each frame until expiry.
         */
        struct TimedLabel
        {
            std::string text;
            RE::NiPoint3 worldPos;
            Color color;
            float size = 2.0f;
            Layer layer = Layer::Top;
            uint64_t expiryMs = 0;
        };

        /**
         * One watch-table row, keyed by channel + name: the same name watched on two channels is two
         * rows, each under its own channel's header.
         */
        struct WatchRow
        {
            std::string channel;
            std::string name;
            std::string value;
            Color color;
        };

        // set on the first draw/watch call ever; gates all per-frame work (the zero-cost guarantee)
        inline static std::atomic<bool> s_everUsed{ false };

        // this frame's draws, one per layer, by Layer's value
        std::array<render::PrimitiveDraw, 2> _layers;
        Layer _layer = Layer::Top;
        std::vector<TimedLine> _persist;
        std::vector<TimedLabel> _persistLabels;
        std::vector<WatchRow> _watch;
        std::optional<RE::NiPoint3> _watchAnchor; // explicit world-anchor for the watch table; reset each frame
        std::set<std::string> _channelsSeen; // channels tagged onto draws this frame (one watch-table header each); reset each frame

        // widest watch value since the table's rows last changed (_watchLayoutKey), so a
        // right-aligned table holds still while its values change width; kept across frames
        float _watchValueColumnWidth = 0.0f;
        std::string _watchLayoutKey;
        RE::NiPoint3 _cameraPos{}; // head position captured this frame; drives distance-scaled markers + billboard labels
        std::size_t _rejectedLines = 0;

        // enable state: config value overridable at runtime (setEnabled / hotkey)
        bool _configEnabled = true;
        std::optional<bool> _enabledOverride;

        // channel gating: current tag + runtime overrides layered over the config-disabled set
        std::string _channel;
        bool _appendActive = true;
        std::unordered_set<std::string> _configDisabledChannels;
        std::vector<std::string> _configDisabledChannelsRaw;
        std::unordered_map<std::string, bool> _channelOverrides;

        // default-HUD placement, parsed from config on change
        HudPlacement _hudPlacement = HudPlacement::Center;
        std::string _hudPlacementRaw;
    };

    /**
     * Terse free-function facade: f4cf::debug::dd().line(...).
     */
    inline DebugDraw& dd()
    {
        return DebugDraw::get();
    }
}
