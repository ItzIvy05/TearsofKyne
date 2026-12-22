#include "Settings.h"

#include <climits>
#include <variant>

#include <ClibUtil/hotkeys.hpp>

namespace Settings {
    namespace {
        constexpr const char* INI_PATH = "Data/SKSE/Plugins/TearsOfKyne.ini";

        RE::BGSPerk* g_gatePerk = nullptr;

        struct Entry {
            std::string key;
            std::variant<bool*, int*, float*, std::uint32_t*, std::string*, Difficulty*, FillMethod*> target;
            double min = INT_MIN;
            double max = INT_MAX;
        };

        // one row per ini setting, in the order a new ini gets written
        std::vector<Entry> GetEntries() {
            std::vector<Entry> entries = {
                {"bEnableTears", &g_enableTears},
                {"bEnableTearsWithSM", &g_enableTearsWithSM},
                {"Difficulty", &g_difficulty},
                {"bPauseNeedsInJail", &g_pauseNeedsInJail},
                {"bDisableForVampire", &g_disableForVampire},
                {"bDeathByDehydration", &g_deathByDehydration},
                {"bReuseBottles", &g_reuseBottles},
                {"fBottleQuench", &g_bottleQuench, 15, 75},
                {"bEnableDirtyWater", &g_enableDirtyWater},
                {"fRiskLow", &g_riskLow, 0, 100},
                {"fRiskFoul", &g_riskFoul, 0, 100},
                {"bEnablePerkGate", &g_enablePerkGate},
                {"sPerkForms", &g_perkForms},
                {"fPerkRateReduction", &g_perkRateReduction, 15, 75},
                {"bUseKynesEmbraceGlobal", &g_useKynesEmbraceGlobal},
                {"bHudVisible", &g_hudVisible},
                {"HudX", &g_hudX},
                {"HudY", &g_hudY},
                {"WidgetScale", &g_widgetScale, 10, 150},
                {"bWidgetAutoHide", &g_widgetAutoHide},
                {"WidgetHoldSeconds", &g_widgetHoldSeconds, 3, 60},
                {"FillKey", &g_fillKey},
                {"ToggleWidgetKey", &g_toggleWidgetKey},
                {"iFillMethod", &g_fillMethod, 0, 2},
                {"bEnableLogging", &g_enableLogging},
            };

            constexpr const char* survivalNames[SURVIVAL_WIDGET_COUNT] = {"Cold", "Hunger", "Exhaustion"};
            for (int i = 0; i < SURVIVAL_WIDGET_COUNT; ++i) {
                const auto prefix = std::string("SurvivalWidget") + survivalNames[i];
                entries.push_back({prefix + "Enabled", &g_survivalWidgetEnabled[i]});
                entries.push_back({prefix + "X", &g_survivalWidgetX[i]});
                entries.push_back({prefix + "Y", &g_survivalWidgetY[i]});
                entries.push_back({prefix + "Scale", &g_survivalWidgetScale[i], 10, 150});
            }
            return entries;
        }

        // a value that can't be read keeps the default
        struct Reader {
            const Entry& entry;
            const std::string& value;

            template <class T>
            void ReadNumber(T& out) const {
                try {
                    out = std::clamp(clib_util::string::to_num<T>(value), static_cast<T>(entry.min), static_cast<T>(entry.max));
                } catch (...) {
                }
            }

            void operator()(bool* out) const {
                const auto upper = clib_util::string::toupper(value);
                if (upper == "1" || upper == "TRUE" || upper == "YES" || upper == "ON") {
                    *out = true;
                } else if (upper == "0" || upper == "FALSE" || upper == "NO" || upper == "OFF") {
                    *out = false;
                }
            }

            void operator()(int* out) const { ReadNumber(*out); }

            void operator()(float* out) const { ReadNumber(*out); }

            void operator()(std::string* out) const { *out = value; }

            void operator()(std::uint32_t* out) const {
                if (out == &g_toggleWidgetKey && (value == "0" || clib_util::string::toupper(value) == "UNBOUND")) {
                    *out = 0;
                    return;
                }

                try {
                    *out = clib_util::hotkeys::details::GetKeyByName(clib_util::string::tolower(value));
                    return;
                } catch (const std::range_error&) {
                }

                try {
                    std::size_t end = 0;
                    const auto scanCode = std::stoul(value, &end, 0);
                    if (end == value.size()) {
                        *out = scanCode;
                    }
                } catch (...) {
                }
            }

            void operator()(Difficulty*) const {
                const auto upper = clib_util::string::toupper(value);
                if (upper == "0" || upper == "EASY") {
                    ApplyDifficulty(Difficulty::Easy);
                } else if (upper == "2" || upper == "HARD") {
                    ApplyDifficulty(Difficulty::Hard);
                } else if (upper == "3" || upper == "VERYHARD" || upper == "VERY HARD") {
                    ApplyDifficulty(Difficulty::VeryHard);
                } else {
                    ApplyDifficulty(Difficulty::Medium);
                }
            }

            void operator()(FillMethod* out) const {
                int method = static_cast<int>(*out);
                ReadNumber(method);
                *out = static_cast<FillMethod>(method);
            }
        };

        struct Writer {
            std::string operator()(const bool* value) const { return *value ? "1" : "0"; }

            std::string operator()(const int* value) const { return std::to_string(*value); }

            std::string operator()(const float* value) const { return std::format("{}", *value); }

            std::string operator()(const std::string* value) const { return *value; }

            std::string operator()(const std::uint32_t* value) const {
                if (value == &g_toggleWidgetKey && *value == 0) {
                    return "0";
                }
                return GetKeyName(*value);
            }

            std::string operator()(const Difficulty* value) const { return std::to_string(static_cast<int>(*value)); }

            std::string operator()(const FillMethod* value) const { return std::to_string(static_cast<int>(*value)); }
        };

        bool SplitLine(std::string line, std::string& key, std::string& value) {
            line.erase(std::min(line.find(';'), line.size()));
            clib_util::string::trim(line);

            const auto equals = line.find('=');
            if (equals == std::string::npos || line.front() == '[') {
                return false;
            }

            key = line.substr(0, equals);
            value = line.substr(equals + 1);
            clib_util::string::trim(key);
            clib_util::string::trim(value);
            return true;
        }

        void SetLine(std::vector<std::string>& lines, const std::string& key, const std::string& value) {
            std::string lineKey;
            std::string lineValue;
            for (auto& line : lines) {
                if (SplitLine(line, lineKey, lineValue) && lineKey == key) {
                    line = key + "=" + value;
                    return;
                }
            }
            lines.push_back(key + "=" + value);
        }
    }

    void ApplyDifficulty(Difficulty difficulty) {
        const auto index = static_cast<int>(difficulty);
        g_difficulty = difficulty;
        g_thirstRate = DIFFICULTY_RATES[index];
        g_drinkAmount = DRINK_AMOUNTS[index];
    }

    void ParsePerkForms() {
        g_gatePerk = nullptr;

        auto entry = g_perkForms.substr(0, g_perkForms.find(','));
        clib_util::string::trim(entry);

        const auto parts = clib_util::string::split(entry, "|");
        if (parts.size() < 2) {
            return;
        }

        try {
            g_gatePerk = RE::TESDataHandler::GetSingleton()->LookupForm<RE::BGSPerk>(clib_util::string::to_num<RE::FormID>(parts[1], true), parts[0]);
        } catch (...) {
        }
        logger::info("[Settings] Perk gate '{}' {}.", entry, g_gatePerk ? "found" : "not found");
    }

    bool HasGatePerk() { return g_gatePerk != nullptr; }

    bool PlayerHasGatePerk() { return g_gatePerk && RE::PlayerCharacter::GetSingleton()->HasPerk(g_gatePerk); }

    std::string GetKeyName(std::uint32_t scanCode) {
        if (scanCode == 0) return "Unbound";
        try {
            return clib_util::string::toupper(clib_util::hotkeys::details::GetNameByKey(scanCode));
        } catch (const std::range_error&) {
            return std::format("0x{:02X}", scanCode);
        }
    }

    void LoadFromINI() {
        std::ifstream file(INI_PATH);
        if (!file.is_open()) {
            logger::info("[Settings] INI not found at '{}'. Creating defaults.", INI_PATH);
            SaveToINI();
            return;
        }

        const auto entries = GetEntries();
        bool hasFillMethod = false;
        bool legacyFillPower = false;

        std::string line;
        std::string key;
        std::string value;
        while (std::getline(file, line)) {
            if (!SplitLine(line, key, value)) {
                continue;
            }

            if (key == "iFillMethod") {
                hasFillMethod = true;
            } else if (key == "bUseFillPower") {
                Reader{{}, value}(&legacyFillPower);
            }

            for (const auto& entry : entries) {
                if (entry.key == key) {
                    std::visit(Reader{entry, value}, entry.target);
                }
            }
        }

        // ini from before the fill method dropdown
        if (!hasFillMethod && legacyFillPower) {
            g_fillMethod = FillMethod::Power;
        }

        if (g_enablePerkGate && g_difficulty < Difficulty::Hard) {
            ApplyDifficulty(Difficulty::Hard);
        }

        ParsePerkForms();

        spdlog::set_level(g_enableLogging ? spdlog::level::info : spdlog::level::off);

        logger::info("[Settings] Loaded. FillKey={} ToggleWidgetKey={} HudX={} HudY={} WidgetScale={} HUDVisible={} Difficulty={}", GetKeyName(g_fillKey), GetKeyName(g_toggleWidgetKey), g_hudX, g_hudY, g_widgetScale, g_hudVisible ? 1 : 0, DIFFICULTY_NAMES[static_cast<int>(g_difficulty)]);
    }

    void SaveToINI() {
        std::vector<std::string> lines;
        {
            std::ifstream in(INI_PATH);
            if (!in.is_open()) {
                lines.push_back("[Tears of Kyne]");
            }

            std::string line;
            while (std::getline(in, line)) {
                lines.push_back(line);
            }
        }

        for (const auto& entry : GetEntries()) {
            SetLine(lines, entry.key, std::visit(Writer{}, entry.target));
        }

        std::ofstream out(INI_PATH, std::ios::trunc);
        if (!out.is_open()) {
            logger::error("[Settings] Could not write INI to '{}'.", INI_PATH);
            return;
        }

        for (const auto& line : lines) {
            out << line << "\n";
        }

        logger::info("[Settings] Wrote INI to '{}'.", INI_PATH);
    }
}
