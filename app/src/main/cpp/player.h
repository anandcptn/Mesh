#pragma once
#include "math_utils.h"
#include "mesh.h"
#include <vector>
#include <array>

// ─────────────────────────────────────────────────────────────────────────────
//  Player state machine
// ─────────────────────────────────────────────────────────────────────────────
enum class PlayerState {
    IDLE,       // before game starts, standing
    RUNNING,    // normal running
    JUMPING,    // in the air
    ROLLING,    // crouching/sliding
    STUMBLE,    // just hit something, brief stagger
    DEAD,       // game over fall
    REVIVE,     // revive animation
};

// Power-up flags
struct PowerUps {
    float magnetTimer    = 0;   // seconds remaining
    float shieldTimer    = 0;
    float multiplierTimer= 0;
    float boostTimer     = 0;

    bool  magnet()     const { return magnetTimer     > 0; }
    bool  shield()     const { return shieldTimer     > 0; }
    bool  multiplier() const { return multiplierTimer > 0; }
    bool  boost()      const { return boostTimer      > 0; }
    int   scoreMulti() const { return multiplierTimer > 0 ? 2 : 1; }

    void update(float dt) {
        magnetTimer     = maxf(0, magnetTimer     - dt);
        shieldTimer     = maxf(0, shieldTimer     - dt);
        multiplierTimer = maxf(0, multiplierTimer - dt);
        boostTimer      = maxf(0, boostTimer      - dt);
    }

    static constexpr float DEFAULT_DURATION = 8.0f;
    void activateMagnet()     { magnetTimer     = DEFAULT_DURATION; }
    void activateShield()     { shieldTimer     = DEFAULT_DURATION; }
    void activateMultiplier() { multiplierTimer = DEFAULT_DURATION; }
    void activateBoost()      { boostTimer      = DEFAULT_DURATION; }
};

// ─────────────────────────────────────────────────────────────────────────────
//  Bone / body-part pose
// ─────────────────────────────────────────────────────────────────────────────
struct BodyPose {
    Transform torso;
    Transform head;
    Transform upperArmL, lowerArmL;
    Transform upperArmR, lowerArmR;
    Transform upperLegL, lowerLegL, footL;
    Transform upperLegR, lowerLegR, footR;
    Transform backpack;
};

// ─────────────────────────────────────────────────────────────────────────────
//  Player
// ─────────────────────────────────────────────────────────────────────────────
class Player {
public:
    // Game constants
    static constexpr int   NUM_LANES     = 3;
    static constexpr float LANE_WIDTH    = 3.0f;
    static constexpr float LANE_CENTER[] = {-LANE_WIDTH, 0.0f, LANE_WIDTH};
    static constexpr float GROUND_Y      = 0.0f;
    static constexpr float JUMP_HEIGHT   = 4.2f;
    static constexpr float JUMP_DURATION = 0.7f;
    static constexpr float ROLL_DURATION = 0.65f;
    static constexpr float LANE_SPEED    = 12.0f;   // X units/sec for lane switch
    static constexpr float STUMBLE_DURATION = 0.8f;
    static constexpr float REVIVE_DURATION  = 1.5f;
    static constexpr int   MAX_LIVES        = 3;

    Player();

    void reset();
    void update(float dt, float gameSpeed);

    // Input commands
    void doSwipeLeft();
    void doSwipeRight();
    void doSwipeUp();       // jump
    void doSwipeDown();     // roll

    // Getters
    PlayerState  state()     const { return m_state; }
    Vec3         position()  const { return m_pos; }
    AABB         hitbox()    const;
    AABB         rollHitbox()const;
    int          lane()      const { return m_laneTarget; }
    float        jumpT()     const { return m_jumpT; }
    bool         isOnGround()const { return m_state==PlayerState::RUNNING ||
                                            m_state==PlayerState::IDLE; }
    bool         isRolling() const { return m_state==PlayerState::ROLLING; }
    bool         isDead()    const { return m_state==PlayerState::DEAD; }
    bool         isAlive()   const { return m_state!=PlayerState::DEAD; }
    int          lives()     const { return m_lives; }
    bool         wasHit()    const { return m_hitFlag; }
    void         clearHitFlag()   { m_hitFlag = false; }
    float        stumbleT()  const { return m_stumbleTimer / STUMBLE_DURATION; }

    PowerUps&    powerUps()        { return m_powerUps; }
    const PowerUps& powerUps() const{ return m_powerUps; }

    // Hit (called by obstacle manager)
    void hit();
    void kill();
    void revive();

    // Coin magnet pull
    Vec3 magnetCenter() const { return m_pos + Vec3{0,0.8f,0}; }
    float magnetRadius() const { return m_powerUps.magnet() ? 6.0f : 0.0f; }

    // Rendering: current animated pose
    const BodyPose& pose() const { return m_pose; }

    // Lean angle (for camera follow lean)
    float leanAngle() const { return m_leanAngle; }

    // Speed lines active when boosting
    bool  speedLinesActive() const { return m_powerUps.boost() || m_animTime < 0.5f; }

    // World Z position of player (constant, camera moves instead)
    static constexpr float WORLD_Z = -5.0f;

private:
    PlayerState  m_state     = PlayerState::IDLE;
    int          m_laneCurrent = 1;
    int          m_laneTarget  = 1;
    float        m_posX      = 0.0f;   // actual X (smooth)
    float        m_posY      = 0.0f;
    Vec3         m_pos       = {};
    float        m_jumpT     = 0.0f;   // 0→1 jump progress
    float        m_rollTimer = 0.0f;
    float        m_stumbleTimer = 0.0f;
    float        m_reviveTimer  = 0.0f;
    float        m_animTime  = 0.0f;   // running cycle timer
    float        m_leanAngle = 0.0f;
    int          m_lives     = MAX_LIVES;
    bool         m_hitFlag   = false;
    bool         m_deathRequestPending = false;

    PowerUps     m_powerUps;
    BodyPose     m_pose;

    void updatePosition(float dt, float gameSpeed);
    void updateAnimation(float dt, float gameSpeed);
    void computeRunPose(float cycle);
    void computeJumpPose(float t);
    void computeRollPose(float t);
    void computeDeadPose(float t);
    void computeStumblePose(float t);
    void computeIdlePose(float t);

    void setState(PlayerState s);
};
