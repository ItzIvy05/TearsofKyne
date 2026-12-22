#pragma once

#include <array>

// what gets put away while the system is off, see GetStoredItems
using StoredCounts = std::array<std::int32_t, 26>;

class WaterNeedManager : public REX::Singleton<WaterNeedManager> {
public:
    // I dont know how to make it so i dont have to complile dll
    // everytime to balance this {Missile Help}

    // Stage Breakpoints

    // Quenched     0 to 19.99
    // Sated        20 to 39.99
    // Thirsty      40 to 59.99
    // Parched      60 to 79.99
    // Dehydrated   80 to 100

    // Dehydration rate by difficulty

    // Easy = 3.0/ hour
    // Medium = 6.5/hour
    // Hard = 10.0/ hour
    // Very Hard = 16.0/ hour

    static constexpr float STAGE_BOUNDS[5] = {0.0f, 20.0f, 40.0f, 60.0f, 80.0f};

    void Restore(float level, bool systemEnabled, const StoredCounts& storedBottleCounts, float hoursWithoutDrink);
    void OnGameLoaded();
    void Tick();
    void Drink(float amount);

    [[nodiscard]] bool IsSystemEnabled() const;
    [[nodiscard]] bool IsPausedForVampire() const;
    [[nodiscard]] bool IsPausedInJail() const;
    void UpdateVampireState(bool force);
    void SetSystemEnabled(bool enabled);

    [[nodiscard]] StoredCounts GetStoredBottleCounts() const;
    void SetStoredBottleCounts(const StoredCounts& counts);

    [[nodiscard]] float GetLevel() const;
    [[nodiscard]] int GetStage() const;
    [[nodiscard]] const char* GetStageKey() const;

    [[nodiscard]] float GetLastGameTime() const;
    void SetLastGameTime(float value);
    void SkipTime(float days);

    [[nodiscard]] float GetHoursWithoutDrink() const;

private:
    friend REX::Singleton<WaterNeedManager>;

    WaterNeedManager() = default;

    mutable std::mutex _mutex;
    float _thirstLevel = 0.0f;
    float _lastGameTime = -1.0f;
    float _hoursWithoutDrink = 0.0f;
    bool _systemEnabled = true;
    StoredCounts _storedBottleCounts{};
    std::atomic<bool> _isVampire{false};
    RE::TESRace* _race = nullptr;
};