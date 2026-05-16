#pragma once
#include <string>
#include <cstdint>
#include <android/asset_manager.h>

// ─────────────────────────────────────────────────────────────────────────────
//  SaveData — persistent player progress stored to internal storage
// ─────────────────────────────────────────────────────────────────────────────
struct PlayerProgress {
    uint32_t magic         = 0xDEADBEEF;
    uint32_t version       = 2;
    int64_t  highScore     = 0;
    int64_t  totalCoins    = 0;
    int64_t  totalDistance = 0;
    int32_t  gamesPlayed   = 0;
    int32_t  bestCombo     = 0;
    // Unlocks: each bit = one item
    uint32_t unlockedSkins = 1;    // bit 0 = default
    uint32_t unlockedBoards= 1;    // bit 0 = default
    // Settings
    float    musicVolume   = 0.7f;
    float    sfxVolume     = 1.0f;
    bool     hapticEnabled = true;
    // Daily
    int32_t  lastDayPlayed = 0;
    int32_t  dailyStreak   = 0;
    // Padding to 128 bytes
    char     _pad[28]      = {};
};
static_assert(sizeof(PlayerProgress) == 128, "SaveData size mismatch");

class SaveData {
public:
    static SaveData& get();

    void setInternalPath(const char* path);
    bool load();
    bool save();
    void reset();

    PlayerProgress& data()             { return m_data; }
    const PlayerProgress& data() const { return m_data; }

    void addCoins(int64_t n);
    void updateHighScore(int64_t score);
    void addDistance(int64_t meters);
    bool isUnlocked(uint32_t& field, int bit) const;
    void unlock(uint32_t& field, int bit);

private:
    SaveData() = default;
    PlayerProgress m_data;
    std::string    m_path;
};
