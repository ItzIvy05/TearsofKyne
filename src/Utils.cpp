#include "Utils.h"

#include "Localization.h"
#include "Manager.h"
#include "Menu.h"
#include "SurvivalWidgets.h"

namespace WaterskinUtils {
    namespace {
        constexpr const char* REFILL_ACTIVATOR_KEYWORD_EDITOR_ID = "IvyRefillActivator";
        constexpr const char* HYDRATING_DRINK_KEYWORD_EDITOR_ID = "IvyHydratingDrinkKeyword";
        constexpr const char* DIRTY_WATER_ENABLED_GLOBAL_EDITOR_ID = "IvyDirtyWaterEnabled";
        constexpr float HYDRATING_DRINK_AMOUNT = 15.0f;
        constexpr auto FILL_TIMEOUT = 5s;  // the pickup animation takes 2.8 s

        constexpr RE::FormID IDLE_PICKUP_GROUND_FORM_ID = 0x00075C3E;  // IdlePickUp_Ground
        constexpr RE::FormID FILL_POWER_FORM_ID = 0x027;               // IvyFillWaterPower
        constexpr RE::FormID FOUL_LOCATIONS_FORM_ID = 0x032;           // IvyFoulWaterLocations
        constexpr RE::FormID IMMUNE_RACES_FORM_ID = 0x02F;             // IvyDirtyWaterImmuneRaces
        constexpr RE::FormID DIRTY_DISEASE_FORM_ID = 0x811;            // Ivy_DiseaseBogFever

        enum Water { kClean, kDirty, kFoul, kWaterTotal };

        // one row per water, full to almost empty
        constexpr RE::FormID SKIN_FORM_IDS[kWaterTotal][3] = {
            {0x800, 0x802, 0x803},  // IvyWaterBottle01-03
            {0x02A, 0x02C, 0x02E},  // IvyWaterskinDirty01-03
            {0x029, 0x02B, 0x02D},  // IvyWaterskinFoul01-03
        };
        constexpr RE::FormID EMPTY_SKIN_FORM_ID = 0x804;  // IvyWaterBottle

        // one row per water, Mead / Wine / Sujamma / Brandy
        constexpr int BOTTLE_TYPES = 4;
        constexpr RE::FormID BOTTLE_FORM_IDS[kWaterTotal][BOTTLE_TYPES] = {
            {0x920, 0x921, 0x922, 0xB3D},  // IvyBottledWater
            {0xA2B, 0xA2C, 0xA2D, 0xB3E},  // IvyBottledWater Dirty
            {0xA2E, 0xA2F, 0xA30, 0xB3F},  // IvyBottledWater Foul
        };
        constexpr RE::FormID EMPTY_BOTTLE_FORM_IDS[BOTTLE_TYPES] = {0x923, 0x925, 0x924, 0xB3C};  // IvyEmpty Mead / Wine / Sujamma / Brandy Bottle
        constexpr const char* ALCOHOL_KEYWORD_EDITOR_IDS[BOTTLE_TYPES] = {"IvyMeadBottleKeyword", "IvyWineBottleKeyword", "IvySujammaBottleKeyword", "IvyBrandyBottleKeyword"};

        RE::TESBoundObject* g_skins[kWaterTotal][3]{};
        RE::TESBoundObject* g_emptySkin = nullptr;
        RE::TESBoundObject* g_bottles[kWaterTotal][BOTTLE_TYPES]{};
        RE::TESBoundObject* g_emptyBottles[BOTTLE_TYPES]{};

        // the pickup animation is playing, its events finish the fill
        std::atomic<bool> g_fillActive{false};
        bool g_fillDone = false;
        bool g_fillWasFirstPerson = false;
        std::chrono::steady_clock::time_point g_fillStart{};

        // a fill from the inventory waits until the game is unpaused
        bool g_fillQueued = false;

        bool IsAlreadyQuenched() { return WaterNeedManager::GetSingleton()->GetStage() == 0; }

        template <class T>
        T* GetForm(RE::FormID formID) {
            return RE::TESDataHandler::GetSingleton()->LookupForm<T>(formID, Settings::PLUGIN_NAME);
        }

        void ShowStage() { Localization::Show(WaterNeedManager::GetSingleton()->GetStageKey()); }

        bool HasItem(RE::PlayerCharacter* player, RE::TESBoundObject* form) { return form && player->GetItemCount(form) > 0; }

        void Give(RE::PlayerCharacter* player, RE::TESBoundObject* form, std::int32_t count) {
            if (form && count > 0) {
                player->AddObjectToContainer(form, nullptr, count, nullptr);
            }
        }

        std::int32_t TakeAll(RE::PlayerCharacter* player, RE::TESBoundObject* form) {
            if (!HasItem(player, form)) {
                return 0;
            }

            const auto count = player->GetItemCount(form);
            player->RemoveItem(form, count, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
            return count;
        }

        bool HasAnySkin(RE::PlayerCharacter* player) {
            for (const auto& skins : g_skins) {
                for (auto* skin : skins) {
                    if (HasItem(player, skin)) {
                        return true;
                    }
                }
            }
            return HasItem(player, g_emptySkin);
        }

        bool HasEmptyBottle(RE::PlayerCharacter* player) {
            for (auto* bottle : g_emptyBottles) {
                if (Settings::g_reuseBottles && HasItem(player, bottle)) {
                    return true;
                }
            }
            return false;
        }

        bool IsEmptyBottle(const RE::TESBoundObject* item) { return std::ranges::find(g_emptyBottles, item) != std::end(g_emptyBottles); }

        // a fill never makes the water in a skin worse
        bool IsRefillableSkin(const RE::TESBoundObject* item, Water water) {
            for (int held = water; held < kWaterTotal; ++held) {
                if (item == g_skins[held][1] || item == g_skins[held][2]) {
                    return true;
                }
            }
            return item == g_emptySkin;
        }

        bool IsWaterItem(const RE::TESBoundObject* item) {
            for (int water = kClean; water < kWaterTotal; ++water) {
                if (std::ranges::contains(g_skins[water], item) || std::ranges::contains(g_bottles[water], item)) {
                    return true;
                }
            }
            return item == g_emptySkin || IsEmptyBottle(item);
        }

        bool HasRefillableSkin(RE::PlayerCharacter* player, Water water) {
            for (int held = water; held < kWaterTotal; ++held) {
                if (HasItem(player, g_skins[held][1]) || HasItem(player, g_skins[held][2])) {
                    return true;
                }
            }
            return HasItem(player, g_emptySkin);
        }

        // saved in this order, the first four are in every save
        std::array<RE::TESBoundObject*, std::tuple_size_v<StoredCounts>> GetStoredItems() {
            return {
                g_skins[kClean][0], g_skins[kClean][1], g_skins[kClean][2], g_emptySkin,
                g_skins[kDirty][0], g_skins[kDirty][1], g_skins[kDirty][2],
                g_skins[kFoul][0], g_skins[kFoul][1], g_skins[kFoul][2],
                g_bottles[kClean][0], g_bottles[kClean][1], g_bottles[kClean][2],
                g_bottles[kDirty][0], g_bottles[kDirty][1], g_bottles[kDirty][2],
                g_bottles[kFoul][0], g_bottles[kFoul][1], g_bottles[kFoul][2],
                g_emptyBottles[0], g_emptyBottles[1], g_emptyBottles[2],
                g_bottles[kClean][3], g_bottles[kDirty][3], g_bottles[kFoul][3], g_emptyBottles[3],
            };
        }

        bool IsRefillActivatorBase(RE::TESBoundObject* base) {
            return base && base->As<RE::TESObjectACTI>() && base->HasKeywordByEditorID(REFILL_ACTIVATOR_KEYWORD_EDITOR_ID);
        }

        void FillEmptyBottles(RE::PlayerCharacter* player, Water water) {
            if (!Settings::g_reuseBottles) {
                return;
            }

            for (int i = 0; i < BOTTLE_TYPES; ++i) {
                Give(player, g_bottles[water][i], TakeAll(player, g_emptyBottles[i]));
            }
        }

        // wells give clean water, so dirty and foul water gets swapped too, same as the innkeeper
        void RefillEverything(RE::PlayerCharacter* player) {
            auto skins = TakeAll(player, g_emptySkin);
            for (int i = 0; i < 3; ++i) {
                skins += TakeAll(player, g_skins[kDirty][i]) + TakeAll(player, g_skins[kFoul][i]);
                if (i > 0) {
                    skins += TakeAll(player, g_skins[kClean][i]);
                }
            }
            for (int i = 0; i < BOTTLE_TYPES; ++i) {
                Give(player, g_bottles[kClean][i], TakeAll(player, g_bottles[kDirty][i]) + TakeAll(player, g_bottles[kFoul][i]));
            }
            Give(player, g_skins[kClean][0], skins);
            FillEmptyBottles(player, kClean);
        }

        bool PlayIdleOnPlayer(RE::TESIdleForm* idle) {
            if (!idle) {
                return false;
            }
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* process = player->GetActorRuntimeData().currentProcess;
            return process && process->PlayIdle(player, idle, player);
        }

        bool IsInFoulRegion() {
            static auto* foulLocations = GetForm<RE::BGSListForm>(FOUL_LOCATIONS_FORM_ID);
            auto* location = RE::PlayerCharacter::GetSingleton()->GetCurrentLocation();
            if (!foulLocations || !location) {
                return false;
            }

            bool found = false;
            foulLocations->ForEachForm([&](RE::TESForm* form) {
                auto* foulLocation = form->As<RE::BGSLocation>();
                if (foulLocation && (foulLocation == location || location->IsParent(foulLocation))) {
                    found = true;
                    return RE::BSContainer::ForEachResult::kStop;
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
            return found;
        }

        Water GetRiverWater() {
            if (!Settings::g_enableDirtyWater || !WaterNeedManager::GetSingleton()->IsSystemEnabled()) {
                return kClean;
            }
            return IsInFoulRegion() ? kFoul : kDirty;
        }

        void CommitFill() {
            auto* player = RE::PlayerCharacter::GetSingleton();
            const auto water = GetRiverWater();
            auto skins = TakeAll(player, g_emptySkin);
            for (int held = water; held < kWaterTotal; ++held) {
                skins += TakeAll(player, g_skins[held][1]) + TakeAll(player, g_skins[held][2]);
            }
            Give(player, g_skins[water][0], skins);
            FillEmptyBottles(player, water);
            ShowStage();
        }

        void FillNow() {
            if (g_fillActive && !g_fillDone) {
                g_fillDone = true;
                CommitFill();
            }
        }

        void FinishFill() {
            if (!g_fillActive) {
                return;
            }

            FillNow();
            g_fillActive = false;
            if (g_fillWasFirstPerson) {
                RE::PlayerCamera::GetSingleton()->ForceFirstPerson();
            }
        }

        void StartQueuedFill() {
            if (g_fillQueued && !RE::UI::GetSingleton()->GameIsPaused()) {
                g_fillQueued = false;
                TryFill();
            }
        }

        bool CanFill(RE::PlayerCharacter* player) {
            // the pickup idle breaks swimming, the player walks on the water after it
            if (player->AsActorState()->IsSwimming() || !player->IsInWater()) {
                Localization::Show("$TOK_NeedWater");
                return false;
            }

            if (player->AsActorState()->IsWeaponDrawn()) {
                Localization::Show("$TOK_SheatheFirst");
                return false;
            }

            if (player->IsInCombat()) {
                Localization::Show("$TOK_CannotFillCombat");
                return false;
            }

            if (!HasRefillableSkin(player, GetRiverWater()) && !HasEmptyBottle(player)) {
                if (HasRefillableSkin(player, kClean)) {
                    Localization::Show("$TOK_KeepCleanWater");
                } else {
                    Localization::Show("$TOK_WaterskinFilled");
                }
                return false;
            }

            return true;
        }

        // close the menu first so the animation plays in the world
        void FillFromItem(RE::PlayerCharacter* player) {
            if (!CanFill(player)) {
                return;
            }

            auto* queue = RE::UIMessageQueue::GetSingleton();
            for (const auto menu : {RE::InventoryMenu::MENU_NAME, RE::FavoritesMenu::MENU_NAME, RE::TweenMenu::MENU_NAME}) {
                queue->AddMessage(menu, RE::UI_MESSAGE_TYPE::kHide, nullptr);
            }

            g_fillQueued = true;
            SKSE::GetTaskInterface()->AddTask(StartQueuedFill);
        }

        void RefreshInventoryMenu() {
            auto* ui = RE::UI::GetSingleton();
            auto inventoryMenu = ui->GetMenu<RE::InventoryMenu>();
            if (!inventoryMenu || !ui->IsMenuOpen(RE::InventoryMenu::MENU_NAME)) {
                return;
            }

            if (auto* itemList = inventoryMenu->GetRuntimeData().itemList) {
                itemList->Update(RE::PlayerCharacter::GetSingleton());
            }
            RE::UIMessageQueue::GetSingleton()->AddMessage(RE::InventoryMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kInventoryUpdate, nullptr);
        }

        void RollDirtyDisease(RE::PlayerCharacter* player, float risk) {
            static auto* immuneRaces = GetForm<RE::BGSListForm>(IMMUNE_RACES_FORM_ID);
            auto* race = player->GetRace();
            if (immuneRaces && race && immuneRaces->HasForm(race)) {
                return;
            }

            static clib_util::RNG rng;
            if (rng.generate<int>(1, 100) > static_cast<int>(risk)) {
                return;
            }

            static auto* dirtyDisease = GetForm<RE::SpellItem>(DIRTY_DISEASE_FORM_ID);
            if (dirtyDisease && !player->HasSpell(dirtyDisease)) {
                player->AddSpell(dirtyDisease);
                logger::info("[WaterskinUtils] Applied dirty water sickness.");
            }
        }

        void DrinkWater(RE::PlayerCharacter* player, RE::TESBoundObject* leftover, float amount, int water) {
            Give(player, leftover, 1);
            WaterNeedManager::GetSingleton()->Drink(amount);
            if (water == kDirty) {
                RollDirtyDisease(player, Settings::g_riskLow);
            } else if (water == kFoul) {
                RollDirtyDisease(player, Settings::g_riskFoul);
            }
            SKSE::GetTaskInterface()->AddTask(RefreshInventoryMenu);
            ShowStage();
        }

        bool HandleWaterDrink(RE::PlayerCharacter* player, const RE::TESBoundObject* drink) {
            for (int water = kClean; water < kWaterTotal; ++water) {
                for (int i = 0; i < 3; ++i) {
                    if (drink == g_skins[water][i]) {
                        DrinkWater(player, i < 2 ? g_skins[water][i + 1] : g_emptySkin, Settings::g_drinkAmount, water);
                        return true;
                    }
                }
                for (int i = 0; i < BOTTLE_TYPES; ++i) {
                    if (drink == g_bottles[water][i]) {
                        DrinkWater(player, g_emptyBottles[i], Settings::g_bottleQuench, water);
                        return true;
                    }
                }
            }
            return false;
        }

        void ReturnAlcoholBottle(RE::PlayerCharacter* player, RE::AlchemyItem* drink) {
            if (!Settings::g_reuseBottles) {
                return;
            }

            for (int i = 0; i < BOTTLE_TYPES; ++i) {
                if (drink->HasKeywordByEditorID(ALCOHOL_KEYWORD_EDITOR_IDS[i])) {
                    Give(player, g_emptyBottles[i], 1);
                    SKSE::GetTaskInterface()->AddTask(RefreshInventoryMenu);
                    return;
                }
            }
        }

        void SyncEnableGlobals(bool enabled) {
            if (auto* global = RE::TESForm::LookupByEditorID<RE::TESGlobal>("IvyEnableMod")) {
                global->value = enabled ? 1.0f : 0.0f;
            }
            if (auto* global = RE::TESForm::LookupByEditorID<RE::TESGlobal>("IvyLeveledListEnable")) {
                global->value = enabled ? 0.0f : 100.0f;
            }
        }
    }

    void Initialize() {
        for (int water = kClean; water < kWaterTotal; ++water) {
            for (int i = 0; i < 3; ++i) {
                g_skins[water][i] = GetForm<RE::AlchemyItem>(SKIN_FORM_IDS[water][i]);
            }
            for (int i = 0; i < BOTTLE_TYPES; ++i) {
                g_bottles[water][i] = GetForm<RE::AlchemyItem>(BOTTLE_FORM_IDS[water][i]);
            }
        }
        for (int i = 0; i < BOTTLE_TYPES; ++i) {
            g_emptyBottles[i] = GetForm<RE::AlchemyItem>(EMPTY_BOTTLE_FORM_IDS[i]);
        }

        g_emptySkin = GetForm<RE::AlchemyItem>(EMPTY_SKIN_FORM_ID);
        if (!g_emptySkin) {
            logger::error("[WaterskinUtils] {} is not loaded, there are no waterskins.", Settings::PLUGIN_NAME);
        }
    }

    void TryFill() {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!WaterNeedManager::GetSingleton()->IsSystemEnabled() || !CanFill(player)) {
            return;
        }

        const auto now = std::chrono::steady_clock::now();
        if (g_fillActive && now - g_fillStart < FILL_TIMEOUT) {
            return;
        }

        auto* camera = RE::PlayerCamera::GetSingleton();
        g_fillDone = false;
        g_fillWasFirstPerson = camera->IsInFirstPerson();
        g_fillStart = now;
        g_fillActive = true;
        if (g_fillWasFirstPerson) {
            camera->ForceThirdPerson();
        }
        if (!PlayIdleOnPlayer(RE::TESForm::LookupByID<RE::TESIdleForm>(IDLE_PICKUP_GROUND_FORM_ID))) {
            FinishFill();
        }
    }

    // not always on the main thread
    void OnPlayerAnimation(const RE::BSFixedString& tag) {
        if (!g_fillActive) {
            return;
        }

        static const RE::BSFixedString pickUp("PickUp");
        static const RE::BSFixedString idleStop("IdleStop");
        if (tag == pickUp) {
            SKSE::GetTaskInterface()->AddTask(FillNow);
        } else if (tag == idleStop) {
            SKSE::GetTaskInterface()->AddTask(FinishFill);
        }
    }

    void OnMenuClosed() {
        if (g_fillQueued) {
            SKSE::GetTaskInterface()->AddTask(StartQueuedFill);
        }
    }

    void CancelFill() {
        g_fillActive = false;
        g_fillQueued = false;
    }

    void TryFillFromActivator(RE::TESObjectREFR* activatedRef, RE::TESObjectREFR* actionRef) {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!activatedRef || actionRef != player || !IsRefillActivatorBase(activatedRef->GetBaseObject())) {
            return;
        }

        auto* manager = WaterNeedManager::GetSingleton();
        if (!manager->IsSystemEnabled()) {
            return;
        }

        RefillEverything(player);
        if (!IsAlreadyQuenched()) {
            manager->Drink(100.0f);
        }
        ShowStage();
    }

    // false keeps the item, the game never starts using it
    bool AllowDrink(RE::AlchemyItem* drink) {
        if (!TearsWidget::IsInGameSession() || !IsWaterItem(drink)) {
            return true;
        }

        if (!WaterNeedManager::GetSingleton()->IsSystemEnabled()) {
            return false;
        }

        auto* player = RE::PlayerCharacter::GetSingleton();
        const bool emptySkin = drink == g_emptySkin;
        const bool emptyBottle = IsEmptyBottle(drink);

        if (Settings::g_fillMethod == Settings::FillMethod::Item) {
            if (emptyBottle || emptySkin || (player->IsInWater() && IsRefillableSkin(drink, GetRiverWater()))) {
                FillFromItem(player);
                return false;
            }
        }

        if (emptySkin) {
            Localization::Show("$TOK_WaterskinEmpty");
            return false;
        }

        if (emptyBottle) {
            Localization::Show("$TOK_BottleEmpty");
            return false;
        }

        if (IsAlreadyQuenched()) {
            Localization::Show("$TOK_AlreadyQuenched");
            return false;
        }

        return true;
    }

    void OnDrink(RE::AlchemyItem* drink) {
        auto* manager = WaterNeedManager::GetSingleton();
        if (!TearsWidget::IsInGameSession() || !manager->IsSystemEnabled()) {
            return;
        }

        auto* player = RE::PlayerCharacter::GetSingleton();
        if (HandleWaterDrink(player, drink)) {
            return;
        }

        ReturnAlcoholBottle(player, drink);

        if (!drink->HasKeywordByEditorID(HYDRATING_DRINK_KEYWORD_EDITOR_ID)) {
            return;
        }

        if (IsAlreadyQuenched()) {
            Localization::Show("$TOK_AlreadyQuenched");
            return;
        }

        manager->Drink(HYDRATING_DRINK_AMOUNT);
        ShowStage();
    }

    void RestoreStoredOrGiveDefaultBottle() {
        auto* manager = WaterNeedManager::GetSingleton();
        if (!manager->IsSystemEnabled()) {
            return;
        }

        auto* player = RE::PlayerCharacter::GetSingleton();
        const auto stored = manager->GetStoredBottleCounts();
        const auto items = GetStoredItems();
        for (std::size_t i = 0; i < items.size(); ++i) {
            Give(player, items[i], stored[i]);
        }
        manager->SetStoredBottleCounts({});

        if (!HasAnySkin(player)) {
            Give(player, g_skins[kClean][0], 1);
            Localization::Show("$TOK_ReceivedWaterskin");
        }

        manager->SetLastGameTime(RE::Calendar::GetSingleton()->GetCurrentGameTime());
        TearsWidget::Refresh();
    }

    void SetSystemEnabled(bool enabled) {
        auto* manager = WaterNeedManager::GetSingleton();
        manager->SetSystemEnabled(enabled);

        if (enabled) {
            RestoreStoredOrGiveDefaultBottle();
        } else {
            auto* player = RE::PlayerCharacter::GetSingleton();
            const auto items = GetStoredItems();
            StoredCounts stored{};
            for (std::size_t i = 0; i < items.size(); ++i) {
                stored[i] = TakeAll(player, items[i]);
            }
            manager->SetStoredBottleCounts(stored);
        }

        SyncWithSystem();
        TearsWidget::Refresh();
        SurvivalWidgets::Refresh();
    }

    void SyncWithSystem() {
        SyncEnableGlobals(WaterNeedManager::GetSingleton()->IsSystemEnabled());
        SyncFillPower();
        SyncDirtyWater();
    }

    void SyncFillPower() {
        static auto* power = GetForm<RE::SpellItem>(FILL_POWER_FORM_ID);
        if (!power) {
            return;
        }

        auto* player = RE::PlayerCharacter::GetSingleton();
        const bool shouldHave = Settings::g_fillMethod == Settings::FillMethod::Power && WaterNeedManager::GetSingleton()->IsSystemEnabled();
        const bool hasIt = player->HasSpell(power);

        if (shouldHave && !hasIt) {
            player->AddSpell(power);
            logger::info("[WaterskinUtils] Fill power added to player.");
        } else if (!shouldHave && hasIt) {
            player->RemoveSpell(power);
            logger::info("[WaterskinUtils] Fill power removed from player.");
        }
    }

    void SyncDirtyWater() {
        const bool enabled = Settings::g_enableDirtyWater && WaterNeedManager::GetSingleton()->IsSystemEnabled();

        if (auto* global = RE::TESForm::LookupByEditorID<RE::TESGlobal>(DIRTY_WATER_ENABLED_GLOBAL_EDITOR_ID)) {
            global->value = enabled ? 1.0f : 0.0f;
        }
    }
}
