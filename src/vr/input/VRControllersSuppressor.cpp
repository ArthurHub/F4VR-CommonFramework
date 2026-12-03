// ReSharper disable CppClangTidyBugproneMultiLevelImplicitPointerConversion
#include "VRControllersSuppressor.h"

#include <Windows.h>
#include <ranges>

#include <optional>
#include <utility>

#include "core/input/InputBindingParser.h"
#include "core/perf/Perf.h"

namespace f4cf::input
{
    namespace
    {
        // Per-thread "this is our own read" depth. Non-zero while a SelfControllerReadScope is alive on
        // the calling thread; the hook then returns raw state instead of suppressing. A counter (not a
        // bool) so nested scopes compose. Lives on the reading thread, never touched by the OpenVR
        // polling thread that serves the game's own reads.
        thread_local int t_selfReadDepth = 0;

        // True when the current thread is inside one or more SelfControllerReadScope guards.
        bool isSelfControllerRead()
        {
            return t_selfReadDepth > 0;
        }
    }

    VRControllersSuppressor& VRControllersSuppressor::get()
    {
        static VRControllersSuppressor instance;
        return instance;
    }

    SelfControllerReadScope::SelfControllerReadScope()
    {
        ++t_selfReadDepth;
    }

    SelfControllerReadScope::~SelfControllerReadScope()
    {
        --t_selfReadDepth;
    }

    namespace
    {
        // IVRSystem vtable indices for the controller-state polls. Verified against ROCK
        // InputRemapRuntime.cpp:30-31 (gold) and F4VRControlsConfig RE (silver); consistent across
        // the OpenVR build shipped with FO4VR. These are interface-version constants, not module
        // offsets, so no AddressLib ID / VR-vs-NG split is needed.
        constexpr int VTABLE_INDEX_GET_CONTROLLER_STATE = 34;
        constexpr int VTABLE_INDEX_GET_CONTROLLER_STATE_WITH_POSE = 35;

        // Bit mask of all analog axes (bits 0..k_unControllerStateAxisCount-1).
        constexpr uint8_t ALL_AXES_MASK = (1u << vr::k_unControllerStateAxisCount) - 1u;

        /**
         * Overwrites one pointer-sized vtable slot, saving the previous entry into `original` first: the game polls on
         * other threads, and a poll that reaches the hook the moment it is written calls on through `original`.
         * Idempotent: if the slot already holds the hook, it leaves it and reports success.
         */
        template <class Fn>
        bool patchVtableSlot(void** slot, void* hook, Fn& original)
        {
            if (!slot) {
                return false;
            }
            if (*slot == hook) {
                return original != nullptr; // already installed
            }
            DWORD oldProtect = 0;
            if (!VirtualProtect(slot, sizeof(void*), PAGE_EXECUTE_READWRITE, &oldProtect)) {
                return false;
            }
            original = reinterpret_cast<Fn>(*slot);
            std::atomic_thread_fence(std::memory_order_release);
            *slot = hook;
            FlushInstructionCache(GetCurrentProcess(), slot, sizeof(void*));
            VirtualProtect(slot, sizeof(void*), oldProtect, &oldProtect);
            return true;
        }
    }

    /**
     * Patches IVRSystem vtable slots 34/35 once. vr::VRSystem() must be live; returns false (retry
     * next frame) until it is and both slots are patched.
     */
    bool VRControllersSuppressor::initialize()
    {
        if (_installed.load(std::memory_order_acquire)) {
            return true;
        }

        auto* system = vr::VRSystem();
        if (!system) {
            return false;
        }

        // The vtable pointer sits at offset 0 of the COM-style interface object.
        void** vtable = *reinterpret_cast<void***>(system);

        // a slot patched by an earlier try stays patched, with its original, and is not written again
        const bool ok1 = patchVtableSlot(&vtable[VTABLE_INDEX_GET_CONTROLLER_STATE], reinterpret_cast<void*>(&hookedGetControllerState), _origGetControllerState);
        const bool ok2 =
            patchVtableSlot(&vtable[VTABLE_INDEX_GET_CONTROLLER_STATE_WITH_POSE], reinterpret_cast<void*>(&hookedGetControllerStateWithPose), _origGetControllerStateWithPose);

        if (!ok1 || !ok2) {
            if (!_loggedInstallFailed) {
                _loggedInstallFailed = true;
                logger::warn("VRControllersSuppressor: failed to patch IVRSystem vtable, will retry every frame");
            }
            return false;
        }

        _installed.store(true, std::memory_order_release);
        logger::info("VRControllersSuppressor: IVRSystem vtable hook installed (slots 34/35)");
        return true;
    }

    /**
     * Per-frame driver: keeps retrying the installation until it succeeds and refreshes the cached
     * left-handed flag and physical left-controller index used to resolve logical hands.
     */
    void VRControllersSuppressor::update(const bool isLeftHanded)
    {
        F4CF_PERF_FUNCTION();

        _leftHanded.store(isLeftHanded, std::memory_order_relaxed);

        auto* system = vr::VRSystem();
        if (!system) {
            return;
        }
        _leftIndex.store(system->GetTrackedDeviceIndexForControllerRole(vr::TrackedControllerRole_LeftHand), std::memory_order_relaxed);

        if (!_installed.load(std::memory_order_acquire)) {
            initialize();
        }
    }

    /**
     * True when an owner suppresses nothing on either hand, so it can be pruned from the map.
     */
    bool VRControllersSuppressor::isOwnerEmpty(const OwnerMask& owner)
    {
        return owner.left == SideMask{} && owner.right == SideMask{};
    }

    /**
     * Finds (or, when mayCreate, inserts) the owner, applies fn to its mask, prunes it if it ends up
     * empty, then republishes the aggregate -- but only when fn actually changed the mask, so an
     * idempotent every-frame suppress costs just a map lookup. A release on an unknown owner is a
     * no-op. Main thread only.
     */
    template <class Fn>
    void VRControllersSuppressor::editOwner(const std::string_view key, const bool mayCreate, Fn&& fn)
    {
        auto it = _owners.find(key);
        if (it == _owners.end()) {
            if (!mayCreate) {
                return; // nothing to clear for an unknown owner
            }
            it = _owners.emplace(std::string(key), OwnerMask{}).first;
        }
        const OwnerMask before = it->second;
        fn(it->second);
        const bool changed = it->second != before;
        if (isOwnerEmpty(it->second)) {
            _owners.erase(it);
        }
        if (changed) {
            republishAggregate();
            logState(key, "updated");
        }
    }

    /**
     * Recomputes the union of every owner's masks and publishes it into the per-hand atomics the
     * hook reads.
     */
    void VRControllersSuppressor::republishAggregate()
    {
        uint64_t leftButtons = 0, rightButtons = 0;
        uint8_t leftAxes = 0, rightAxes = 0;
        uint8_t leftInverted = 0, rightInverted = 0;
        for (const auto& owner : _owners | std::views::values) {
            leftButtons |= owner.left.buttons;
            leftAxes |= owner.left.axes;
            leftInverted |= owner.left.invertedAxes;
            rightButtons |= owner.right.buttons;
            rightAxes |= owner.right.axes;
            rightInverted |= owner.right.invertedAxes;
        }
        _left.buttons.store(leftButtons, std::memory_order_release);
        _left.axes.store(leftAxes, std::memory_order_release);
        _left.invertedAxes.store(leftInverted, std::memory_order_release);
        _right.buttons.store(rightButtons, std::memory_order_release);
        _right.axes.store(rightAxes, std::memory_order_release);
        _right.invertedAxes.store(rightInverted, std::memory_order_release);
    }

    /**
     * Logs the effective per-hand masks and owner count at debug level. Called only on real changes,
     * so it is at most one line per suppression transition -- never per frame.
     */
    void VRControllersSuppressor::logState(const std::string_view key, const char* const action) const
    {
        logger::debug("suppressor(): {} '{}' -> L(btn=0x{:X} ax=0x{:X} inv=0x{:X}) R(btn=0x{:X} ax=0x{:X} inv=0x{:X}); {} owner(s)",
            action,
            key,
            _left.buttons.load(std::memory_order_relaxed),
            static_cast<unsigned>(_left.axes.load(std::memory_order_relaxed)),
            static_cast<unsigned>(_left.invertedAxes.load(std::memory_order_relaxed)),
            _right.buttons.load(std::memory_order_relaxed),
            static_cast<unsigned>(_right.axes.load(std::memory_order_relaxed)),
            static_cast<unsigned>(_right.invertedAxes.load(std::memory_order_relaxed)),
            _owners.size());
    }

    namespace
    {
        /**
         * One hand's mask by the input binding grammar's names (InputBindingParser), so an event reads like a config
         * binding. Axis bits index rAxis, which is what Axis numbers.
         */
        nlohmann::json axisNamesJson(const uint8_t axes)
        {
            nlohmann::json axisNames = nlohmann::json::array();
            for (uint32_t axis = 0; axis < 8; ++axis) {
                if (axes & (1u << axis)) {
                    axisNames.push_back(axisName(static_cast<Axis>(axis)));
                }
            }
            return axisNames;
        }

        nlohmann::json sideJson(const uint64_t buttons, const uint8_t axes, const uint8_t invertedAxes)
        {
            return { { "buttons", buttonNames(buttons) }, { "axes", axisNamesJson(axes) }, { "invertedAxes", axisNamesJson(invertedAxes) } };
        }
    }

    /**
     * The suppression as it is now, which devbench's input action answers: each owner with its masks, and the effective
     * union every owner adds up to, per physical hand, by the input binding grammar's names. Main thread only.
     */
    nlohmann::json VRControllersSuppressor::toJson() const
    {
        auto owners = nlohmann::json::array();
        for (const auto& [key, owner] : _owners) {
            owners.push_back({ { "owner", key },
                { "left", sideJson(owner.left.buttons, owner.left.axes, owner.left.invertedAxes) },
                { "right", sideJson(owner.right.buttons, owner.right.axes, owner.right.invertedAxes) } });
        }
        return { { "owners", std::move(owners) },
            { "effective",
                { { "left",
                      sideJson(_left.buttons.load(std::memory_order_relaxed), _left.axes.load(std::memory_order_relaxed), _left.invertedAxes.load(std::memory_order_relaxed)) },
                    { "right",
                        sideJson(_right.buttons.load(std::memory_order_relaxed),
                            _right.axes.load(std::memory_order_relaxed),
                            _right.invertedAxes.load(std::memory_order_relaxed)) } } } };
    }

    /**
     * Suppresses a button on the given hand for `key`; persists until that key releases it.
     */
    void VRControllersSuppressor::suppress(const std::string_view key, const Hand hand, const vr::EVRButtonId button)
    {
        setSuppressed(key, hand, button, true);
    }

    /**
     * Stops `key` suppressing a button on the given hand.
     */
    void VRControllersSuppressor::release(const std::string_view key, const Hand hand, const vr::EVRButtonId button)
    {
        setSuppressed(key, hand, button, false);
    }

    /**
     * Suppresses the input a binding reads, on the binding's own hand: its backing axis for an
     * AxisDirection binding, otherwise its button. Mirrors VRControllersManager::check(binding), so a binding of
     * any hand suppresses its input on both.
     */
    void VRControllersSuppressor::suppress(const std::string_view key, const InputBinding& binding)
    {
        if (binding.hand == Hand::Any) {
            suppress(key, binding.on(Hand::Primary));
            suppress(key, binding.on(Hand::Offhand));
        } else if (binding.type == ActivationType::AxisDirection) {
            suppressAxis(key, binding.hand, binding.axis);
        } else {
            suppress(key, binding.hand, binding.button);
        }
    }

    /**
     * Stops `key` suppressing the input a binding reads (the counterpart to suppress(key, binding)).
     */
    void VRControllersSuppressor::release(const std::string_view key, const InputBinding& binding)
    {
        if (binding.hand == Hand::Any) {
            release(key, binding.on(Hand::Primary));
            release(key, binding.on(Hand::Offhand));
        } else if (binding.type == ActivationType::AxisDirection) {
            releaseAxis(key, binding.hand, binding.axis);
        } else {
            release(key, binding.hand, binding.button);
        }
    }

    /**
     * Sets or clears `key`'s suppression for a button. Analog-backed buttons (trigger/grip/thumbstick-
     * click) also toggle their backing axis, because the game re-derives those presses from rAxis.
     */
    void VRControllersSuppressor::setSuppressed(const std::string_view key, const Hand hand, const vr::EVRButtonId button, const bool suppressed)
    {
        if (hand == Hand::Any) {
            setSuppressed(key, Hand::Left, button, suppressed);
            setSuppressed(key, Hand::Right, button, suppressed);
            return;
        }
        const bool left = isLeftHand(hand);
        const uint64_t bit = 1ull << button;
        const int axis = backingAxisIndex(button);
        editOwner(key, suppressed, [&](OwnerMask& owner) {
            SideMask& side = left ? owner.left : owner.right;
            if (suppressed) {
                side.buttons |= bit;
                if (axis >= 0) {
                    side.axes |= static_cast<uint8_t>(1u << axis);
                }
            } else {
                side.buttons &= ~bit;
                if (axis >= 0) {
                    side.axes &= static_cast<uint8_t>(~(1u << axis));
                }
            }
        });
    }

    /**
     * True if the button is currently suppressed on the given hand by any owner.
     */
    bool VRControllersSuppressor::isSuppressed(const Hand hand, const vr::EVRButtonId button) const
    {
        if (hand == Hand::Any) {
            return isSuppressed(Hand::Left, button) || isSuppressed(Hand::Right, button);
        }
        const HandMask& mask = isLeftHand(hand) ? _left : _right;
        return (mask.buttons.load(std::memory_order_acquire) & (1ull << button)) != 0;
    }

    /**
     * True if `key` specifically is suppressing the button on the given hand.
     */
    bool VRControllersSuppressor::isSuppressedBy(const std::string_view key, const Hand hand, const vr::EVRButtonId button) const
    {
        if (hand == Hand::Any) {
            return isSuppressedBy(key, Hand::Left, button) || isSuppressedBy(key, Hand::Right, button);
        }
        const auto it = _owners.find(key);
        if (it == _owners.end()) {
            return false;
        }
        const SideMask& side = isLeftHand(hand) ? it->second.left : it->second.right;
        return (side.buttons & (1ull << button)) != 0;
    }

    /**
     * Suppresses one analog axis on the given hand for `key`.
     */
    void VRControllersSuppressor::suppressAxis(const std::string_view key, const Hand hand, const Axis axis)
    {
        setAxisSuppressed(key, hand, axis, true);
    }

    /**
     * Stops `key` suppressing one analog axis on the given hand.
     */
    void VRControllersSuppressor::releaseAxis(const std::string_view key, const Hand hand, const Axis axis)
    {
        setAxisSuppressed(key, hand, axis, false);
    }

    /**
     * Sets or clears `key`'s suppression for one analog axis; out-of-range axes are ignored.
     */
    void VRControllersSuppressor::setAxisSuppressed(const std::string_view key, const Hand hand, const Axis axis, const bool suppressed)
    {
        if (hand == Hand::Any) {
            setAxisSuppressed(key, Hand::Left, axis, suppressed);
            setAxisSuppressed(key, Hand::Right, axis, suppressed);
            return;
        }
        const auto axisIndex = static_cast<int>(axis);
        if (std::cmp_greater_equal(axisIndex, vr::k_unControllerStateAxisCount)) {
            return;
        }
        const bool left = isLeftHand(hand);
        const uint8_t bit = static_cast<uint8_t>(1u << axisIndex);
        editOwner(key, suppressed, [&](OwnerMask& owner) {
            SideMask& side = left ? owner.left : owner.right;
            if (suppressed) {
                side.axes |= bit;
            } else {
                side.axes &= static_cast<uint8_t>(~bit);
            }
        });
    }

    /**
     * Sets or clears `key`'s inversion of one analog axis: the game reads its .x and .y negated. Inverted by any owner
     * is inverted once, and a suppressed axis stays zero. Out-of-range axes are ignored.
     */
    void VRControllersSuppressor::setAxisInverted(const std::string_view key, const Hand hand, const Axis axis, const bool inverted)
    {
        if (hand == Hand::Any) {
            setAxisInverted(key, Hand::Left, axis, inverted);
            setAxisInverted(key, Hand::Right, axis, inverted);
            return;
        }
        const auto axisIndex = static_cast<int>(axis);
        if (std::cmp_greater_equal(axisIndex, vr::k_unControllerStateAxisCount)) {
            return;
        }
        const bool left = isLeftHand(hand);
        const uint8_t bit = static_cast<uint8_t>(1u << axisIndex);
        editOwner(key, inverted, [&](OwnerMask& owner) {
            SideMask& side = left ? owner.left : owner.right;
            if (inverted) {
                side.invertedAxes |= bit;
            } else {
                side.invertedAxes &= static_cast<uint8_t>(~bit);
            }
        });
    }

    /**
     * Suppresses every analog axis on the given hand for `key`.
     */
    void VRControllersSuppressor::suppressAllAxes(const std::string_view key, const Hand hand)
    {
        setAllAxesSuppressed(key, hand, true);
    }

    /**
     * Releases `key`'s suppression of every analog axis on the given hand.
     */
    void VRControllersSuppressor::releaseAllAxes(const std::string_view key, const Hand hand)
    {
        setAllAxesSuppressed(key, hand, false);
    }

    /**
     * Sets or clears `key`'s suppression for all analog axes on the hand in a single masked op.
     */
    void VRControllersSuppressor::setAllAxesSuppressed(const std::string_view key, const Hand hand, const bool suppressed)
    {
        if (hand == Hand::Any) {
            setAllAxesSuppressed(key, Hand::Left, suppressed);
            setAllAxesSuppressed(key, Hand::Right, suppressed);
            return;
        }
        const bool left = isLeftHand(hand);
        editOwner(key, suppressed, [&](OwnerMask& owner) {
            SideMask& side = left ? owner.left : owner.right;
            if (suppressed) {
                side.axes |= ALL_AXES_MASK;
            } else {
                side.axes &= static_cast<uint8_t>(~ALL_AXES_MASK);
            }
        });
    }

    /**
     * Suppresses every button and analog axis on the given hand for `key`.
     */
    void VRControllersSuppressor::suppressAll(const std::string_view key, const Hand hand)
    {
        setAllSuppressed(key, hand, true);
    }

    /**
     * Suppresses every button and analog axis on both hands for `key`.
     */
    void VRControllersSuppressor::suppressAll(const std::string_view key)
    {
        setAllSuppressed(key, true);
    }

    /**
     * Sets or clears `key`'s suppression of every button and analog axis on the given hand. Setting
     * all 64 button bits makes the game see no press at all on that hand.
     */
    void VRControllersSuppressor::setAllSuppressed(const std::string_view key, const Hand hand, const bool suppressed)
    {
        if (hand == Hand::Any) {
            setAllSuppressed(key, Hand::Left, suppressed);
            setAllSuppressed(key, Hand::Right, suppressed);
            return;
        }
        const bool left = isLeftHand(hand);
        editOwner(key, suppressed, [&](OwnerMask& owner) {
            SideMask& side = left ? owner.left : owner.right;
            if (suppressed) {
                side.buttons = ~0ull;
                side.axes = ALL_AXES_MASK;
            } else {
                side.buttons = 0;
                side.axes = 0;
            }
        });
    }

    /**
     * Sets or clears `key`'s suppression of every button and analog axis on both hands.
     */
    void VRControllersSuppressor::setAllSuppressed(const std::string_view key, const bool suppressed)
    {
        setAllSuppressed(key, Hand::Left, suppressed);
        setAllSuppressed(key, Hand::Right, suppressed);
    }

    /**
     * Drops everything `key` suppressed on both hands and republishes the aggregate.
     */
    void VRControllersSuppressor::release(const std::string_view key)
    {
        const auto it = _owners.find(key);
        if (it != _owners.end()) {
            _owners.erase(it);
            republishAggregate();
            logState(key, "released owner");
        }
    }

    /**
     * Wipes every owner and clears the published masks. For lifecycle reload (clean slate).
     */
    void VRControllersSuppressor::reset()
    {
        _owners.clear();
        _left.buttons.store(0, std::memory_order_release);
        _left.axes.store(0, std::memory_order_release);
        _left.invertedAxes.store(0, std::memory_order_release);
        _right.buttons.store(0, std::memory_order_release);
        _right.axes.store(0, std::memory_order_release);
        _right.invertedAxes.store(0, std::memory_order_release);
        logger::info("suppressor(): reset (all owners cleared)");
    }

    /**
     * Resolves a logical hand to its physical side (true == left). Mirrors VRControllersManager::getHand:
     * Primary is the dominant hand (right unless left-handed); Offhand is the other. Hand::Any is both, which the
     * callers split before they get here.
     */
    bool VRControllersSuppressor::isLeftHand(const Hand hand) const
    {
        const bool leftHanded = _leftHanded.load(std::memory_order_relaxed);
        switch (hand) {
        case Hand::Primary:
            return leftHanded;
        case Hand::Offhand:
            return !leftHanded;
        case Hand::Left:
            return true;
        case Hand::Right:
        default:
            return false;
        }
    }

    /**
     * Maps an analog-backed button to the rAxis index the game can re-derive its press from, or -1.
     */
    int VRControllersSuppressor::backingAxisIndex(const vr::EVRButtonId button)
    {
        // Axis0...Axis4 buttons (32..36) ARE rAxis[0..4] (thumbstick-click=0, trigger=1, ...).
        if (button >= vr::k_EButton_Axis0 && button <= vr::k_EButton_Axis4) {
            return static_cast<int>(button) - static_cast<int>(vr::k_EButton_Axis0);
        }
        // Grip is a distinct button bit (2) but its analog pull lives in rAxis[2] on FO4VR controllers.
        if (button == vr::k_EButton_Grip) {
            return 2;
        }
        return -1;
    }

    /**
     * Negates the inverted axes and clears the suppressed button/axis bits of a state read meant for the game or another mod.
     * No-op for our own reads (shouldSuppress == false, i.e. inside a SelfControllerReadScope) so we
     * keep seeing raw hardware input. OpenVR / polling thread.
     */
    void VRControllersSuppressor::applyTo(const vr::TrackedDeviceIndex_t idx, vr::VRControllerState_t* state, const bool shouldSuppress) const
    {
        if (!shouldSuppress || !state) {
            return;
        }

        const bool isLeft = idx == _leftIndex.load(std::memory_order_relaxed);
        const HandMask& mask = isLeft ? _left : _right;

        // inverted first, so a suppressed axis still reads as zero
        if (const uint8_t imask = mask.invertedAxes.load(std::memory_order_acquire)) {
            for (int i = 0; std::cmp_less(i, vr::k_unControllerStateAxisCount); ++i) {
                if (imask & (1u << i)) {
                    state->rAxis[i].x = -state->rAxis[i].x;
                    state->rAxis[i].y = -state->rAxis[i].y;
                }
            }
        }

        const uint64_t bmask = mask.buttons.load(std::memory_order_acquire);
        state->ulButtonPressed &= ~bmask;
        state->ulButtonTouched &= ~bmask;

        if (const uint8_t amask = mask.axes.load(std::memory_order_acquire)) {
            for (int i = 0; std::cmp_less(i, vr::k_unControllerStateAxisCount); ++i) {
                if (amask & (1u << i)) {
                    state->rAxis[i].x = 0.0f;
                    state->rAxis[i].y = 0.0f;
                }
            }
        }
    }

    /**
     * vtable trampoline for slot 34: runs the original poll, then masks the result unless this is one
     * of our own reads (thread marked by SelfControllerReadScope). Runs on the calling thread.
     */
    bool VRControllersSuppressor::hookedGetControllerState(vr::IVRSystem* system, const vr::TrackedDeviceIndex_t index, vr::VRControllerState_t* state, const uint32_t stateSize)
    {
        // The mod's own polls, under the site that polls: what reading controller state costs the mod, and n per frame
        // how often it reads. Everyone else's are not timed: every mod's hook sees the same ones, so each mod's table
        // would show the whole game's polls, and one made inside a site of ours is that site's time anyway. Labelled
        // with the OpenVR call, since a table shows only the label.
        static perf::Site ownPoll(__FUNCTION__, "GetControllerState", __FILE__, __LINE__);
        const bool selfRead = isSelfControllerRead();
        std::optional<perf::Scope> perfScope;
        if (selfRead) {
            perfScope.emplace(ownPoll);
        }
        const bool ok = _origGetControllerState(system, index, state, stateSize);
        if (ok) {
            suppressor().applyTo(index, state, !selfRead);
        }
        return ok;
    }

    /**
     * vtable trampoline for slot 35: runs the original poll, then masks the result unless this is one
     * of our own reads (thread marked by SelfControllerReadScope). Runs on the calling thread.
     */
    bool VRControllersSuppressor::hookedGetControllerStateWithPose(vr::IVRSystem* system, const vr::ETrackingUniverseOrigin origin, const vr::TrackedDeviceIndex_t index,
        vr::VRControllerState_t* state, const uint32_t stateSize, vr::TrackedDevicePose_t* pose)
    {
        // timed like hookedGetControllerState: the mod's own polls only
        static perf::Site ownPoll(__FUNCTION__, "GetControllerStateWithPose", __FILE__, __LINE__);
        const bool selfRead = isSelfControllerRead();
        std::optional<perf::Scope> perfScope;
        if (selfRead) {
            perfScope.emplace(ownPoll);
        }
        const bool ok = _origGetControllerStateWithPose(system, origin, index, state, stateSize, pose);
        if (ok) {
            suppressor().applyTo(index, state, !selfRead);
        }
        return ok;
    }
}
