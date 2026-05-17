#include "audio.h"
#include "gl_utils.h"
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <algorithm>

// ─────────────────────────────────────────────────────────────────────────────
//  Synth helpers
// ─────────────────────────────────────────────────────────────────────────────
namespace Synth {

static inline int16_t clamp16(float v) {
    int i = (int)(v * 32767.0f);
    return (int16_t)(i < -32767 ? -32767 : (i > 32767 ? 32767 : i));
}

void addSine(std::vector<int16_t>& out, float freq, float dur,
             float amp, int sr, int startSample, bool fade) {
    int n = (int)(dur * sr);
    if ((int)out.size() < startSample + n) out.resize(startSample + n, 0);
    for (int i = 0; i < n; i++) {
        float t    = (float)i / sr;
        float env  = fade ? (1.0f - (float)i / n) : 1.0f;
        float s    = sinf(2.0f * 3.14159f * freq * t) * amp * env;
        out[startSample + i] = clamp16((float)out[startSample + i] / 32767.0f + s);
    }
}

void addSquare(std::vector<int16_t>& out, float freq, float dur,
               float amp, int sr, int startSample, bool fade) {
    int n = (int)(dur * sr);
    if ((int)out.size() < startSample + n) out.resize(startSample + n, 0);
    for (int i = 0; i < n; i++) {
        float t   = (float)i / sr;
        float env = fade ? (1.0f - (float)i / n) : 1.0f;
        float s   = (sinf(2.0f * 3.14159f * freq * t) > 0.0f ? 1.0f : -1.0f) * amp * env * 0.5f;
        out[startSample + i] = clamp16((float)out[startSample + i] / 32767.0f + s);
    }
}

void addNoise(std::vector<int16_t>& out, float dur,
              float amp, int sr, int startSample, bool fade) {
    int n = (int)(dur * sr);
    if ((int)out.size() < startSample + n) out.resize(startSample + n, 0);
    for (int i = 0; i < n; i++) {
        float env = fade ? (1.0f - (float)i / n) : 1.0f;
        float s   = ((float)rand() / RAND_MAX * 2.0f - 1.0f) * amp * env;
        out[startSample + i] = clamp16((float)out[startSample + i] / 32767.0f + s);
    }
}

void addClick(std::vector<int16_t>& out, float amp, int sr) {
    int n = sr / 100;  // 10ms
    if ((int)out.size() < n) out.resize(n, 0);
    for (int i = 0; i < n; i++) {
        float env = 1.0f - (float)i / n;
        float s   = sinf((float)i * 0.8f) * amp * env * env;
        out[i] = clamp16((float)out[i] / 32767.0f + s);
    }
}

void applyADSR(std::vector<int16_t>& buf, int start, int len,
               float attack, float decay, float sustain, float release, int sr) {
    int a = (int)(attack  * sr);
    int d = (int)(decay   * sr);
    int r = (int)(release * sr);
    int s = len - a - d - r;
    if (s < 0) s = 0;
    for (int i = 0; i < len && (start+i) < (int)buf.size(); i++) {
        float env;
        if      (i < a)         env = (float)i / a;
        else if (i < a+d)       env = 1.0f - (1.0f-sustain)*(float)(i-a)/d;
        else if (i < a+d+s)     env = sustain;
        else                    env = sustain * (1.0f - (float)(i-a-d-s)/r);
        buf[start+i] = clamp16((float)buf[start+i]/32767.0f * env);
    }
}
} // namespace Synth

// ─────────────────────────────────────────────────────────────────────────────
//  Sound synthesis
// ─────────────────────────────────────────────────────────────────────────────
SoundBuffer SoundBuffer::synthesize(SoundID id) {
    SoundBuffer b;
    b.sampleRate = 44100;
    int sr = b.sampleRate;

    switch (id) {
    case SoundID::Coin: {
        // Bright ascending chirp
        int n = (int)(0.15f * sr);
        b.samples.resize(n, 0);
        for (int i = 0; i < n; i++) {
            float t   = (float)i / sr;
            float env = expf(-t * 15.0f);
            float freq = 660.0f + 880.0f * ((float)i / n);
            float s   = sinf(2.0f * 3.14159f * freq * t) * 0.6f * env;
            b.samples[i] = Synth::clamp16(s);
        }
        break;
    }
    case SoundID::Jump: {
        // Rising whoosh + soft thud
        Synth::addSine(b.samples, 200.0f, 0.08f, 0.5f, sr, 0, false);
        Synth::addSine(b.samples, 400.0f, 0.08f, 0.3f, sr, 0, true);
        Synth::addNoise(b.samples, 0.04f, 0.2f, sr, 0, true);
        Synth::applyADSR(b.samples, 0, (int)b.samples.size(), 0.01f, 0.02f, 0.5f, 0.05f, sr);
        break;
    }
    case SoundID::Roll: {
        // Low rumble
        Synth::addNoise(b.samples, 0.12f, 0.3f, sr, 0, true);
        Synth::addSine(b.samples, 80.0f, 0.12f, 0.2f, sr, 0, true);
        break;
    }
    case SoundID::LaneSwitch: {
        // Quick click + short tone
        Synth::addClick(b.samples, 0.4f, sr);
        Synth::addSine(b.samples, 330.0f, 0.06f, 0.3f, sr, sr/100, true);
        break;
    }
    case SoundID::Hit: {
        // Impact crunch
        Synth::addNoise(b.samples, 0.08f, 0.7f, sr, 0, false);
        Synth::addSquare(b.samples, 60.0f, 0.1f, 0.5f, sr, 0, true);
        Synth::applyADSR(b.samples, 0, (int)b.samples.size(), 0.001f, 0.03f, 0.1f, 0.05f, sr);
        break;
    }
    case SoundID::PowerUp: {
        // Ascending chord arpeggio
        float notes[] = {261.63f, 329.63f, 392.0f, 523.25f};
        for (int i = 0; i < 4; i++) {
            Synth::addSine(b.samples, notes[i], 0.08f, 0.4f, sr, i * sr/20, true);
        }
        Synth::applyADSR(b.samples, 0, (int)b.samples.size(), 0.005f, 0.1f, 0.3f, 0.15f, sr);
        break;
    }
    case SoundID::GameOver: {
        // Sad descending scale
        float scale[] = {392.0f, 349.23f, 329.63f, 293.66f, 261.63f};
        for (int i = 0; i < 5; i++) {
            int start = i * sr / 6;
            Synth::addSine(b.samples, scale[i], 0.18f, 0.35f, sr, start, true);
        }
        break;
    }
    case SoundID::Countdown: {
        // Beep beep beep beep GO!
        for (int i = 0; i < 3; i++) {
            Synth::addSine(b.samples, 440.0f, 0.1f, 0.5f, sr, i * sr/2, true);
        }
        // "GO!" — higher pitch
        Synth::addSine(b.samples, 880.0f, 0.2f, 0.7f, sr, 3 * sr/2, true);
        Synth::addSine(b.samples, 1100.0f, 0.15f, 0.4f, sr, 3 * sr/2 + sr/10, true);
        break;
    }
    case SoundID::ButtonClick: {
        Synth::addClick(b.samples, 0.6f, sr);
        Synth::addSine(b.samples, 1200.0f, 0.04f, 0.2f, sr, 0, true);
        break;
    }
    case SoundID::Multiplier: {
        // Fanfare: major triad ascending fast
        float triad[] = {523.25f, 659.26f, 783.99f, 1046.50f};
        for (int i = 0; i < 4; i++) {
            Synth::addSine(b.samples, triad[i], 0.06f, 0.4f, sr, i * sr/25, true);
        }
        break;
    }
    case SoundID::Shield: {
        // Electric hum
        Synth::addSine(b.samples, 180.0f, 0.25f, 0.3f, sr, 0, false);
        Synth::addSine(b.samples, 360.0f, 0.25f, 0.15f, sr, 0, false);
        Synth::addNoise(b.samples, 0.25f, 0.05f, sr, 0, false);
        Synth::applyADSR(b.samples, 0, (int)b.samples.size(), 0.01f, 0.05f, 0.7f, 0.1f, sr);
        break;
    }
    case SoundID::Magnet: {
        // Rising magnetic hum
        int n = (int)(0.2f * sr);
        b.samples.resize(n, 0);
        for (int i = 0; i < n; i++) {
            float t    = (float)i / sr;
            float freq = 200.0f + 400.0f * ((float)i / n);
            float env  = 0.5f * (1.0f - expf(-t * 20.0f));
            float s    = sinf(2.0f * 3.14159f * freq * t) * env;
            b.samples[i] = Synth::clamp16(s);
        }
        break;
    }
    default: break;
    }

    return b;
}

// ─────────────────────────────────────────────────────────────────────────────
//  OpenSL ES AudioManager
// ─────────────────────────────────────────────────────────────────────────────
AudioManager& AudioManager::get() {
    static AudioManager am;
    return am;
}

bool AudioManager::init() {
    if (m_inited) return true;

    // Create engine
    SLresult result = slCreateEngine(&m_engine, 0, nullptr, 0, nullptr, nullptr);
    if (result != SL_RESULT_SUCCESS) { LOGE("AudioManager: slCreateEngine failed"); return false; }
    (*m_engine)->Realize(m_engine, SL_BOOLEAN_FALSE);

    result = (*m_engine)->GetInterface(m_engine, SL_IID_ENGINE, &m_engineItf);
    if (result != SL_RESULT_SUCCESS) { LOGE("AudioManager: GetInterface ENGINE failed"); return false; }

    // Create output mix
    result = (*m_engineItf)->CreateOutputMix(m_engineItf, &m_outputMix, 0, nullptr, nullptr);
    if (result != SL_RESULT_SUCCESS) { LOGE("AudioManager: CreateOutputMix failed"); return false; }
    (*m_outputMix)->Realize(m_outputMix, SL_BOOLEAN_FALSE);

    // Synthesize all sounds
    for (int i = 0; i < (int)SoundID::COUNT; i++) {
        m_sounds[i] = SoundBuffer::synthesize((SoundID)i);
    }

    m_inited = true;
    LOGI("AudioManager: initialized with %d sounds", (int)SoundID::COUNT);
    return true;
}

bool AudioManager::createPlayer(Player& p, const SoundBuffer& buf) {
    if (buf.samples.empty()) return false;

    // Copy buffer
    p.buffer = buf.samples;

    SLDataLocator_AndroidSimpleBufferQueue bqLoc = {SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE, 2};
    SLDataFormat_PCM format = {
        SL_DATAFORMAT_PCM, 1, SL_SAMPLINGRATE_44_1,
        SL_PCMSAMPLEFORMAT_FIXED_16, SL_PCMSAMPLEFORMAT_FIXED_16,
        SL_SPEAKER_FRONT_CENTER, SL_BYTEORDER_LITTLEENDIAN
    };
    SLDataSource src = {&bqLoc, &format};
    SLDataLocator_OutputMix outLoc = {SL_DATALOCATOR_OUTPUTMIX, m_outputMix};
    SLDataSink sink = {&outLoc, nullptr};

    const SLInterfaceID iids[] = {SL_IID_BUFFERQUEUE, SL_IID_VOLUME};
    const SLboolean reqs[]    = {SL_BOOLEAN_TRUE,    SL_BOOLEAN_TRUE};

    SLresult res = (*m_engineItf)->CreateAudioPlayer(m_engineItf, &p.playerObj,
                                                     &src, &sink, 2, iids, reqs);
    if (res != SL_RESULT_SUCCESS) return false;
    (*p.playerObj)->Realize(p.playerObj, SL_BOOLEAN_FALSE);
    (*p.playerObj)->GetInterface(p.playerObj, SL_IID_PLAY, &p.play);
    (*p.playerObj)->GetInterface(p.playerObj, SL_IID_BUFFERQUEUE, &p.bq);
    (*p.playerObj)->GetInterface(p.playerObj, SL_IID_VOLUME, &p.volume);
    return true;
}

AudioManager::Player* AudioManager::getFreePlayer() {
    for (auto& p : m_players) {
        if (!p.busy) return &p;
        // Check if done (buffer queue empty)
        SLBufferQueueState state;
        if (p.bq && (*p.bq)->GetState(p.bq, &state) == SL_RESULT_SUCCESS) {
            if (state.count == 0) { p.busy = false; return &p; }
        }
    }
    return nullptr;
}

void AudioManager::playSound(SoundID id, float volume, float pitch) {
    if (!m_inited) return;
    int idx = (int)id;
    if (idx < 0 || idx >= (int)SoundID::COUNT) return;
    const SoundBuffer& buf = m_sounds[idx];
    if (!buf.valid()) return;

    Player* p = getFreePlayer();
    if (!p) return;

    // Destroy old player if needed
    if (p->playerObj) {
        (*p->playerObj)->Destroy(p->playerObj);
        p->playerObj = nullptr; p->play = nullptr; p->bq = nullptr; p->volume = nullptr;
    }

    if (!createPlayer(*p, buf)) return;

    // Set volume
    float vol = clampf(volume * sfxVolume, 0.0f, 1.0f);
    SLmillibel mb = (SLmillibel)((1.0f - vol) * -4000.0f);
    if (p->volume) (*p->volume)->SetVolumeLevel(p->volume, mb);

    // Queue buffer and play
    (*p->bq)->Enqueue(p->bq, p->buffer.data(),
                      (SLuint32)(p->buffer.size() * sizeof(int16_t)));
    (*p->play)->SetPlayState(p->play, SL_PLAYSTATE_PLAYING);
    p->busy = true;
}

void AudioManager::setMusicVolume(float v) { musicVolume = clampf(v, 0.0f, 1.0f); }
void AudioManager::setSFXVolume(float v)   { sfxVolume   = clampf(v, 0.0f, 1.0f); }

void AudioManager::stopAll() {
    for (auto& p : m_players) {
        if (p.play) (*p.play)->SetPlayState(p.play, SL_PLAYSTATE_STOPPED);
        p.busy = false;
    }
}

void AudioManager::destroy() {
    stopAll();
    for (auto& p : m_players) {
        if (p.playerObj) { (*p.playerObj)->Destroy(p.playerObj); p.playerObj = nullptr; }
    }
    if (m_outputMix) { (*m_outputMix)->Destroy(m_outputMix); m_outputMix = nullptr; }
    if (m_engine)    { (*m_engine)->Destroy(m_engine);    m_engine = nullptr; }
    m_inited = false;
}
