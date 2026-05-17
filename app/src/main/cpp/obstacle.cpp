#include "obstacle.h"
#include "gl_utils.h"
#include "particle.h"
#include <cstring>
#include <cmath>
#include <cstdlib>
#include <algorithm>

void ObstacleManager::reset() {
    m_obstacles.clear();
    m_pickups.clear();
    m_nextSpawnZ   = -30.0f;
    m_nextCoinZ    = -20.0f;
    m_lastSpawnZ   = 0.0f;
    m_coinsCollected = 0;
    m_spawnCount   = 0;
}

Obstacle ObstacleManager::makeObstacle(ObstacleType t, float x, float z, float scale) {
    Obstacle o;
    o.type  = t;
    o.pos   = {x, 0, z};
    o.scale = scale;
    o.alive = true;
    buildHitbox(o);
    return o;
}

Pickup ObstacleManager::makePickup(PickupType t, float x, float z) {
    Pickup p;
    p.type  = t;
    p.pos   = {x, (t == PickupType::Coin) ? 0.5f : 1.0f, z};
    p.alive = true;
    p.coinValue = 1;
    return p;
}

void ObstacleManager::buildHitbox(Obstacle& o) {
    switch (o.type) {
    case ObstacleType::TrainFull:
        o.hitbox      = AABB(o.pos, 4.5f, 2.0f, 3.5f);
        o.jumpable    = false;
        o.rollable    = false;
        break;
    case ObstacleType::TrainLeft:
        o.hitbox      = AABB(o.pos + Vec3{-1.5f,0,0}, 3.0f, 2.0f, 3.5f);
        o.jumpable    = false;
        o.rollable    = false;
        break;
    case ObstacleType::TrainRight:
        o.hitbox      = AABB(o.pos + Vec3{1.5f,0,0}, 3.0f, 2.0f, 3.5f);
        o.jumpable    = false;
        o.rollable    = false;
        break;
    case ObstacleType::BarrierLow:
        o.hitbox      = AABB(o.pos, 0.8f, 0.4f, 0.3f);
        o.jumpPassHitbox = AABB({o.pos.x-0.8f,0.4f,o.pos.z-0.3f}, {o.pos.x+0.8f,2.0f,o.pos.z+0.3f});
        o.jumpable    = true;
        o.rollable    = false;
        break;
    case ObstacleType::BarrierHigh:
        o.hitbox      = AABB(o.pos, 0.8f, 0.8f, 0.3f);
        o.jumpable    = false;
        o.rollable    = true;
        break;
    case ObstacleType::Bollard:
        o.hitbox      = AABB(o.pos, 0.2f, 1.0f, 0.2f);
        o.jumpable    = true;
        o.rollable    = false;
        break;
    case ObstacleType::Crate:
        o.hitbox      = AABB(o.pos, 0.5f, 0.6f, 0.5f);
        o.jumpable    = true;
        o.rollable    = false;
        break;
    case ObstacleType::Cone:
        o.hitbox      = AABB(o.pos, 0.18f, 0.8f, 0.18f);
        o.jumpable    = true;
        o.rollable    = true;
        break;
    case ObstacleType::Gap:
        o.hitbox      = AABB(o.pos, 1.5f, 0.1f, 3.0f);
        o.hitbox.min.y = -5.0f; o.hitbox.max.y = -0.1f; // ground level gap
        o.jumpable    = true;
        o.rollable    = false;
        break;
    }
}

void ObstacleManager::spawnGroup(float z, float difficulty) {
    // difficulty 0→1 as game progresses
    int pattern = rand() % 12;

    switch (pattern) {
    case 0:
        // Single bollard, random lane
        m_obstacles.push_back(makeObstacle(ObstacleType::Bollard,
                                           LANE_CENTER[rand()%3], z));
        break;
    case 1:
        // Two bollards, skip one lane
    {
        int skip = rand()%3;
        for (int i=0;i<3;i++) if(i!=skip)
            m_obstacles.push_back(makeObstacle(ObstacleType::Bollard,LANE_CENTER[i],z));
        break;
    }
    case 2:
        // Low barrier in one lane
        m_obstacles.push_back(makeObstacle(ObstacleType::BarrierLow,
                                           LANE_CENTER[rand()%3], z));
        break;
    case 3:
        // High barrier centre (duck)
        m_obstacles.push_back(makeObstacle(ObstacleType::BarrierHigh, 0, z));
        break;
    case 4:
        // Crate in lane, with coin reward nearby
        m_obstacles.push_back(makeObstacle(ObstacleType::Crate, LANE_CENTER[rand()%3], z));
        m_pickups.push_back(makePickup(PickupType::Coin, 0, z - 5));
        break;
    case 5:
        // Train on left 2 lanes — run right
        if (difficulty > 0.3f)
            m_obstacles.push_back(makeObstacle(ObstacleType::TrainLeft, -1.5f, z));
        else
            m_obstacles.push_back(makeObstacle(ObstacleType::Bollard, LANE_CENTER[0], z));
        break;
    case 6:
        // Train on right 2 lanes — run left
        if (difficulty > 0.3f)
            m_obstacles.push_back(makeObstacle(ObstacleType::TrainRight, 1.5f, z));
        else
            m_obstacles.push_back(makeObstacle(ObstacleType::Bollard, LANE_CENTER[2], z));
        break;
    case 7:
        // Alternating low+high barriers
        m_obstacles.push_back(makeObstacle(ObstacleType::BarrierLow,  LANE_CENTER[0], z));
        m_obstacles.push_back(makeObstacle(ObstacleType::BarrierHigh, LANE_CENTER[1], z));
        m_obstacles.push_back(makeObstacle(ObstacleType::BarrierLow,  LANE_CENTER[2], z));
        break;
    case 8:
        // Cones decorating sides
        m_obstacles.push_back(makeObstacle(ObstacleType::Cone, LANE_CENTER[0]-0.5f, z));
        m_obstacles.push_back(makeObstacle(ObstacleType::Cone, LANE_CENTER[2]+0.5f, z));
        break;
    case 9:
        // Gap in centre lane — only at medium+ difficulty
        if (difficulty > 0.5f) {
            m_obstacles.push_back(makeObstacle(ObstacleType::Gap, LANE_CENTER[1], z));
        } else {
            m_obstacles.push_back(makeObstacle(ObstacleType::Crate, LANE_CENTER[1], z));
        }
        break;
    case 10:
        // Two crates side by side
        m_obstacles.push_back(makeObstacle(ObstacleType::Crate, LANE_CENTER[0], z));
        m_obstacles.push_back(makeObstacle(ObstacleType::Crate, LANE_CENTER[2], z));
        break;
    case 11:
        // Full train if high difficulty
        if (difficulty > 0.7f)
            m_obstacles.push_back(makeObstacle(ObstacleType::TrainFull, 0, z));
        else
            m_obstacles.push_back(makeObstacle(ObstacleType::BarrierHigh, LANE_CENTER[rand()%3], z));
        break;
    }
    m_spawnCount++;
}

void ObstacleManager::spawnCoinPath(float z, int pattern, float difficulty) {
    float xPositions[3] = {LANE_CENTER[0], LANE_CENTER[1], LANE_CENTER[2]};
    int   coinCount     = 6 + (int)(difficulty * 8);

    switch (pattern % 6) {
    case 0: // Straight line in one lane
    {
        int lane = rand()%3;
        for (int i=0;i<coinCount;i++) {
            m_pickups.push_back(makePickup(PickupType::Coin, xPositions[lane], z - i*2.5f));
        }
        break;
    }
    case 1: // Arc over all lanes
        for (int i=0;i<coinCount;i++) {
            float t  = (float)i/(coinCount-1);
            float x  = -3.0f + t * 6.0f;
            float yBonus = sinf(t*PI)*1.5f;
            Pickup p = makePickup(PickupType::Coin, x, z - i*2.0f);
            p.pos.y += yBonus;
            m_pickups.push_back(p);
        }
        break;
    case 2: // Zigzag L/R
        for (int i=0;i<coinCount;i++) {
            int lane = i%2==0 ? 0 : 2;
            m_pickups.push_back(makePickup(PickupType::Coin, xPositions[lane], z - i*3.0f));
        }
        break;
    case 3: // All 3 lanes parallel
        for (int i=0;i<4;i++) for (int lane=0;lane<3;lane++) {
            m_pickups.push_back(makePickup(PickupType::Coin, xPositions[lane], z - i*3.5f));
        }
        break;
    case 4: // Jump arc (above ground)
        for (int i=0;i<8;i++) {
            float t = (float)i/7;
            float yOff = sinf(t*PI) * 2.5f + 0.5f;
            Pickup p = makePickup(PickupType::Coin, 0, z - i*2.5f);
            p.pos.y = yOff;
            m_pickups.push_back(p);
        }
        break;
    case 5: // Spiral
        for (int i=0;i<coinCount;i++) {
            float angle = (float)i/coinCount * TWO_PI;
            float r     = 2.0f;
            Pickup p = makePickup(PickupType::Coin, cosf(angle)*r, z - i*2.0f);
            p.pos.y += sinf(angle)*0.8f + 0.5f;
            m_pickups.push_back(p);
        }
        break;
    }
}

void ObstacleManager::spawnPowerUp(float z) {
    PickupType types[] = {PickupType::PowerupMagnet, PickupType::PowerupShield,
                          PickupType::PowerupMultiplier, PickupType::PowerupBoost};
    int t  = rand() % 4;
    int lane = rand() % 3;
    m_pickups.push_back(makePickup(types[t], LANE_CENTER[lane], z));
}

void ObstacleManager::update(float dt, float scrollZ, float gameSpeed, float difficulty) {
    // Animate existing
    for (auto& o : m_obstacles) { o.animT += dt; }
    for (auto& p : m_pickups)   { p.animT += dt; p.glowT += dt * 2; }

    // Spawn rate increases with difficulty
    float baseGap   = 18.0f - difficulty * 8.0f;
    float minGap    = 10.0f;
    float spawnGap  = maxf(minGap, baseGap);

    // Spawn obstacles
    while (m_nextSpawnZ > scrollZ + SPAWN_DIST) {
        spawnGroup(m_nextSpawnZ, difficulty);

        // Occasionally add power-up near obstacles
        if (m_spawnCount % 7 == 0) {
            spawnPowerUp(m_nextSpawnZ - 8.0f);
        }
        m_nextSpawnZ -= spawnGap;
    }

    // Spawn coins continuously
    while (m_nextCoinZ > scrollZ + SPAWN_DIST + 5) {
        int pattern = (m_coinsCollected / 10 + rand() % 3) % 6;
        spawnCoinPath(m_nextCoinZ, pattern, difficulty);
        m_nextCoinZ -= 20.0f + difficulty * 5.0f;
    }

    // Cull old
    cullOld(scrollZ);
}

void ObstacleManager::cullOld(float scrollZ) {
    float cull = scrollZ + CULL_DIST;
    m_obstacles.erase(
        std::remove_if(m_obstacles.begin(), m_obstacles.end(),
            [cull](const Obstacle& o){ return !o.alive || o.pos.z > cull; }),
        m_obstacles.end());
    m_pickups.erase(
        std::remove_if(m_pickups.begin(), m_pickups.end(),
            [cull](const Pickup& p){ return !p.alive || p.pos.z > cull; }),
        m_pickups.end());
}

bool ObstacleManager::checkObstacleHit(const AABB& standBox, const AABB& rollBox,
                                        bool rolling) const {
    const AABB& box = rolling ? rollBox : standBox;
    for (auto& o : m_obstacles) {
        if (!o.alive) continue;
        if (o.type == ObstacleType::Cone) continue; // cosmetic only
        if (rolling && o.rollable) continue;
        if (!rolling && o.jumpable) {
            // Only check the lower part for non-rolling player
            if (!box.intersects(o.hitbox)) continue;
            // If jumpable and low, player can jump over
            continue; // jumpable obstacles handled by jump state
        }
        if (box.intersects(o.hitbox)) return true;
    }
    return false;
}

Pickup* ObstacleManager::checkCoinCollect(const Vec3& pos, float radius) {
    for (auto& p : m_pickups) {
        if (!p.alive || p.type != PickupType::Coin) continue;
        float d = (p.pos - pos).length();
        if (d < radius + COIN_COLLECT_RADIUS) {
            p.alive = false;
            m_coinsCollected++;
            return &p;
        }
    }
    return nullptr;
}

Pickup* ObstacleManager::checkPowerUpCollect(const Vec3& pos, float radius) {
    for (auto& p : m_pickups) {
        if (!p.alive || p.type == PickupType::Coin) continue;
        float d = (p.pos - pos).length();
        if (d < radius + 1.0f) {
            p.alive = false;
            return &p;
        }
    }
    return nullptr;
}

void ObstacleManager::magnetPull(const Vec3& center, float radius, float speed, float dt) {
    for (auto& p : m_pickups) {
        if (!p.alive || p.type != PickupType::Coin) continue;
        Vec3 diff = center - p.pos;
        float d   = diff.length();
        if (d < radius) {
            float pullStrength = (1.0f - d/radius) * speed;
            p.pos = p.pos + diff.normalized() * pullStrength * dt;
        }
    }
}
