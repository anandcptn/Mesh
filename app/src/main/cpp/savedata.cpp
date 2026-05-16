#include "savedata.h"
#include "gl_utils.h"
#include <cstring>
#include <cstdio>
#include <ctime>

SaveData& SaveData::get() {
    static SaveData instance;
    return instance;
}

void SaveData::setInternalPath(const char* path) {
    m_path = std::string(path) + "/streetdash.sav";
}

bool SaveData::load() {
    FILE* f = fopen(m_path.c_str(), "rb");
    if (!f) {
        LOGI("SaveData: no save file found, using defaults");
        m_data = PlayerProgress{};
        return false;
    }
    PlayerProgress tmp{};
    size_t read = fread(&tmp, 1, sizeof(tmp), f);
    fclose(f);
    if (read != sizeof(tmp) || tmp.magic != 0xDEADBEEF) {
        LOGW("SaveData: corrupt save file, resetting");
        m_data = PlayerProgress{};
        save();
        return false;
    }
    if (tmp.version < 2) {
        LOGI("SaveData: old save version %u, migrating", tmp.version);
        tmp.version = 2;
        tmp.musicVolume = 0.7f;
        tmp.sfxVolume   = 1.0f;
    }
    m_data = tmp;
    LOGI("SaveData: loaded — highScore=%" PRId64 "  coins=%" PRId64,
         m_data.highScore, m_data.totalCoins);
    return true;
}

bool SaveData::save() {
    FILE* f = fopen(m_path.c_str(), "wb");
    if (!f) {
        LOGE("SaveData: cannot open '%s' for writing", m_path.c_str());
        return false;
    }
    size_t written = fwrite(&m_data, 1, sizeof(m_data), f);
    fclose(f);
    if (written != sizeof(m_data)) {
        LOGE("SaveData: write incomplete (%zu / %zu)", written, sizeof(m_data));
        return false;
    }
    LOGI("SaveData: saved ok");
    return true;
}

void SaveData::reset() {
    m_data = PlayerProgress{};
    save();
}

void SaveData::addCoins(int64_t n) {
    m_data.totalCoins += n;
}

void SaveData::updateHighScore(int64_t score) {
    if (score > m_data.highScore) {
        m_data.highScore = score;
    }
    m_data.gamesPlayed++;
}

void SaveData::addDistance(int64_t meters) {
    m_data.totalDistance += meters;
}

bool SaveData::isUnlocked(uint32_t& field, int bit) const {
    return (field >> bit) & 1u;
}

void SaveData::unlock(uint32_t& field, int bit) {
    field |= (1u << bit);
}
