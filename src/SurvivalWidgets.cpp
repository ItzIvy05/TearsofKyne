#include "SurvivalWidgets.h"

#include "Manager.h"
#include "Menu.h"


// Re adapted code from SMI and Bottle Widgets.
// This was a fuck ass to make so i hope u like this shit.

namespace {
    constexpr int STAGE_COUNT = 5;

    struct Need {
        const char* name;
        Widget widget;
        RE::TESGlobal* value = nullptr;
        std::array<RE::TESGlobal*, STAGE_COUNT> stages{};
        bool available = false;
    };

    Need s_needs[Settings::SURVIVAL_WIDGET_COUNT] = {
        {"Cold", {"TearsColdWidgetMenu", "exported/widgets/TearsCold", STAGE_COUNT, Settings::g_survivalWidgetX[0], Settings::g_survivalWidgetY[0], Settings::g_survivalWidgetScale[0]}},
        {"Hunger", {"TearsHungerWidgetMenu", "exported/widgets/TearsHunger", STAGE_COUNT, Settings::g_survivalWidgetX[1], Settings::g_survivalWidgetY[1], Settings::g_survivalWidgetScale[1]}},
        {"Exhaustion", {"TearsExhaustionWidgetMenu", "exported/widgets/TearsExhaustion", STAGE_COUNT, Settings::g_survivalWidgetX[2], Settings::g_survivalWidgetY[2], Settings::g_survivalWidgetScale[2]}},
    };

    RE::TESGlobal* s_survivalToggle = nullptr;

    template <int N>
    RE::IMenu* CreateMenu() {
        return s_needs[N].widget.CreateMenu();
    }

    constexpr RE::UI::Create_t* CREATORS[Settings::SURVIVAL_WIDGET_COUNT] = {CreateMenu<0>, CreateMenu<1>, CreateMenu<2>};

    bool SystemActive() {
        const auto* manager = WaterNeedManager::GetSingleton();
        return s_survivalToggle && s_survivalToggle->value > 0.0f && manager->IsSystemEnabled() && !manager->IsPausedForVampire();
    }

    int ComputeStage(const Need& need) {
        int stage = 0;
        while (stage < STAGE_COUNT && need.value->value >= need.stages[stage]->value) {
            ++stage;
        }
        return stage;
    }

    void HideWidget(Need& need) {
        need.widget.Publish(-1, false, true);
        need.widget.Hide();
    }

    void PublishWidget(int index, bool snap) {
        // eating and sleeping change the stage behind a menu, so it's tracked while hidden too
        const bool tracked = Settings::g_survivalWidgetEnabled[index] && SystemActive() && TearsWidget::IsInGameSession();
        int stage = -1;
        if (tracked) {
            stage = ComputeStage(s_needs[index]);
        }
        s_needs[index].widget.Publish(stage, tracked && Settings::g_hudVisible && !TearsWidget::IsSuppressed(), snap);
    }

    void UpdateAll(bool snap) {
        const bool systemActive = SystemActive();
        for (int i = 0; i < Settings::SURVIVAL_WIDGET_COUNT; ++i) {
            if (!s_needs[i].available) continue;

            if (!Settings::g_survivalWidgetEnabled[i] || !systemActive) {
                HideWidget(s_needs[i]);
                continue;
            }

            s_needs[i].widget.Show();
            PublishWidget(i, snap);
        }
    }

    void ResolveForms(Need& need) {
        need.value = RE::TESForm::LookupByEditorID<RE::TESGlobal>(std::format("Survival_{}NeedValue", need.name));
        need.available = need.value != nullptr;
        for (int i = 0; i < STAGE_COUNT; ++i) {
            need.stages[i] = RE::TESForm::LookupByEditorID<RE::TESGlobal>(std::format("Survival_{}Stage{}Value", need.name, i + 1));
            need.available = need.available && need.stages[i];
        }
    }
}

void SurvivalWidgets::Init() {
    s_survivalToggle = RE::TESForm::LookupByEditorID<RE::TESGlobal>("Survival_ModeToggle");

    for (int i = 0; i < Settings::SURVIVAL_WIDGET_COUNT; ++i) {
        ResolveForms(s_needs[i]);
        if (s_needs[i].available) {
            RE::UI::GetSingleton()->Register(s_needs[i].widget.menuName, CREATORS[i]);
        }
        logger::info("[SurvivalWidgets] {} widget {}.", s_needs[i].name, s_needs[i].available ? "registered" : "unavailable, globals not found");
    }
}

void SurvivalWidgets::ResetSession() {
    for (auto& need : s_needs) {
        need.widget.Reset();
        need.widget.CancelShow();
    }
}

void SurvivalWidgets::Notify() { UpdateAll(false); }

void SurvivalWidgets::Refresh() { UpdateAll(true); }

void SurvivalWidgets::NotifyMenuEvent(const char* menuName, bool opening) {
    const std::string_view name = menuName;

    for (int i = 0; i < Settings::SURVIVAL_WIDGET_COUNT; ++i) {
        if (name != s_needs[i].widget.menuName) continue;
        if (opening) {
            PublishWidget(i, true);
        }
        return;
    }

    if (name == RE::HUDMenu::MENU_NAME) {
        if (opening) {
            UpdateAll(true);
            return;
        }
        for (auto& need : s_needs) {
            HideWidget(need);
        }
        return;
    }

    if (name == RE::LoadingMenu::MENU_NAME && !opening) {
        for (auto& need : s_needs) {
            need.widget.CancelShow();
        }
    }

    UpdateAll(false);
}

const RE::TESGlobal* SurvivalWidgets::GetSurvivalModeToggle() { return s_survivalToggle; }

bool SurvivalWidgets::IsAvailable() { return std::ranges::any_of(s_needs, &Need::available); }

bool SurvivalWidgets::IsNeedAvailable(int index) { return s_needs[index].available; }

const char* SurvivalWidgets::GetLabel(int index) { return s_needs[index].name; }

void SurvivalWidgets::SetPosition(int index, int x, int y) { s_needs[index].widget.SetPosition(x, y); }

void SurvivalWidgets::SetScale(int index, int scalePercent) { s_needs[index].widget.SetScale(scalePercent); }
