#include "Serialization.h"

#include "Manager.h"
#include "Menu.h"

namespace Serialization {
    namespace {
        constexpr std::size_t OLD_STORED_COUNT = 4;  // before version 4
    }

    void OnSave(SKSE::SerializationInterface* serialization) {
        if (!serialization->OpenRecord(Settings::SERIAL_RECORD, Settings::SERIAL_VER)) {
            logger::error("[Serialization] Failed to open save record.");
            return;
        }

        const auto* manager = WaterNeedManager::GetSingleton();
        serialization->WriteRecordData(manager->GetLevel());
        serialization->WriteRecordData(manager->GetLastGameTime());
        serialization->WriteRecordData(manager->IsSystemEnabled());
        const auto storedBottleCounts = manager->GetStoredBottleCounts();
        for (std::size_t i = 0; i < OLD_STORED_COUNT; ++i) {
            serialization->WriteRecordData(storedBottleCounts[i]);
        }
        serialization->WriteRecordData(manager->GetHoursWithoutDrink());
        for (std::size_t i = OLD_STORED_COUNT; i < storedBottleCounts.size(); ++i) {
            serialization->WriteRecordData(storedBottleCounts[i]);
        }
    }

    void OnLoad(SKSE::SerializationInterface* serialization) {
        std::uint32_t type = 0;
        std::uint32_t version = 0;
        std::uint32_t length = 0;

        while (serialization->GetNextRecordInfo(type, version, length)) {
            if (type != Settings::SERIAL_RECORD) {
                continue;
            }

            float level = 0.0f;
            float lastGameTime = -1.0f;
            bool systemEnabled = true;
            StoredCounts storedBottleCounts{};
            float hoursWithoutDrink = 0.0f;

            serialization->ReadRecordData(level);
            serialization->ReadRecordData(lastGameTime);

            if (version >= 2) {
                serialization->ReadRecordData(systemEnabled);
                for (std::size_t i = 0; i < OLD_STORED_COUNT; ++i) {
                    serialization->ReadRecordData(storedBottleCounts[i]);
                }
            }

            if (version >= 3) {
                serialization->ReadRecordData(hoursWithoutDrink);
            }

            if (version >= 4) {
                for (std::size_t i = OLD_STORED_COUNT; i < storedBottleCounts.size(); ++i) {
                    serialization->ReadRecordData(storedBottleCounts[i]);
                }
            }

            g_hasSaveData = true;
            WaterNeedManager::GetSingleton()->Restore(level, systemEnabled, storedBottleCounts, hoursWithoutDrink);
        }
    }

    void OnRevert(SKSE::SerializationInterface*) {
        g_hasSaveData = false;
        WaterNeedManager::GetSingleton()->Restore(0.0f, true, {}, 0.0f);
        TearsWidget::ResetSession();
    }
}