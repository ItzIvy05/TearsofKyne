#pragma once

namespace Settings {
    enum class Difficulty : int { Easy = 0, Medium = 1, Hard = 2, VeryHard = 3 };

    inline constexpr float DIFFICULTY_RATES[4] = {3.0f, 6.5f, 10.0f, 16.0f};
    inline constexpr float DRINK_AMOUNTS[4] = {65.0f, 55.0f, 45.0f, 35.0f};
    inline constexpr const char* DIFFICULTY_NAMES[4] = {"Easy", "Medium", "Hard", "Very Hard"};

    enum class FillMethod : int { Hotkey = 0, Power = 1, Item = 2 };

    inline constexpr const char* FILL_METHOD_NAMES[3] = {"Hotkey", "Power", "Waterskin"};

    inline constexpr const char* PLUGIN_NAME = "Tears of Kyne.esp";

    inline constexpr int DEFAULT_HUD_X = 24;
    inline constexpr int DEFAULT_HUD_Y = 330;

    inline constexpr std::uint32_t SERIAL_UID = 'WTRN';
    inline constexpr std::uint32_t SERIAL_RECORD = 'THST';
    inline constexpr std::uint32_t SERIAL_VER = 4;

    inline constexpr float DEATH_HOURS_WITHOUT_WATER = 120.0f;

    inline Difficulty g_difficulty = Difficulty::Medium;
    inline float g_thirstRate = DIFFICULTY_RATES[1];
    inline float g_drinkAmount = DRINK_AMOUNTS[1];

    inline std::uint32_t g_fillKey = RE::BSKeyboardDevice::Key::kR;
    inline std::uint32_t g_toggleWidgetKey = RE::BSKeyboardDevice::Key::kH;

    inline int g_hudX = DEFAULT_HUD_X;
    inline int g_hudY = DEFAULT_HUD_Y;
    inline int g_widgetScale = 100;
    inline bool g_hudVisible = true;
    inline bool g_widgetAutoHide = false;
    inline int g_widgetHoldSeconds = 5;
    inline bool g_pauseNeedsInJail = true;
    inline bool g_disableForVampire = true;
    inline bool g_deathByDehydration = false;
    inline bool g_enableTears = true;
    inline bool g_enableTearsWithSM = false;
    inline FillMethod g_fillMethod = FillMethod::Hotkey;
    inline bool g_enableDirtyWater = false;
    inline float g_riskLow = 15.0f;
    inline float g_riskFoul = 90.0f;
    inline float g_bottleQuench = 50.0f;
    inline bool g_reuseBottles = true;

    inline constexpr int SURVIVAL_WIDGET_COUNT = 3;

    inline bool g_survivalWidgetEnabled[SURVIVAL_WIDGET_COUNT] = {false, false, false};
    inline int g_survivalWidgetX[SURVIVAL_WIDGET_COUNT] = {124, 224, 324};
    inline int g_survivalWidgetY[SURVIVAL_WIDGET_COUNT] = {330, 330, 330};
    inline int g_survivalWidgetScale[SURVIVAL_WIDGET_COUNT] = {100, 100, 100};

    inline bool g_enablePerkGate = false;
    inline std::string g_perkForms = "";
    inline float g_perkRateReduction = 50.0f;
    inline bool g_useKynesEmbraceGlobal = false;

    inline bool g_enableLogging = false;

    void ApplyDifficulty(Difficulty difficulty);
    void ParsePerkForms();
    [[nodiscard]] bool HasGatePerk();
    [[nodiscard]] bool PlayerHasGatePerk();
    [[nodiscard]] std::string GetKeyName(std::uint32_t scanCode);
    void LoadFromINI();
    void SaveToINI();
}