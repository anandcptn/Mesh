#pragma once
#include "math_utils.h"
#include "mesh.h"
#include <vector>
#include <functional>

// ─────────────────────────────────────────────────────────────────────────────
//  Obstacle types
// ─────────────────────────────────────────────────────────────────────────────
enum class ObstacleType {
    TrainFull,      // blocks all 3 lanes
    TrainLeft,      // blocks left 2 lanes
    TrainRight,     // blocks right 2 lanes
    BarrierLow,     // low (jump over or roll under)
    BarrierHigh,    // high (must roll)
    Bollard,        // single-lane bollard (jump or switch)
    Crate,          // single-lane crate (jump or switch)
    Cone,           // single decoration (non-damaging, cosmetic)
    Gap,            // missing ground (jump over)
};

// ─────────────────────────────────────────────────────────────────────────────
//  Pickup types
// ─────────────────────────────────────────────────────────────────────────────
enum class PickupType {
    Coin,
    PowerupMagnet,
    PowerupShield,
    PowerupMultiplier,
    PowerupBoost,
};

// ─────────────────────────────────────────────────────────────────────────────
//  Single obstacle / pickup instance
// ─────────────────────────────────────────────────────────────────────────────
struct Obstacle {
    ObstacleType  type;
    Vec3          pos;
    float         yaw     = 0;
    AABB          hitbox;
    AABB          jumpPassHitbox;  // hitbox only for non-rolling (BarrierLow)
    bool          alive   = true;
    bool          jumpable= false; // can be jumped over
    bool          rollable= false; // can be rolled under
    float         animT   = 0;    // animation time
    float         scale   = 1.0f;
    int           lane    = -1;   // -1 = multi-lane
};

struct Pickup {
    PickupType    type;
    Vec3          pos;
    bool          alive   = true;
    float         animT   = 0;
    float         glowT   = 0;
    int           lane    = 1;
    int           coinValue = 1;  // for coins
};

// ─────────────────────────────────────────────────────────────────────────────
//  Spawn pattern
// ─────────────────────────────────────────────────────────────────────────────
struct SpawnPattern {
    ObstacleType  type;
    int           lanes[3];   // bitmask per-lane (1=blocked)
    float         zOffset;    // relative Z within a group
};

// ─────────────────────────────────────────────────────────────────────────────
//  ObstacleManager — spawns, updates, and culls obstacles/pickups
// ─────────────────────────────────────────────────────────────────────────────
class ObstacleManager {
public:
    static constexpr float LANE_CENTER[] = {-3.0f, 0.0f, 3.0f};
    static constexpr float SPAWN_DIST    = -80.0f;  // ahead of camera
    static constexpr float CULL_DIST     = 15.0f;   // behind camera
    static constexpr float MIN_OBSTACLE_GAP = 12.0f;
    static constexpr float COIN_COLLECT_RADIUS = 0.85f;
    static constexpr float MAGNET_COIN_SPEED   = 12.0f;

    ObstacleManager() = default;

    void reset();
    void update(float dt, float scrollZ, float gameSpeed, float difficulty);

    // Collision queries (called by game)
    bool checkObstacleHit(const AABB& standBox, const AABB& rollBox, bool rolling) const;
    Pickup* checkCoinCollect(const Vec3& pos, float radius);
    Pickup* checkPowerUpCollect(const Vec3& pos, float radius);

    // Magnet: pull nearby coins toward player
    void magnetPull(const Vec3& center, float radius, float speed, float dt);

    const std::vector<Obstacle>& obstacles() const { return m_obstacles; }
    const std::vector<Pickup>&   pickups()   const { return m_pickups;   }

    int  totalCoinsCollected() const { return m_coinsCollected; }

private:
    std::vector<Obstacle> m_obstacles;
    std::vector<Pickup>   m_pickups;
    float  m_nextSpawnZ   = 0;
    float  m_nextCoinZ    = 0;
    float  m_lastSpawnZ   = 0;
    int    m_coinsCollected = 0;
    int    m_spawnCount   = 0;

    void   spawnGroup(float z, float difficulty);
    void   spawnCoinPath(float z, int pattern, float difficulty);
    void   spawnPowerUp(float z);
    void   cullOld(float scrollZ);

    Obstacle makeObstacle(ObstacleType t, float x, float z, float scale = 1.0f);
    Pickup   makePickup  (PickupType t,   float x, float z);
    void     buildHitbox (Obstacle& o);
};
