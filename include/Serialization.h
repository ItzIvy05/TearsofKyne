#pragma once

namespace Serialization {
    // false until the game has its starting waterskin
    inline bool g_hasSaveData = false;

    void OnSave(SKSE::SerializationInterface* serialization);
    void OnLoad(SKSE::SerializationInterface* serialization);
    void OnRevert(SKSE::SerializationInterface* serialization);
}
