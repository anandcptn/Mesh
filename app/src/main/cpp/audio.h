#pragma once
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#include <vector>
#include <cstdint>
#include <functional>

// ─────────────────────────────────────────────────────────────────────────────
//  Sound IDs
// ─────────────────────────────────────────────────────────────────────────────
enum class SoundID {
    Coin,
    Jump,
    Roll,
    LaneSwitch,
    Hit,
    PowerUp,
    GameOver,
    Countdown,
    ButtonClick,
    Multiplier,
    Shield,
    Magnet,
    COUNT
};

// ─────────────────────────────────────────────────────────────────────────────
//  PCM buffer holding a synthesized sound effect
// ─────────────────────────────────────────────────────────────────────────────
struct SoundBuffer {
    std::vector<int16_t> samples;   // 44100 Hz, mono, 16-bit
    int sampleRate = 44100;

    static SoundBuffer synthesize(SoundID id);
    bool valid() const { return !samples.empty(); }
};

// ─────────────────────────────────────────────────────────────────────────────
//  AudioManager — OpenSL ES audio engine (singleton)
// ─────────────────────────────────────────────────────────────────────────────
class AudioManager {
public:
    static AudioManager& get();

    bool init();
    void destroy();

    void playSound(SoundID id, float volume = 1.0f, float pitch = 1.0f);
    void setMusicVolume(float v);
    void setSFXVolume(float v);
    void stopAll();

    float sfxVolume   = 1.0f;
    float musicVolume = 0.7f;

private:
    AudioManager() = default;

    static constexpr int MAX_PLAYERS = 8;

    struct Player {
        SLObjectItf      playerObj   = nullptr;
        SLPlayItf        play        = nullptr;
        SLVolumeItf      volume      = nullptr;
        SLAndroidSimpleBufferQueueItf bq = nullptr;
        std::vector<int16_t> buffer;
        bool             busy        = false;
    };

    SLObjectItf  m_engine    = nullptr;
    SLEngineItf  m_engineItf = nullptr;
    SLObjectItf  m_outputMix = nullptr;

    Player   m_players[MAX_PLAYERS];
    SoundBuffer m_sounds[(int)SoundID::COUNT];

    bool createPlayer(Player& p, const SoundBuffer& buf);
    Player* getFreePlayer();

    bool m_inited = false;
};

// ─────────────────────────────────────────────────────────────────────────────
//  Synthesizer helpers (in audio.cpp)
// ─────────────────────────────────────────────────────────────────────────────
namespace Synth {
    void addSine  (std::vector<int16_t>& out, float freq, float dur,
                   float amp, int sr, int startSample=0, bool fade=true);
    void addSquare(std::vector<int16_t>& out, float freq, float dur,
                   float amp, int sr, int startSample=0, bool fade=true);
    void addNoise (std::vector<int16_t>& out, float dur,
                   float amp, int sr, int startSample=0, bool fade=true);
    void addClick (std::vector<int16_t>& out, float amp, int sr);
    // Envelope
    void applyADSR(std::vector<int16_t>& buf, int start, int len,
                   float attack, float decay, float sustain, float release, int sr);
}
