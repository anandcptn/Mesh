#include "particle.h"
#include "shader.h"
#include "texture.h"
#include "gl_utils.h"
#include <cstring>
#include <cstdlib>
#include <algorithm>

ParticleSystem& ParticleSystem::get() { static ParticleSystem ps; return ps; }

bool ParticleSystem::init(int poolSize) {
    m_poolSize = poolSize;
    m_pool.resize(poolSize);
    m_gpuBuf.resize(poolSize);
    for (auto& p : m_pool) p.alive = false;
    for (auto& e : m_emitters) e.active = false;

    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, poolSize * sizeof(GPUParticle), nullptr, GL_DYNAMIC_DRAW);
    // pos(3), color(4), size(1), rot(1) = 9 floats
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(GPUParticle),(void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1,4,GL_FLOAT,GL_FALSE,sizeof(GPUParticle),(void*)(3*sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2,1,GL_FLOAT,GL_FALSE,sizeof(GPUParticle),(void*)(7*sizeof(float)));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3,1,GL_FLOAT,GL_FALSE,sizeof(GPUParticle),(void*)(8*sizeof(float)));
    glBindVertexArray(0);
    return true;
}

void ParticleSystem::destroy() {
    if (m_vao) glDeleteVertexArrays(1, &m_vao);
    if (m_vbo) glDeleteBuffers(1, &m_vbo);
    m_vao = m_vbo = 0;
}

Particle* ParticleSystem::getFreeParticle() {
    for (auto& p : m_pool) if (!p.alive) return &p;
    return nullptr;
}

void ParticleSystem::spawnParticle(const ParticleEmitter& e, Particle& p) {
    const EmitterConfig& c = e.cfg;
    p.alive = true;
    // Position
    float a = randf() * TWO_PI, r = randf() * c.posRadius;
    p.pos = e.position + c.posOffset + Vec3{cosf(a)*r, 0, sinf(a)*r};
    // Velocity
    p.vel = c.velBase + Vec3{
        (randf()*2-1)*c.velRandom.x,
        (randf()*2-1)*c.velRandom.y,
        (randf()*2-1)*c.velRandom.z
    };
    // Life
    float lifetime = c.lifeMin + randf()*(c.lifeMax-c.lifeMin);
    p.life      = 0;
    p.lifeSpeed = 1.0f / lifetime;
    // Size
    p.startSize = c.sizeStart + (randf()*2-1)*c.sizeRand;
    p.endSize   = c.sizeEnd;
    p.size      = p.startSize;
    // Color
    if (c.randomHue) {
        Vec4 hc = Color::fromHSV(randf()*360.0f, 0.8f, 1.0f);
        p.startColor = hc; p.endColor = Vec4{hc.x,hc.y,hc.z,0};
    } else {
        p.startColor = c.colorStart;
        p.endColor   = c.colorEnd;
    }
    // Rotation
    p.rotation  = c.rotMin + randf()*(c.rotMax-c.rotMin);
    p.rotSpeed  = c.rotSpeedMin + randf()*(c.rotSpeedMax-c.rotSpeedMin);
    p.gravity   = c.gravity;
    p.acc       = {};
}

void ParticleSystem::update(float dt) {
    // Update emitters
    for (auto& e : m_emitters) {
        if (!e.active) continue;
        e.elapsed += dt;
        // Check duration
        if (e.cfg.duration > 0 && e.elapsed >= e.cfg.duration) {
            e.active   = false;
            e.finished = true;
            continue;
        }
        // Burst
        if (e.cfg.burstCount > 0 && e.elapsed <= dt*2) {
            for (int i = 0; i < e.cfg.burstCount; i++) {
                Particle* p = getFreeParticle();
                if (p) spawnParticle(e, *p);
            }
            e.active = false; e.finished = true;
            continue;
        }
        // Continuous
        if (e.cfg.spawnRate > 0) {
            e.timer += dt;
            float interval = 1.0f / e.cfg.spawnRate;
            while (e.timer >= interval) {
                e.timer -= interval;
                Particle* p = getFreeParticle();
                if (p) spawnParticle(e, *p);
            }
        }
    }

    // Update particles
    for (auto& p : m_pool) {
        if (!p.alive) continue;
        p.life += p.lifeSpeed * dt;
        if (p.life >= 1.0f) { p.alive = false; continue; }
        float t = p.life;
        p.vel.y += p.gravity * dt;
        p.vel    = p.vel * powf(0.95f, dt * 60.0f);  // drag
        p.pos    = p.pos + p.vel * dt;
        p.size   = lerp(p.startSize, p.endSize, t);
        p.rotation += p.rotSpeed * dt;
        // Colour interpolation
    }
}

void ParticleSystem::render(const Mat4& vp, const Vec3& camRight, const Vec3& camUp) {
    int count = 0;
    for (auto& p : m_pool) {
        if (!p.alive) continue;
        float t = p.life;
        Vec4 col = mixColor(p.startColor, p.endColor, t);
        GPUParticle& gp = m_gpuBuf[count++];
        gp.x = p.pos.x; gp.y = p.pos.y; gp.z = p.pos.z;
        gp.r = col.x; gp.g = col.y; gp.b = col.z; gp.a = col.w;
        gp.size     = p.size * 60.0f;  // convert world units → px
        gp.rotation = p.rotation;
        if (count >= m_poolSize) break;
    }
    if (count == 0) return;

    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, count * sizeof(GPUParticle), m_gpuBuf.data());

    auto& sh = ShaderLibrary::get().particle();
    sh.use();
    sh.setMat4("uVP", vp);
    sh.setVec3("uCamRight", camRight);
    sh.setVec3("uCamUp",    camUp);
    sh.setInt("uSprite",  0);
    sh.setInt("uCircle",  1);

    TextureCache::get().particle().bind(0);

    glEnable(GL_PROGRAM_POINT_SIZE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);

    glBindVertexArray(m_vao);
    glDrawArrays(GL_POINTS, 0, count);
    glBindVertexArray(0);

    glDepthMask(GL_TRUE);
    glDisable(GL_PROGRAM_POINT_SIZE);
}

int ParticleSystem::findFreeSlot() const {
    for (int i = 0; i < MAX_EMITTERS; i++)
        if (!m_emitters[i].active && m_emitters[i].finished || !m_emitters[i].active)
            return i;
    return -1;
}

int ParticleSystem::addEmitter(const Vec3& pos, const EmitterConfig& cfg) {
    int slot = findFreeSlot();
    if (slot < 0) return -1;
    auto& e    = m_emitters[slot];
    e.position = pos;
    e.cfg      = cfg;
    e.timer    = 0;
    e.elapsed  = 0;
    e.active   = true;
    e.finished = false;
    return slot;
}

void ParticleSystem::removeEmitter(int id) {
    if (id < 0 || id >= MAX_EMITTERS) return;
    m_emitters[id].active = false;
}

void ParticleSystem::stopEmitter(int id) {
    if (id < 0 || id >= MAX_EMITTERS) return;
    m_emitters[id].cfg.spawnRate = 0;
    m_emitters[id].cfg.burstCount = 0;
}

void ParticleSystem::moveEmitter(int id, const Vec3& pos) {
    if (id < 0 || id >= MAX_EMITTERS) return;
    m_emitters[id].position = pos;
}

void ParticleSystem::clearAll() {
    for (auto& e : m_emitters) e.active = false;
    for (auto& p : m_pool)     p.alive  = false;
}

int ParticleSystem::activeParticleCount() const {
    int n = 0;
    for (auto& p : m_pool) if (p.alive) n++;
    return n;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Effect presets
// ─────────────────────────────────────────────────────────────────────────────
int ParticleSystem::emitCoinCollect(const Vec3& pos, int count) {
    EmitterConfig c;
    c.burstCount  = count;
    c.lifeMin     = 0.4f; c.lifeMax = 0.8f;
    c.velBase     = {0, 3, 0};
    c.velRandom   = {2, 2, 2};
    c.sizeStart   = 0.12f; c.sizeEnd = 0;
    c.colorStart  = {1.0f,0.9f,0.2f,1.0f};
    c.colorEnd    = {1.0f,0.6f,0.0f,0.0f};
    c.gravity     = -8.0f;
    c.additive    = true;
    return addEmitter(pos, c);
}

int ParticleSystem::emitDustCloud(const Vec3& pos) {
    EmitterConfig c;
    c.spawnRate   = 40;
    c.lifeMin     = 0.3f; c.lifeMax = 0.6f;
    c.posRadius   = 0.5f;
    c.velBase     = {0,0.5f,2};
    c.velRandom   = {1.5f,0.5f,1.0f};
    c.sizeStart   = 0.3f; c.sizeEnd = 0.6f;
    c.sizeRand    = 0.1f;
    c.colorStart  = {0.8f,0.7f,0.6f,0.4f};
    c.colorEnd    = {0.8f,0.7f,0.6f,0.0f};
    c.gravity     = 0.5f;
    c.duration    = 0.5f;
    return addEmitter(pos, c);
}

int ParticleSystem::emitExplosion(const Vec3& pos) {
    EmitterConfig c;
    c.burstCount  = 40;
    c.lifeMin     = 0.3f; c.lifeMax = 0.7f;
    c.velBase     = {};
    c.velRandom   = {5,5,5};
    c.sizeStart   = 0.25f; c.sizeEnd = 0;
    c.colorStart  = {1.0f,0.6f,0.1f,1.0f};
    c.colorEnd    = {0.8f,0.2f,0.0f,0.0f};
    c.gravity     = -3.0f;
    c.additive    = true;
    return addEmitter(pos, c);
}

int ParticleSystem::emitSpeedLines(const Vec3& pos) {
    EmitterConfig c;
    c.spawnRate   = 80;
    c.lifeMin     = 0.1f; c.lifeMax = 0.3f;
    c.posRadius   = 2.0f;
    c.velBase     = {0,0,8};
    c.velRandom   = {0.5f,0.5f,3.0f};
    c.sizeStart   = 0.04f; c.sizeEnd = 0;
    c.colorStart  = {0.7f,0.85f,1.0f,0.6f};
    c.colorEnd    = {0.7f,0.85f,1.0f,0.0f};
    c.gravity     = 0;
    c.additive    = true;
    c.duration    = 0.3f;
    return addEmitter(pos, c);
}

int ParticleSystem::emitConfetti(const Vec3& pos, int count) {
    EmitterConfig c;
    c.burstCount  = count;
    c.lifeMin     = 1.0f; c.lifeMax = 2.0f;
    c.velBase     = {0, 4, -1};
    c.velRandom   = {4, 3, 2};
    c.sizeStart   = 0.15f; c.sizeEnd = 0.05f;
    c.randomHue   = true;
    c.gravity     = -5.0f;
    c.circle      = false;
    c.rotSpeedMin = -6; c.rotSpeedMax = 6;
    return addEmitter(pos, c);
}

int ParticleSystem::emitPowerUpGlow(const Vec3& pos, const Vec4& color) {
    EmitterConfig c;
    c.spawnRate   = 30;
    c.lifeMin     = 0.5f; c.lifeMax = 1.0f;
    c.posRadius   = 0.4f;
    c.velBase     = {0, 1, 0};
    c.velRandom   = {0.5f, 0.5f, 0.5f};
    c.sizeStart   = 0.2f; c.sizeEnd = 0;
    c.colorStart  = color;
    c.colorEnd    = {color.x, color.y, color.z, 0};
    c.gravity     = 0.5f;
    c.additive    = true;
    c.duration    = 0.8f;
    return addEmitter(pos, c);
}

int ParticleSystem::emitSparks(const Vec3& pos, const Vec3& dir, int count) {
    EmitterConfig c;
    c.burstCount  = count;
    c.lifeMin     = 0.2f; c.lifeMax = 0.5f;
    c.velBase     = dir * 4.0f;
    c.velRandom   = {3,3,3};
    c.sizeStart   = 0.06f; c.sizeEnd = 0;
    c.colorStart  = {1.0f,0.9f,0.3f,1.0f};
    c.colorEnd    = {1.0f,0.3f,0.0f,0.0f};
    c.gravity     = -10.0f;
    c.additive    = true;
    return addEmitter(pos, c);
}

int ParticleSystem::emitTrail(const Vec3& pos, const Vec4& color) {
    EmitterConfig c;
    c.spawnRate   = 60;
    c.lifeMin     = 0.15f; c.lifeMax = 0.3f;
    c.posRadius   = 0.2f;
    c.velBase     = {0, 0, 2};
    c.velRandom   = {0.5f,0.5f,0.5f};
    c.sizeStart   = 0.15f; c.sizeEnd = 0;
    c.colorStart  = color;
    c.colorEnd    = {color.x,color.y,color.z,0};
    c.gravity     = 0;
    c.additive    = true;
    c.duration    = 0.5f;
    return addEmitter(pos, c);
}

int ParticleSystem::emitSmoke(const Vec3& pos) {
    EmitterConfig c;
    c.spawnRate   = 20;
    c.lifeMin     = 0.8f; c.lifeMax = 1.5f;
    c.posRadius   = 0.3f;
    c.velBase     = {0, 1.5f, 0};
    c.velRandom   = {0.5f,0.5f,0.5f};
    c.sizeStart   = 0.4f; c.sizeEnd = 1.2f;
    c.colorStart  = {0.5f,0.5f,0.5f,0.3f};
    c.colorEnd    = {0.5f,0.5f,0.5f,0.0f};
    c.gravity     = -0.5f;
    c.duration    = 1.0f;
    return addEmitter(pos, c);
}

int ParticleSystem::emitStars(const Vec3& pos, int count) {
    EmitterConfig c;
    c.burstCount  = count;
    c.lifeMin     = 0.5f; c.lifeMax = 1.2f;
    c.velBase     = {0, 3, 0};
    c.velRandom   = {3, 2, 3};
    c.sizeStart   = 0.2f; c.sizeEnd = 0;
    c.colorStart  = {1,1,0.4f,1};
    c.colorEnd    = {1,0.8f,0,0};
    c.gravity     = -4.0f;
    c.rotSpeedMin = -5; c.rotSpeedMax = 5;
    c.circle      = false;
    return addEmitter(pos, c);
}

int ParticleSystem::emitRainbow(const Vec3& pos) {
    EmitterConfig c;
    c.burstCount  = 50;
    c.lifeMin     = 0.8f; c.lifeMax = 1.5f;
    c.velBase     = {0,5,0};
    c.velRandom   = {5,3,5};
    c.sizeStart   = 0.18f; c.sizeEnd = 0;
    c.randomHue   = true;
    c.gravity     = -6.0f;
    return addEmitter(pos, c);
}
