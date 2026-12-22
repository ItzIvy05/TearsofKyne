#include "Hooks.h"

#include "Manager.h"
#include "Menu.h"
#include "Serialization.h"
#include "SurvivalWidgets.h"
#include "Utils.h"

namespace {
    constexpr float UPDATE_STEP_DAYS = 1.0f / 1440.0f;  // one game minute

    bool g_survivalModeOn = false;
    float g_lastStep = 0.0f;

    void SyncSurvivalWidgets() {
        const auto* toggle = SurvivalWidgets::GetSurvivalModeToggle();
        if (toggle && (toggle->value > 0.0f) != g_survivalModeOn) {
            g_survivalModeOn = !g_survivalModeOn;
            SurvivalWidgets::Refresh();
        }
    }

    void OnGameMinute() {
        if (!TearsWidget::IsInGameSession()) {
            TearsWidget::Refresh();
        }
        SurvivalWidgets::Notify();

        // a new game, or the mod just got added to this save
        if (!Serialization::g_hasSaveData && TearsWidget::IsInGameSession() && TearsWidget::IsPlayerLoaded()) {
            Serialization::g_hasSaveData = true;
            Hooks::SyncSystemState();
            WaterskinUtils::RestoreStoredOrGiveDefaultBottle();
        }

        WaterNeedManager::GetSingleton()->Tick();
    }

    // runs once per unpaused frame, right after the game time moved
    struct ClockUpdate {
        static void thunk(RE::Calendar* a_calendar, float a_delta) {
            func(a_calendar, a_delta);

            if (TearsWidget::RefreshOnceLoaded()) {
                SurvivalWidgets::Notify();
            }
            Hooks::SyncSystemState();
            SyncSurvivalWidgets();

            const float now = a_calendar->GetCurrentGameTime();
            if (now < g_lastStep) {
                g_lastStep = now;
            }
            if (now - g_lastStep < UPDATE_STEP_DAYS) {
                return;
            }
            g_lastStep = now;
            OnGameMinute();
        }
        static inline REL::Relocation<decltype(thunk)> func;
    };

    // false makes the game drop the use before the sound, the effects and the item removal
    struct DrinkPotion {
        static bool thunk(RE::PlayerCharacter* a_player, RE::AlchemyItem* a_drink, RE::ExtraDataList* a_extraList) {
            if (!WaterskinUtils::AllowDrink(a_drink)) {
                return false;
            }
            if (!func(a_player, a_drink, a_extraList)) {
                return false;
            }
            WaterskinUtils::OnDrink(a_drink);
            return true;
        }
        static inline REL::Relocation<decltype(thunk)> func;
    };

    // the whole sentence passes inside this call and the player is out of jail when it returns
    struct ServePrisonTime {
        static void thunk(RE::PlayerCharacter* a_player) {
            auto* manager = WaterNeedManager::GetSingleton();
            const auto* calendar = RE::Calendar::GetSingleton();
            const bool paused = manager->IsPausedInJail();
            const float start = calendar->GetCurrentGameTime();
            func(a_player);
            if (paused) {
                manager->SkipTime(calendar->GetCurrentGameTime() - start);
            }
        }
        static inline REL::Relocation<decltype(thunk)> func;
    };

    struct PlayerAnimation {
        static RE::BSEventNotifyControl thunk(RE::BSTEventSink<RE::BSAnimationGraphEvent>* a_sink, const RE::BSAnimationGraphEvent* a_event, RE::BSTEventSource<RE::BSAnimationGraphEvent>* a_source) {
            WaterskinUtils::OnPlayerAnimation(a_event->tag);
            return func(a_sink, a_event, a_source);
        }
        static inline REL::Relocation<decltype(thunk)> func;
    };

    // the game activates the well or bucket first
    struct Activate {
        static bool thunk(RE::TESObjectACTI* a_activator, RE::TESObjectREFR* a_target, RE::TESObjectREFR* a_actionRef, std::uint8_t a_arg3, RE::TESBoundObject* a_object, std::int32_t a_count) {
            if (!func(a_activator, a_target, a_actionRef, a_arg3, a_object, a_count)) {
                return false;
            }
            WaterskinUtils::TryFillFromActivator(a_target, a_actionRef);
            return true;
        }
        static inline REL::Relocation<decltype(thunk)> func;
    };
}

namespace Hooks {
    void Install() {
        REL::Relocation<std::uintptr_t> target{RELOCATION_ID(35565, 36564), REL::VariantOffset(0x24D, 0x266, 0x0)};  // Main::Update
        ClockUpdate::func = target.write_call<5>(ClockUpdate::thunk);

        REL::Relocation<std::uintptr_t> vtbl{RE::VTABLE_PlayerCharacter[0]};
        DrinkPotion::func = vtbl.write_vfunc(0x10F, DrinkPotion::thunk);  // PlayerCharacter::DrinkPotion
        ServePrisonTime::func = vtbl.write_vfunc(0xBA, ServePrisonTime::thunk);  // PlayerCharacter::ServePrisonTime

        REL::Relocation<std::uintptr_t> animationVtbl{RE::VTABLE_PlayerCharacter[2]};
        PlayerAnimation::func = animationVtbl.write_vfunc(0x1, PlayerAnimation::thunk);  // BSTEventSink<BSAnimationGraphEvent>::ProcessEvent

        REL::Relocation<std::uintptr_t> activatorVtbl{RE::VTABLE_TESObjectACTI[0]};
        Activate::func = activatorVtbl.write_vfunc(0x37, Activate::thunk);  // TESObjectACTI::Activate
    }

    void BeginNewGame() {
        g_lastStep = RE::Calendar::GetSingleton()->GetCurrentGameTime();
        Serialization::OnRevert(nullptr);
        BeginLoadedGame();
    }

    void BeginLoadedGame() {
        WaterskinUtils::CancelFill();
        SurvivalWidgets::ResetSession();
        TearsWidget::ResetSession();
        WaterNeedManager::GetSingleton()->OnGameLoaded();
    }

    void SyncSystemState() {
        if (!TearsWidget::IsInGameSession()) {
            return;
        }

        bool shouldEnable = Settings::g_enableTears;
        const auto* toggle = SurvivalWidgets::GetSurvivalModeToggle();
        if (Settings::g_enableTearsWithSM && toggle) {
            shouldEnable = shouldEnable && toggle->value > 0.0f;
        }

        auto* manager = WaterNeedManager::GetSingleton();
        manager->UpdateVampireState(false);
        if (manager->IsPausedForVampire()) {
            shouldEnable = false;
        }

        if (manager->IsSystemEnabled() != shouldEnable && TearsWidget::IsPlayerLoaded()) {
            WaterskinUtils::SetSystemEnabled(shouldEnable);
        }
    }
}
