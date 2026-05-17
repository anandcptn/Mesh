#pragma once
#include "math_utils.h"
#include "gl_utils.h"
#include <vector>
#include <functional>

// ─────────────────────────────────────────────────────────────────────────────
//  Single particle state
// ─────────────────────────────────────────────────────────────────────────────
struct Particle {
    Vec3  pos;
    Vec3  vel;
    Vec3  acc         = {};
    float life        = 0;   // 0=alive, 1=dead
    float lifeSpeed   = 1;   // 1/totalLifeTime
    float size        = 1;
    float startSize   = 1;
    float endSize     = 0;
    float rotation    = 0;
    float rotSpeed    = 0;
    Vec4  startColor;
    Vec4  endColor;
    float gravity     = 0;
    bool  alive       = false;
};

// ─────────────────────────────────────────────────────────────────────────────
//  Emitter config
// ─────────────────────────────────────────────────────────────────────────────
struct EmitterConfig {
    // Spawn rate
    float  spawnRate      = 50;  // particles/sec
    int    burstCount     = 0;   // >0 → burst mode

    // Life
    float  lifeMin        = 0.5f;
    float  lifeMax        = 1.5f;

    // Position offset (local to emitter position)
    Vec3   posOffset      = {};
    float  posRadius      = 0.0f;

    // Velocity
    Vec3   velBase        = {0, 2, 0};
    Vec3   velRandom      = {1, 1, 1};

    // Size
    float  sizeStart      = 0.1f;
    float  sizeEnd        = 0.0f;
    float  sizeRand       = 0.05f;

    // Color
    Vec4   colorStart     = {1,1,1,1};
    Vec4   colorEnd       = {1,1,1,0};
    // Override per-particle color with random hue
    bool   randomHue      = false;

    // Physics
    float  gravity        = -2.0f;
    float  drag           = 0.95f;

    // Rotation
    float  rotMin         = 0;
    float  rotMax         = TWO_PI;
    float  rotSpeedMin    = -3;
    float  rotSpeedMax    = 3;

    // Rendering
    bool   circle         = true;   // true=circle sprite, false=square
    bool   additive       = false;  // additive blending for glow

    // Duration (-1 = infinite)
    float  duration       = -1.0f;
};

// ─────────────────────────────────────────────────────────────────────────────
//  Particle emitter (attached to a world position)
// ─────────────────────────────────────────────────────────────────────────────
struct ParticleEmitter {
    Vec3         position  = {};
    EmitterConfig cfg;
    float        timer     = 0;    // time until next spawn
    float        elapsed   = 0;    // total alive time
    bool         active    = true;
    bool         finished  = false;

    int          poolStart = 0;    // index into global pool
    int          poolSize  = 0;
};

// ─────────────────────────────────────────────────────────────────────────────
//  ParticleSystem — global pool, GPU batch rendering
// ─────────────────────────────────────────────────────────────────────────────
class ParticleSystem {
public:
    static ParticleSystem& get();

    bool init(int poolSize = 4096);
    void destroy();

    void update(float dt);
    void render(const Mat4& vp, const Vec3& camRight, const Vec3& camUp);

    // Emit presets (return emitter ID or -1)
    int emitCoinCollect(const Vec3& pos, int count = 12);
    int emitDustCloud  (const Vec3& pos);
    int emitExplosion  (const Vec3& pos);
    int emitSpeedLines (const Vec3& playerPos);
    int emitConfetti   (const Vec3& pos, int count = 30);
    int emitPowerUpGlow(const Vec3& pos, const Vec4& color);
    int emitSparks     (const Vec3& pos, const Vec3& dir, int count = 20);
    int emitTrail      (const Vec3& pos, const Vec4& color);
    int emitSmoke      (const Vec3& pos);
    int emitRainbow    (const Vec3& pos);
    int emitStars      (const Vec3& pos, int count = 15);

    // Generic emitter
    int addEmitter(const Vec3& pos, const EmitterConfig& cfg);
    void removeEmitter(int id);
    void stopEmitter(int id);   // stop spawning, let existing die
    void moveEmitter(int id, const Vec3& pos);
    void clearAll();

    int activeParticleCount() const;

private:
    ParticleSystem() = default;

    static constexpr int MAX_EMITTERS = 64;

    std::vector<Particle>      m_pool;
    ParticleEmitter            m_emitters[MAX_EMITTERS];
    int                        m_poolSize = 0;

    // GPU rendering
    struct GPUParticle {
        float x,y,z;
        float r,g,b,a;
        float size;
        float rotation;
    };

    GLuint m_vao    = 0;
    GLuint m_vbo    = 0;
    std::vector<GPUParticle> m_gpuBuf;

    int  findFreeSlot() const;    // in emitter array
    void spawnParticle(const ParticleEmitter& e, Particle& p);
    Particle* getFreeParticle();
};
