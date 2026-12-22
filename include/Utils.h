#pragma once

namespace WaterskinUtils {
    void Initialize();
    void TryFill();
    void OnPlayerAnimation(const RE::BSFixedString& tag);
    void OnMenuClosed();
    void CancelFill();
    void TryFillFromActivator(RE::TESObjectREFR* activatedRef, RE::TESObjectREFR* actionRef);
    [[nodiscard]] bool AllowDrink(RE::AlchemyItem* drink);
    void OnDrink(RE::AlchemyItem* drink);
    void RestoreStoredOrGiveDefaultBottle();
    void SetSystemEnabled(bool enabled);
    void SyncWithSystem();
    void SyncFillPower();
    void SyncDirtyWater();
}
