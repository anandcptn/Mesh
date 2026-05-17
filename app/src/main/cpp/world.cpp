#include "world.h"
#include "gl_utils.h"
#include <cstring>
#include <cmath>
#include <cstdlib>

// ─────────────────────────────────────────────────────────────────────────────
//  LightingState
// ─────────────────────────────────────────────────────────────────────────────
LightingState LightingState::makeNoon() {
    LightingState l;
    l.sunDir    = {-0.3f,-1.0f,-0.5f};
    l.sunColor  = {1.0f,0.98f,0.90f};
    l.ambient   = {0.30f,0.32f,0.38f};
    l.skyTop    = {0.10f,0.35f,0.75f};
    l.skyHorizon= {0.55f,0.72f,0.92f};
    l.skyBottom = {0.40f,0.45f,0.50f};
    l.fogColor  = {0.55f,0.72f,0.92f};
    l.fogStart  = 50; l.fogEnd = 130;
    l.timeOfDay = 0.5f;
    l.exposure  = 1.0f;
    l.bloomStrength = 0.3f;
    return l;
}

LightingState LightingState::makeDusk() {
    LightingState l;
    l.sunDir    = {-0.9f,-0.3f,-0.1f};
    l.sunColor  = {1.0f,0.55f,0.20f};
    l.ambient   = {0.18f,0.12f,0.20f};
    l.skyTop    = {0.05f,0.08f,0.25f};
    l.skyHorizon= {0.85f,0.40f,0.15f};
    l.skyBottom = {0.20f,0.10f,0.05f};
    l.fogColor  = {0.55f,0.28f,0.12f};
    l.fogStart  = 30; l.fogEnd = 90;
    l.timeOfDay = 0.15f;
    l.exposure  = 1.3f;
    l.bloomStrength = 0.6f;
    return l;
}

LightingState LightingState::makeDawn() {
    LightingState l;
    l.sunDir    = {0.8f,-0.35f,-0.2f};
    l.sunColor  = {1.0f,0.70f,0.35f};
    l.ambient   = {0.20f,0.18f,0.25f};
    l.skyTop    = {0.12f,0.18f,0.45f};
    l.skyHorizon= {0.80f,0.50f,0.25f};
    l.skyBottom = {0.18f,0.12f,0.10f};
    l.fogColor  = {0.60f,0.40f,0.22f};
    l.fogStart  = 35; l.fogEnd = 95;
    l.timeOfDay = 0.85f;
    l.exposure  = 1.2f;
    l.bloomStrength = 0.55f;
    return l;
}

LightingState LightingState::makeNight() {
    LightingState l;
    l.sunDir    = {0.2f,-1.0f,0.1f};
    l.sunColor  = {0.15f,0.18f,0.25f};
    l.ambient   = {0.08f,0.09f,0.15f};
    l.skyTop    = {0.01f,0.01f,0.06f};
    l.skyHorizon= {0.04f,0.05f,0.12f};
    l.skyBottom = {0.02f,0.02f,0.04f};
    l.fogColor  = {0.03f,0.04f,0.10f};
    l.fogStart  = 20; l.fogEnd = 70;
    l.timeOfDay = 0.0f;
    l.exposure  = 2.5f;
    l.bloomStrength = 1.2f;
    return l;
}

void LightingState::update(float gameTime) {
    // Cycle through lighting presets every 120 seconds
    float cycle = fmodf(gameTime, 120.0f) / 120.0f;
    LightingState a, b;
    float t;
    if (cycle < 0.25f) {
        a = makeNoon(); b = makeDusk(); t = cycle / 0.25f;
    } else if (cycle < 0.5f) {
        a = makeDusk(); b = makeNight(); t = (cycle - 0.25f) / 0.25f;
    } else if (cycle < 0.75f) {
        a = makeNight(); b = makeDawn(); t = (cycle - 0.5f) / 0.25f;
    } else {
        a = makeDawn(); b = makeNoon(); t = (cycle - 0.75f) / 0.25f;
    }
    interpolateTo(b, Ease::smootherstep(0, 1, t));
    (void)a;
    *this = b; // simplified: just snap for now
    // Actually smoothly blend
    sunDir     = mix(a.sunDir,     b.sunDir,     t);
    sunColor   = mix(a.sunColor,   b.sunColor,   t);
    ambient    = mix(a.ambient,    b.ambient,     t);
    skyTop     = mix(a.skyTop,     b.skyTop,      t);
    skyHorizon = mix(a.skyHorizon, b.skyHorizon,  t);
    skyBottom  = mix(a.skyBottom,  b.skyBottom,   t);
    fogColor   = mix(a.fogColor,   b.fogColor,    t);
    fogStart   = lerp(a.fogStart,  b.fogStart,    t);
    fogEnd     = lerp(a.fogEnd,    b.fogEnd,      t);
    timeOfDay  = lerp(a.timeOfDay, b.timeOfDay,   t);
    exposure   = lerp(a.exposure,  b.exposure,    t);
    bloomStrength = lerp(a.bloomStrength, b.bloomStrength, t);
}

void LightingState::interpolateTo(const LightingState& target, float t) {
    sunDir      = mix(sunDir,      target.sunDir,     t);
    sunColor    = mix(sunColor,    target.sunColor,   t);
    ambient     = mix(ambient,     target.ambient,    t);
    skyTop      = mix(skyTop,      target.skyTop,     t);
    skyHorizon  = mix(skyHorizon,  target.skyHorizon, t);
    skyBottom   = mix(skyBottom,   target.skyBottom,  t);
    fogColor    = mix(fogColor,    target.fogColor,   t);
    fogStart    = lerp(fogStart,   target.fogStart,   t);
    fogEnd      = lerp(fogEnd,     target.fogEnd,     t);
    timeOfDay   = lerp(timeOfDay,  target.timeOfDay,  t);
    exposure    = lerp(exposure,   target.exposure,   t);
    bloomStrength= lerp(bloomStrength, target.bloomStrength, t);
}

// ─────────────────────────────────────────────────────────────────────────────
//  WorldManager
// ─────────────────────────────────────────────────────────────────────────────
void WorldManager::reset() {
    m_chunks.clear();
    m_scrollZ      = 0;
    m_nextChunkZ   = 0;
    m_roadUVOffset = 0;
    m_gameTime     = 0;
    m_neonTimer    = 0;
    m_chunkIndex   = 0;
    m_lighting     = LightingState::makeNoon();

    // Pre-spawn initial chunks
    for (int i = 0; i < VISIBLE_CHUNKS; i++) {
        spawnChunk(m_nextChunkZ);
    }
}

void WorldManager::update(float dt, float scrollZ, float gameSpeed) {
    m_scrollZ      = scrollZ;
    m_gameTime    += dt;
    m_roadUVOffset = fmodf(scrollZ * 0.1f, 1.0f);

    // Neon timer
    if (m_neonTimer > 0) m_neonTimer -= dt;

    // Occasionally enter neon night mode
    if (m_chunkIndex > 0 && m_chunkIndex % 15 == 0 && m_neonTimer <= 0) {
        m_neonTimer = 8.0f;
    }

    // Lighting
    m_lighting.update(m_gameTime);

    // Fog narrows as speed increases
    float speedFactor = gameSpeed / 15.0f;
    m_lighting.fogStart = lerp(50.0f, 30.0f, speedFactor);
    m_lighting.fogEnd   = lerp(130.0f, 80.0f, speedFactor);

    // Spawn new chunks ahead of camera
    while (m_nextChunkZ > scrollZ - CHUNK_LENGTH * VISIBLE_CHUNKS) {
        spawnChunk(m_nextChunkZ);
    }

    cullChunks();
}

void WorldManager::spawnChunk(float zStart) {
    WorldChunk c = generateChunk(zStart, m_chunkIndex++);
    m_chunks.push_back(std::move(c));
    m_nextChunkZ = zStart - CHUNK_LENGTH;
}

void WorldManager::cullChunks() {
    // Remove chunks that are too far behind camera
    float cull = m_scrollZ + CHUNK_LENGTH * 2;
    m_chunks.erase(
        std::remove_if(m_chunks.begin(), m_chunks.end(),
            [cull](const WorldChunk& c){ return c.zStart > cull; }),
        m_chunks.end()
    );
}

WorldChunk WorldManager::generateChunk(float zStart, int index) {
    WorldChunk chunk;
    chunk.zStart = zStart;
    chunk.length = CHUNK_LENGTH;

    // Tunnels every ~20 chunks, starting from chunk 5
    if (index > 5 && index % 20 == 0) {
        chunk.hasTunnel = true;
    }
    // Overpasses every ~12 chunks
    if (index > 3 && index % 12 == 7) {
        chunk.hasOverpass = true;
    }

    addBuildings(chunk, index);
    addStreetDecos(chunk);
    return chunk;
}

void WorldManager::addBuildings(WorldChunk& chunk, int index) {
    // Place 2-4 buildings on each side
    int numBuildings = 2 + (index % 3);
    float spacing    = chunk.length / numBuildings;

    for (int i = 0; i < numBuildings; i++) {
        float z      = chunk.zStart - (i + 0.5f) * spacing;
        int   variant= (index * 7 + i * 3) % 4;
        float bWidth = 4.0f + (variant % 2) * 2.0f;

        // Left side building
        {
            Decoration d;
            d.type    = DecoType::Building;
            d.variant = variant;
            d.pos     = {-(ROAD_HALF_WIDTH + SIDEWALK_WIDTH + bWidth * 0.5f),
                          0, z};
            d.yaw     = 0;
            d.scale   = 0.8f + Noise::hash2((float)i, (float)index) * 0.5f;
            // Neon tint for night sections
            if (m_neonTimer > 0 || (index % 8 < 3)) {
                float hue = Noise::hash2((float)variant, (float)i) * 360.0f;
                d.colorTint = Color::fromHSV(hue, 0.4f, 1.0f);
                d.colorTint.w = 1.0f;
            }
            chunk.decos.push_back(d);
        }
        // Right side building
        {
            Decoration d;
            d.type    = DecoType::Building;
            d.variant = (variant + 2) % 4;
            d.pos     = {ROAD_HALF_WIDTH + SIDEWALK_WIDTH + bWidth * 0.5f, 0, z};
            d.yaw     = PI;
            d.scale   = 0.8f + Noise::hash2((float)i + 10, (float)index) * 0.5f;
            chunk.decos.push_back(d);
        }
    }
}

void WorldManager::addStreetDecos(WorldChunk& chunk) {
    // Lamp posts every 15 units
    for (float z = chunk.zStart - 5; z > chunk.zStart - chunk.length; z -= 15.0f) {
        // Left lamp
        {Decoration d; d.type=DecoType::LampPost; d.pos={-7.5f,0,z}; chunk.decos.push_back(d);}
        // Right lamp
        {Decoration d; d.type=DecoType::LampPost; d.pos={7.5f,0,z};  chunk.decos.push_back(d);}
    }

    // Trees between buildings and sidewalk
    for (float z = chunk.zStart - 8; z > chunk.zStart - chunk.length; z -= 18.0f) {
        float jitter = Noise::hash2(z, 999.0f) * 4.0f - 2.0f;
        {Decoration d; d.type=DecoType::Tree;
         d.pos={-(ROAD_HALF_WIDTH+2.5f),0,z+jitter};
         d.scale=0.7f+Noise::hash2(z,42.0f)*0.6f;
         chunk.decos.push_back(d);}
        {Decoration d; d.type=DecoType::Tree;
         d.pos={(ROAD_HALF_WIDTH+2.5f),0,z-jitter};
         d.scale=0.7f+Noise::hash2(z,43.0f)*0.6f;
         chunk.decos.push_back(d);}
    }

    // Occasional billboards
    if (Noise::hash2((float)chunk.zStart, 77.0f) > 0.7f) {
        Decoration d;
        d.type  = DecoType::Billboard;
        d.pos   = {-9.0f, 0, chunk.zStart - chunk.length * 0.5f};
        d.scale = 1.2f;
        chunk.decos.push_back(d);
    }
}

float WorldManager::groundNear() const { return m_scrollZ + 10.0f; }
float WorldManager::groundFar()  const { return m_scrollZ - 150.0f; }
