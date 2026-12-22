#include "Events.h"
#include "Hooks.h"
#include "Hotkeys.h"
#include "Localization.h"
#include "Menu.h"
#include "Serialization.h"
#include "Settings.h"
#include "SurvivalWidgets.h"
#include "UI.h"
#include "Utils.h"

namespace {
    void OnMessage(SKSE::MessagingInterface::Message* message) {
        switch (message->type) {
            case SKSE::MessagingInterface::kDataLoaded: {
                Settings::LoadFromINI();
                Localization::Load();
                WaterskinUtils::Initialize();
                TearsWidget::Init();
                SurvivalWidgets::Init();
                Events::RegisterAll();
                Hotkeys::Initialize();
                UI::Register();

                logger::info("[Tears of Kyne] Ready. FillKey={} ToggleWidgetKey={} HudX={} HudY={}", Settings::GetKeyName(Settings::g_fillKey), Settings::GetKeyName(Settings::g_toggleWidgetKey), Settings::g_hudX, Settings::g_hudY);
                break;
            }
            case SKSE::MessagingInterface::kNewGame:
                Hooks::BeginNewGame();
                break;
            case SKSE::MessagingInterface::kPostLoadGame:
                Hooks::BeginLoadedGame();
                break;
            default:
                break;
        }
    }
}

SKSEPluginLoad(const SKSE::LoadInterface* skse) {
    SKSE::Init(skse, {.trampoline = true, .trampolineSize = 14});
    Hooks::Install();
    logger::info("[Tears of Kyne] Plugin loaded.");
    SKSE::GetMessagingInterface()->RegisterListener(OnMessage);

    auto* serialization = SKSE::GetSerializationInterface();
    serialization->SetUniqueID(Settings::SERIAL_UID);
    serialization->SetSaveCallback(Serialization::OnSave);
    serialization->SetLoadCallback(Serialization::OnLoad);
    serialization->SetRevertCallback(Serialization::OnRevert);
    return true;
}