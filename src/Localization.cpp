#include "Localization.h"

namespace Localization {
    namespace {
        // english, Load swaps in the translated ones
        std::map<std::string, std::string> g_strings = {
            {"$TOK_AlreadyQuenched", "I'm already Quenched."},
            {"$TOK_NeedWater", "I need to stand in water to fill my waterskin."},
            {"$TOK_ReceivedWaterskin", "I received a water skin."},
            {"$TOK_WaterskinEmpty", "My waterskin is empty."},
            {"$TOK_BottleEmpty", "This bottle is empty."},
            {"$TOK_WaterskinFilled", "My waterskins are full."},
            {"$TOK_KeepCleanWater", "I don't want to ruin my clean water."},
            {"$TOK_SheatheFirst", "I should sheathe my weapon first."},
            {"$TOK_CannotFillCombat", "I cannot do that during combat."},
            {"$TOK_DeathThirst", "You succumbed to dehydration."},
            {"$TOK_StageQuenched", "I'm Quenched."},
            {"$TOK_StageSated", "I'm Sated."},
            {"$TOK_StageThirsty", "I'm Thirsty."},
            {"$TOK_StageParched", "I'm Parched."},
            {"$TOK_StageDehydrated", "I'm Dehydrated."},
        };
    }

    void Load() {
        SKSE::Translation::ParseTranslation("TearsOfKyne");
        for (auto& [key, text] : g_strings) {
            std::string translated;
            if (SKSE::Translation::Translate(key, translated) && !translated.empty()) {
                text = translated;
            }
        }
    }

    void Show(const char* key) { RE::SendHUDMessage::ShowHUDMessage(g_strings.at(key).c_str()); }
}
