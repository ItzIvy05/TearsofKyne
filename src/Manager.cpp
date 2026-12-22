#include "Manager.h"

#include "Localization.h"
#include "Menu.h"
#include "Utils.h"

namespace {
    constexpr std::array<RE::FormID, 5> STAGE_SPELL_FORM_IDS = {0x90C, 0x018, 0x019, 0x801, 0x805};  // IvyThirst Quenched / Sated / Thirsty / Parched / Dehydrated Spell

    bool IsPlayerInJail() {
        auto* loc = RE::PlayerCharacter::GetSingleton()->GetCurrentLocation();
        if (!loc) return false;

        if (const char* edid = loc->GetFormEditorID()) {
            const std::string_view name = edid;
            if (name == "WinterholdJail" || name == "TheChill" || name.find("Chill") != std::string_view::npos) {
                return false;
            }
        }

        for (auto* cur = loc; cur; cur = cur->parentLoc) {
            if (cur->HasKeywordString("LocTypeJail") || cur->HasKeywordString("LocTypePrison")) return true;
        }
        return false;
    }

    bool IsPlayerVampire() {
        auto* player = RE::PlayerCharacter::GetSingleton();
        static const auto* vampireKeyword = RE::TESForm::LookupByEditorID<RE::BGSKeyword>("Vampire");
        if (vampireKeyword && player->HasKeyword(vampireKeyword)) {
            return true;
        }

        const auto* race = player->GetRace();
        return race && race->formEditorID.contains("Vampire");
    }

    float GetKynesEmbraceGlobal() {
        static const auto* global = RE::TESForm::LookupByEditorID<RE::TESGlobal>("IvyKynesEmbraceGlobal");
        return global ? global->value : 0.0f;
    }

    constexpr int NO_STAGE = -1;
    constexpr int UNKNOWN_STAGE = -2;
    std::atomic<int> g_appliedStage{UNKNOWN_STAGE};

    void SyncHydrationStageSpell() {
        const auto* manager = WaterNeedManager::GetSingleton();
        int wantedStage = NO_STAGE;
        if (manager->IsSystemEnabled() && !manager->IsPausedForVampire()) {
            wantedStage = manager->GetStage();
        }
        if (g_appliedStage.load() == wantedStage) {
            return;
        }

        auto* player = RE::PlayerCharacter::GetSingleton();
        for (int i = 0; i < static_cast<int>(STAGE_SPELL_FORM_IDS.size()); ++i) {
            auto* spell = RE::TESDataHandler::GetSingleton()->LookupForm<RE::SpellItem>(STAGE_SPELL_FORM_IDS[i], Settings::PLUGIN_NAME);
            if (!spell || player->HasSpell(spell) == (i == wantedStage)) {
                continue;
            }

            if (i == wantedStage) {
                player->AddSpell(spell);
            } else {
                player->RemoveSpell(spell);
            }
        }
        g_appliedStage.store(wantedStage);
    }
}

const char* WaterNeedManager::GetStageKey() const {
    static constexpr std::array<const char*, 5> keys = {"$TOK_StageQuenched", "$TOK_StageSated", "$TOK_StageThirsty", "$TOK_StageParched", "$TOK_StageDehydrated"};
    return keys[GetStage()];
}

void WaterNeedManager::Restore(float level, bool systemEnabled, const StoredCounts& storedBottleCounts, float hoursWithoutDrink) {
    std::scoped_lock lock(_mutex);
    _thirstLevel = std::clamp(level, 0.0f, 100.0f);
    _hoursWithoutDrink = std::max(0.0f, hoursWithoutDrink);
    _systemEnabled = systemEnabled;
    _storedBottleCounts = storedBottleCounts;
}

void WaterNeedManager::OnGameLoaded() {
    SetLastGameTime(RE::Calendar::GetSingleton()->GetCurrentGameTime());
    UpdateVampireState(true);

    // the save brings its own spells, so the next tick checks them again
    g_appliedStage.store(UNKNOWN_STAGE);
    SyncHydrationStageSpell();
    g_appliedStage.store(UNKNOWN_STAGE);

    TearsWidget::Refresh();
}

void WaterNeedManager::Tick() {
    if (!TearsWidget::IsInGameSession()) {
        return;
    }

    UpdateVampireState(true);

    if (!IsSystemEnabled()) {
        SyncHydrationStageSpell();
        return;
    }

    auto* player = RE::PlayerCharacter::GetSingleton();
    if (!player->Is3DLoaded()) {
        return;
    }

    const float now = RE::Calendar::GetSingleton()->GetCurrentGameTime();
    const bool vampirePaused = IsPausedForVampire();
    const bool jailPaused = IsPausedInJail();
    const int previousStage = GetStage();

    {
        std::scoped_lock lock(_mutex);

        if (_lastGameTime < 0.0f) {
            _lastGameTime = now;
        }

        const float hoursPassed = (now - _lastGameTime) * 24.0f;
        _lastGameTime = now;

        if (hoursPassed > 0.0f && !jailPaused && !vampirePaused) {
            float rate = Settings::g_thirstRate;
            if (Settings::g_enablePerkGate && Settings::PlayerHasGatePerk()) {
                const float reduction = Settings::g_useKynesEmbraceGlobal ? std::clamp(GetKynesEmbraceGlobal(), 0.0f, 100.0f) : std::clamp(Settings::g_perkRateReduction, 15.0f, 75.0f);
                rate *= (1.0f - reduction / 100.0f);
            }
            _thirstLevel = std::clamp(_thirstLevel + (hoursPassed * rate), 0.0f, 100.0f);
            _hoursWithoutDrink += hoursPassed;
        }
    }

    SyncHydrationStageSpell();
    if (GetStage() > previousStage) {
        TearsWidget::Refresh();
        Localization::Show(GetStageKey());
    }

    if (!vampirePaused && Settings::g_deathByDehydration && GetHoursWithoutDrink() >= Settings::DEATH_HOURS_WITHOUT_WATER && !player->IsDead()) {
        Localization::Show("$TOK_DeathThirst");
        player->AsActorValueOwner()->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, RE::ActorValue::kHealth, -1000000.0f);
        logger::info("[Tears of Kyne] Player died of dehydration.");
    }
}

void WaterNeedManager::Drink(float amount) {
    {
        std::scoped_lock lock(_mutex);
        _thirstLevel = std::clamp(_thirstLevel - amount, 0.0f, 100.0f);
        _hoursWithoutDrink = 0.0f;
    }

    SyncHydrationStageSpell();
    TearsWidget::Refresh();
}

bool WaterNeedManager::IsSystemEnabled() const {
    std::scoped_lock lock(_mutex);
    return _systemEnabled;
}

bool WaterNeedManager::IsPausedForVampire() const { return Settings::g_disableForVampire && _isVampire.load(); }

bool WaterNeedManager::IsPausedInJail() const { return Settings::g_pauseNeedsInJail && IsPlayerInJail(); }

void WaterNeedManager::UpdateVampireState(bool force) {
    auto* race = RE::PlayerCharacter::GetSingleton()->GetRace();
    if (!force && race == _race) {
        return;
    }

    _race = race;
    _isVampire.store(IsPlayerVampire());
}

void WaterNeedManager::SetSystemEnabled(bool enabled) {
    {
        std::scoped_lock lock(_mutex);
        _systemEnabled = enabled;
    }

    SyncHydrationStageSpell();
}

StoredCounts WaterNeedManager::GetStoredBottleCounts() const {
    std::scoped_lock lock(_mutex);
    return _storedBottleCounts;
}

void WaterNeedManager::SetStoredBottleCounts(const StoredCounts& counts) {
    std::scoped_lock lock(_mutex);
    _storedBottleCounts = counts;
}

float WaterNeedManager::GetLevel() const {
    std::scoped_lock lock(_mutex);
    return _thirstLevel;
}

int WaterNeedManager::GetStage() const {
    const float level = GetLevel();
    if (level < STAGE_BOUNDS[1]) return 0;
    if (level < STAGE_BOUNDS[2]) return 1;
    if (level < STAGE_BOUNDS[3]) return 2;
    if (level < STAGE_BOUNDS[4]) return 3;
    return 4;
}

float WaterNeedManager::GetLastGameTime() const {
    std::scoped_lock lock(_mutex);
    return _lastGameTime;
}

void WaterNeedManager::SetLastGameTime(float value) {
    std::scoped_lock lock(_mutex);
    _lastGameTime = value;
}

void WaterNeedManager::SkipTime(float days) {
    std::scoped_lock lock(_mutex);
    if (_lastGameTime >= 0.0f) {
        _lastGameTime += days;
    }
}

float WaterNeedManager::GetHoursWithoutDrink() const {
    std::scoped_lock lock(_mutex);
    return _hoursWithoutDrink;
}
