#pragma once

namespace f4cf::game
{
    static constexpr std::uint32_t KEYWORD_POWER_ARMOR = 0x4D8A1;
    static constexpr std::uint32_t KEYWORD_POWER_ARMOR_FRAME = 0x15503F;

    // UI
    void showMessagebox(const std::string& text);
    void showNotification(const std::string& text);
    bool isGameMenuTakingInput(bool withInputContext = false);

    // Controls
    void setControlsThumbstickEnableState(bool toEnable);
    void closeFavoriteMenu();

    // Weapons/Armor/Player
    bool isWeaponDrawn();
    bool isMeleeWeaponDrawn();
    bool isUnarmedWeaponDrawn();
    RE::TESObjectWEAP* getEquippedWeapon();
    std::string getEquippedWeaponName();
    std::string getEquippedWeaponInternalName();
    bool hasKeyword(const RE::TESObjectARMO* armor, std::uint32_t keywordFormId);
    bool isJumpingOrInAir();
    bool isPlayerSneaking();
    bool isInPowerArmor();
    bool isInInternalCell();
    bool isMovementSafe(RE::PlayerCharacter* player, const RE::NiPoint3& currentPos, const RE::NiPoint3& targetPos);

    /**
     * Which engine entry point startCombat() uses. All three are verified working on VR 1.2.72; EnterCombat is
     * the default because it is the one the engine's own Papyrus SendAssaultAlarm calls. FO4-CommonLib's
     * AIProcess::EnterCombat, Actor::StartCombat and TaskQueueInterface::QueueActorStartCombat say where each comes from.
     *
     * Note none of them does anything to an actor already in combat with the target — that is a no-op, not a
     * failure, and is the first thing to check before concluding one of these is broken.
     */
    enum class StartCombatMethod : std::uint8_t
    {
        EnterCombat = 0, // AIProcess::EnterCombat - the engine's own path; takes effect immediately
        ActorStartCombat, // Actor::StartCombat - takes effect immediately
        TaskQueue, // TaskQueueInterface::QueueActorStartCombat - DEFERRED, lands a frame or more later
    };

    void startCombat(RE::Actor* actor, RE::Actor* target, StartCombatMethod method = StartCombatMethod::EnterCombat);
    RE::BGSProjectile* getAnyProjectile();

    // settings
    RE::Setting* getIniSetting(const char* name, bool addNew = false);

    // nodes
    void updateDownFromRoot();

    void registerPapyrusNativeFunctions(F4SE::PapyrusInterface::RegisterFunctions callback);

    /**
     * Queue a call to a global Papyrus function, as Debug.Notification, without waiting for it. The arguments must match its
     * Papyrus declaration (bool, int, float, string, arrays as std::vector). Returns false, logged, when the VM won't take it.
     */
    template <class... Args>
    bool callPapyrusGlobalFunction(const char* scriptName, const char* functionName, Args... args)
    {
        const auto gameVM = RE::GameVM::GetSingleton();
        const auto vm = gameVM ? gameVM->GetVM() : nullptr;
        if (!vm || !vm->DispatchStaticCall(scriptName, functionName, nullptr, args...)) {
            logger::error("Failed to call Papyrus function '{}.{}'", scriptName, functionName);
            return false;
        }
        return true;
    }

    /**
     * Queue a call to a Papyrus method on a form, as the player's ObjectReference.AttachModToInventoryItem, without waiting
     * for it. The form is the script object of its own type (an Actor for an actor), bound first if it has none, which
     * takes its parent scripts' methods too. The arguments must match the Papyrus declaration, a form as a pointer to it.
     * Returns false, logged, when the form has no script object or the VM won't take the call.
     */
    template <class T, class... Args>
    bool callPapyrusMethod(T* form, const char* functionName, Args... args)
    {
        const auto gameVM = RE::GameVM::GetSingleton();
        const auto vm = gameVM ? gameVM->GetVM() : nullptr;
        RE::BSScript::Variable self;
        if (vm && form) {
            RE::BSScript::PackVariable(self, form);
        }
        if (!self.is<RE::BSScript::Object>()) {
            logger::error("Failed to call Papyrus method '{}': the form has no script object", functionName);
            return false;
        }
        RE::BSScrapArray<RE::BSScript::Variable> packed;
        (RE::BSScript::PackVariable(packed.emplace_back(), args), ...);
        if (!vm->DispatchMethodCallPacked(RE::BSScript::get<RE::BSScript::Object>(self), functionName, nullptr, std::move(packed))) {
            logger::error("Failed to call Papyrus method '{}'", functionName);
            return false;
        }
        return true;
    }

    /**
     * Queue a call to a method of a script attached to a form, as workshopObjectActorScript.HandleRepair on a workshop
     * actor, without waiting for it. A script's own function is found only on that script: callPapyrusMethod binds the
     * form's own type (an Actor), where the VM finds no such method and refuses the call.
     * Returns false, logged, when the form has no handle or the VM won't take the call (the script not attached).
     */
    template <class T, class... Args>
    bool callPapyrusScriptMethod(T* form, const char* scriptName, const char* functionName, Args... args)
    {
        const auto gameVM = RE::GameVM::GetSingleton();
        const auto vm = gameVM ? gameVM->GetVM() : nullptr;
        if (!vm || !form) {
            logger::error("Failed to call Papyrus method '{}.{}': no VM or no form", scriptName, functionName);
            return false;
        }
        const auto& handles = vm->GetObjectHandlePolicy();
        const auto handle = handles.GetHandleForObject(RE::BSScript::GetVMTypeID<T>(), const_cast<const void*>(static_cast<const volatile void*>(form)));
        if (handle == handles.EmptyHandle()) {
            logger::error("Failed to call Papyrus method '{}.{}': the form has no handle", scriptName, functionName);
            return false;
        }
        RE::BSScrapArray<RE::BSScript::Variable> packed;
        (RE::BSScript::PackVariable(packed.emplace_back(), args), ...);
        if (!vm->DispatchMethodCallPacked(handle, scriptName, functionName, nullptr, std::move(packed))) {
            logger::error("Failed to call Papyrus method '{}.{}'", scriptName, functionName);
            return false;
        }
        return true;
    }

    // CommonLib migration
    std::string resolveTexturePath(std::string_view path);
    RE::NiNode* loadNifFromFile(const std::string& path);
    RE::NiNode* getClonedNiNodeForNifFile(const std::string& path);
    RE::NiNode* getClonedNiNodeForNifFileSetName(const std::string& path, const std::string& name = "");
}
