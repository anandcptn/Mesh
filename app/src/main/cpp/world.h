#pragma once
#include "math_utils.h"
#include "mesh.h"
#include <vector>
#include <array>
#include <functional>

// ─────────────────────────────────────────────────────────────────────────────
//  Decoration placed in the world
// ─────────────────────────────────────────────────────────────────────────────
enum class DecoType {
    Building,
    Tree,
    LampPost,
    Billboard,
    Fence,
    Bench,
    FireHydrant,
    TrashCan,
};

struct Decoration {
    DecoType  type;
    Vec3      pos;
    float     yaw       = 0;
    float     scale     = 1;
    int       variant   = 0;  // e.g. building index 0-3
    Vec4      colorTint = {1,1,1,1};
};

// ─────────────────────────────────────────────────────────────────────────────
//  World chunk (one tile of infinite track)
// ─────────────────────────────────────────────────────────────────────────────
struct WorldChunk {
    float              zStart   = 0;
    float              length   = 60.0f;
    std::vector<Decoration> decos;
    bool               hasOverpass  = false;
    bool               hasTunnel    = false;
    float              tunnelYStart = 0;
    float              tunnelYEnd   = 0;
};

// ─────────────────────────────────────────────────────────────────────────────
//  Day/night lighting state
// ─────────────────────────────────────────────────────────────────────────────
struct LightingState {
    Vec3  sunDir      = {-0.5f,-1.0f,-0.3f};
    Vec3  sunColor    = {1.0f, 0.95f, 0.85f};
    Vec3  ambient     = {0.25f,0.28f,0.35f};
    Vec3  skyTop      = {0.15f,0.40f,0.75f};
    Vec3  skyHorizon  = {0.65f,0.78f,0.92f};
    Vec3  skyBottom   = {0.30f,0.35f,0.40f};
    Vec3  fogColor    = {0.65f,0.78f,0.92f};
    float fogStart    = 40.0f;
    float fogEnd      = 120.0f;
    float timeOfDay   = 0.5f;   // 0=midnight 0.5=noon 1=midnight
    float exposure    = 1.0f;
    float bloomStrength = 0.4f;

    void update(float gameTime);
    void interpolateTo(const LightingState& target, float t);
    static LightingState makeNoon();
    static LightingState makeDusk();
    static LightingState makeDawn();
    static LightingState makeNight();
};

// ─────────────────────────────────────────────────────────────────────────────
//  WorldManager — procedural infinite city road
// ─────────────────────────────────────────────────────────────────────────────
class WorldManager {
public:
    static constexpr float ROAD_HALF_WIDTH = 5.0f;
    static constexpr float SIDEWALK_WIDTH  = 6.0f;
    static constexpr float CHUNK_LENGTH    = 80.0f;
    static constexpr int   VISIBLE_CHUNKS  = 4;

    WorldManager() = default;

    void reset();
    void update(float dt, float scrollZ, float gameSpeed);

    // Current chunk list (for rendering)
    const std::vector<WorldChunk>& chunks() const { return m_chunks; }

    // Camera Z scroll position
    float scrollZ() const { return m_scrollZ; }

    // Lighting
    const LightingState& lighting() const { return m_lighting; }

    // Road UV offset (for scrolling texture)
    float roadUVOffset() const { return m_roadUVOffset; }

    // Ground Z range visible
    float groundNear() const;
    float groundFar()  const;

    // Neon city section active
    bool isNeonSection() const { return m_neonTimer > 0; }
    float neonIntensity() const { return clampf(m_neonTimer / 3.0f, 0.0f, 1.0f); }

private:
    std::vector<WorldChunk> m_chunks;
    float  m_scrollZ       = 0;
    float  m_nextChunkZ    = 0;
    float  m_roadUVOffset  = 0;
    float  m_gameTime      = 0;
    float  m_neonTimer     = 0;
    int    m_chunkIndex    = 0;
    LightingState m_lighting;

    void   spawnChunk(float zStart);
    void   cullChunks();
    WorldChunk generateChunk(float zStart, int index);
    void   addBuildings(WorldChunk& chunk, int index);
    void   addStreetDecos(WorldChunk& chunk);
};
