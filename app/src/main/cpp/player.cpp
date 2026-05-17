#include "player.h"
#include "audio.h"
#include "particle.h"
#include "gl_utils.h"
#include <cmath>

Player::Player() { reset(); }

void Player::reset() {
    m_state        = PlayerState::IDLE;
    m_laneCurrent  = 1;
    m_laneTarget   = 1;
    m_posX         = LANE_CENTER[1];
    m_posY         = GROUND_Y;
    m_pos          = {m_posX, m_posY, WORLD_Z};
    m_jumpT        = 0;
    m_rollTimer    = 0;
    m_stumbleTimer = 0;
    m_reviveTimer  = 0;
    m_animTime     = 0;
    m_leanAngle    = 0;
    m_lives        = MAX_LIVES;
    m_hitFlag      = false;
    m_deathRequestPending = false;
    m_powerUps     = {};
    computeIdlePose(0);
}

void Player::setState(PlayerState s) {
    m_state = s;
}

void Player::doSwipeLeft() {
    if (m_state == PlayerState::DEAD) return;
    if (m_laneTarget > 0) {
        m_laneTarget--;
        AudioManager::get().playSound(SoundID::LaneSwitch, 0.7f);
    }
}

void Player::doSwipeRight() {
    if (m_state == PlayerState::DEAD) return;
    if (m_laneTarget < NUM_LANES - 1) {
        m_laneTarget++;
        AudioManager::get().playSound(SoundID::LaneSwitch, 0.7f);
    }
}

void Player::doSwipeUp() {
    if (m_state == PlayerState::DEAD) return;
    if (m_state == PlayerState::RUNNING || m_state == PlayerState::IDLE) {
        setState(PlayerState::JUMPING);
        m_jumpT = 0;
        AudioManager::get().playSound(SoundID::Jump, 0.9f);
        ParticleSystem::get().emitDustCloud(m_pos);
    }
}

void Player::doSwipeDown() {
    if (m_state == PlayerState::DEAD) return;
    if (m_state == PlayerState::JUMPING) {
        // Fast fall
        m_jumpT = 0.7f;
    } else if (m_state == PlayerState::RUNNING || m_state == PlayerState::IDLE) {
        setState(PlayerState::ROLLING);
        m_rollTimer = 0;
        AudioManager::get().playSound(SoundID::Roll, 0.8f);
        ParticleSystem::get().emitDustCloud(m_pos);
    }
}

void Player::hit() {
    if (m_powerUps.shield()) {
        // Shield absorbs the hit
        m_powerUps.shieldTimer = 0;
        AudioManager::get().playSound(SoundID::Shield, 1.0f);
        ParticleSystem::get().emitExplosion(m_pos + Vec3{0,0.8f,0});
        return;
    }
    if (m_state == PlayerState::DEAD || m_state == PlayerState::STUMBLE) return;
    m_lives--;
    m_hitFlag = true;
    if (m_lives <= 0) {
        kill();
    } else {
        setState(PlayerState::STUMBLE);
        m_stumbleTimer = 0;
        AudioManager::get().playSound(SoundID::Hit, 1.0f);
        ParticleSystem::get().emitSparks(m_pos + Vec3{0,0.8f,0}, Vec3{0,1,-1}, 15);
    }
}

void Player::kill() {
    setState(PlayerState::DEAD);
    AudioManager::get().playSound(SoundID::GameOver, 0.9f);
    ParticleSystem::get().emitExplosion(m_pos + Vec3{0,0.8f,0});
}

void Player::revive() {
    m_lives = 1;
    setState(PlayerState::REVIVE);
    m_reviveTimer = 0;
    m_jumpT = 0;
    m_posY  = 5.0f;  // drop from above
}

void Player::update(float dt, float gameSpeed) {
    m_powerUps.update(dt);
    updatePosition(dt, gameSpeed);
    updateAnimation(dt, gameSpeed);
}

void Player::updatePosition(float dt, float gameSpeed) {
    // Smooth lane X transition
    float targetX = LANE_CENTER[m_laneTarget];
    float dx      = targetX - m_posX;
    float speed   = LANE_SPEED + gameSpeed * 0.3f;
    if (fabsf(dx) > 0.01f) {
        float move  = speed * dt;
        m_posX     += clampf(dx, -move, move);
        m_leanAngle = clampf(dx * -0.15f, -0.3f, 0.3f);
    } else {
        m_posX     = targetX;
        m_leanAngle = lerp(m_leanAngle, 0.0f, 5.0f * dt);
    }

    // State logic
    switch (m_state) {
    case PlayerState::IDLE:
        m_posY = GROUND_Y;
        break;

    case PlayerState::RUNNING:
        m_posY = GROUND_Y;
        // Spawn dust when boosting
        if (m_powerUps.boost()) {
            // handled by game
        }
        break;

    case PlayerState::JUMPING: {
        m_jumpT += dt / JUMP_DURATION;
        if (m_jumpT >= 1.0f) {
            m_jumpT = 0;
            setState(PlayerState::RUNNING);
            m_posY = GROUND_Y;
            ParticleSystem::get().emitDustCloud(m_pos);
        } else {
            // Parabolic arc y = 4h*t*(1-t)
            m_posY = GROUND_Y + 4.0f * JUMP_HEIGHT * m_jumpT * (1.0f - m_jumpT);
        }
        break;
    }

    case PlayerState::ROLLING:
        m_posY = GROUND_Y;
        m_rollTimer += dt;
        if (m_rollTimer >= ROLL_DURATION) {
            setState(PlayerState::RUNNING);
        }
        break;

    case PlayerState::STUMBLE:
        m_posY = GROUND_Y;
        m_stumbleTimer += dt;
        if (m_stumbleTimer >= STUMBLE_DURATION) {
            setState(PlayerState::RUNNING);
        }
        break;

    case PlayerState::DEAD:
        // Fall down and forward
        m_posY = maxf(m_posY - 6.0f * dt, -2.0f);
        break;

    case PlayerState::REVIVE:
        m_reviveTimer += dt;
        if (m_reviveTimer < REVIVE_DURATION) {
            float t = m_reviveTimer / REVIVE_DURATION;
            m_posY = lerp(5.0f, GROUND_Y, Ease::outBounce(t));
        } else {
            m_posY = GROUND_Y;
            setState(PlayerState::RUNNING);
        }
        break;
    }

    m_pos = {m_posX, m_posY, WORLD_Z};
}

void Player::updateAnimation(float dt, float gameSpeed) {
    m_animTime += dt * (1.0f + gameSpeed * 0.08f);

    switch (m_state) {
    case PlayerState::IDLE:
        computeIdlePose(m_animTime);
        break;
    case PlayerState::RUNNING:
    case PlayerState::STUMBLE:
        computeRunPose(m_animTime);
        break;
    case PlayerState::JUMPING:
        computeJumpPose(m_jumpT);
        break;
    case PlayerState::ROLLING:
        computeRollPose(m_rollTimer / ROLL_DURATION);
        break;
    case PlayerState::DEAD:
        computeDeadPose(m_stumbleTimer);
        break;
    case PlayerState::REVIVE:
        computeRunPose(m_animTime * 2);
        break;
    }
}

// Helper: make a transform for a body part
static Transform boneT(const Vec3& pos, const Vec3& axis = {1,0,0}, float angle = 0) {
    Transform t;
    t.position = pos;
    if (fabsf(angle) > 0.001f)
        t.rotation = Quat::FromAxisAngle(axis, angle);
    return t;
}

void Player::computeIdlePose(float t) {
    float bob = sinf(t * 1.5f) * 0.03f;
    m_pose.torso   = boneT({0, bob, 0});
    m_pose.head    = boneT({0, 0, 0}, {0,1,0}, sinf(t*0.4f)*0.05f);
    m_pose.backpack= boneT({0, bob, 0});
    float armSwing = sinf(t * 1.5f) * 0.08f;
    m_pose.upperArmL = boneT({-0.22f, 0.7f+bob, 0}, {1,0,0},  armSwing + 0.2f);
    m_pose.upperArmR = boneT({ 0.22f, 0.7f+bob, 0}, {1,0,0}, -armSwing + 0.2f);
    m_pose.lowerArmL = boneT({0,-0.25f,0}, {1,0,0}, 0.3f);
    m_pose.lowerArmR = boneT({0,-0.25f,0}, {1,0,0}, 0.3f);
    m_pose.upperLegL = boneT({-0.12f,-0.54f+bob,0}, {1,0,0}, 0.0f);
    m_pose.upperLegR = boneT({ 0.12f,-0.54f+bob,0}, {1,0,0}, 0.0f);
    m_pose.lowerLegL = boneT({0,-0.28f,0}, {1,0,0}, 0.05f);
    m_pose.lowerLegR = boneT({0,-0.28f,0}, {1,0,0}, 0.05f);
    m_pose.footL     = boneT({0,-0.27f,0});
    m_pose.footR     = boneT({0,-0.27f,0});
}

void Player::computeRunPose(float cycle) {
    float phase = fmodf(cycle * 5.0f, TWO_PI);
    float legSwing  = sinf(phase) * 0.7f;
    float armSwing  = sinf(phase + PI) * 0.6f;
    float bob       = fabsf(sinf(phase * 2)) * 0.06f;
    float lean      = -0.12f;  // forward lean

    m_pose.torso    = boneT({0, bob, 0}, {1,0,0}, lean);
    m_pose.head     = boneT({0, 0, 0}, {1,0,0}, -lean*0.4f);
    m_pose.backpack = m_pose.torso;

    m_pose.upperArmL = boneT({-0.22f, 0.7f, 0}, {1,0,0},  armSwing - 0.1f);
    m_pose.upperArmR = boneT({ 0.22f, 0.7f, 0}, {1,0,0}, -armSwing - 0.1f);
    m_pose.lowerArmL = boneT({0,-0.22f,0}, {1,0,0}, maxf(0, armSwing) * 0.5f + 0.2f);
    m_pose.lowerArmR = boneT({0,-0.22f,0}, {1,0,0}, maxf(0,-armSwing) * 0.5f + 0.2f);

    m_pose.upperLegL = boneT({-0.1f,-0.54f,0}, {1,0,0},  legSwing);
    m_pose.upperLegR = boneT({ 0.1f,-0.54f,0}, {1,0,0}, -legSwing);
    m_pose.lowerLegL = boneT({0,-0.26f,0}, {1,0,0}, maxf(0,-legSwing)*0.5f + 0.05f);
    m_pose.lowerLegR = boneT({0,-0.26f,0}, {1,0,0}, maxf(0, legSwing)*0.5f + 0.05f);
    m_pose.footL     = boneT({0,-0.26f,0}, {1,0,0}, legSwing > 0 ? 0.15f : -0.05f);
    m_pose.footR     = boneT({0,-0.26f,0}, {1,0,0}, legSwing < 0 ? 0.15f : -0.05f);

    // Add lean effect from lane switching
    m_pose.torso.rotation = m_pose.torso.rotation * Quat::FromAxisAngle({0,0,1}, m_leanAngle);
}

void Player::computeJumpPose(float t) {
    // Arms spread out, legs slightly bent
    float spread = sinf(t * PI) * 0.5f;
    m_pose.torso = boneT({0, 0, 0}, {1,0,0}, -0.15f + spread * 0.1f);
    m_pose.head  = boneT({0,0,0});
    m_pose.backpack = m_pose.torso;

    m_pose.upperArmL = boneT({-0.22f,0.7f,0},{0,0,1}, spread + 0.4f);
    m_pose.upperArmR = boneT({ 0.22f,0.7f,0},{0,0,1},-spread - 0.4f);
    m_pose.lowerArmL = boneT({0,-0.22f,0},{1,0,0}, 0.4f);
    m_pose.lowerArmR = boneT({0,-0.22f,0},{1,0,0}, 0.4f);

    float legBend = t < 0.5f ? t * 0.8f : (1.0f-t) * 0.8f;
    m_pose.upperLegL = boneT({-0.1f,-0.54f,0},{1,0,0}, legBend);
    m_pose.upperLegR = boneT({ 0.1f,-0.54f,0},{1,0,0}, legBend);
    m_pose.lowerLegL = boneT({0,-0.26f,0},{1,0,0},-legBend * 1.2f);
    m_pose.lowerLegR = boneT({0,-0.26f,0},{1,0,0},-legBend * 1.2f);
    m_pose.footL     = boneT({0,-0.26f,0});
    m_pose.footR     = boneT({0,-0.26f,0});
}

void Player::computeRollPose(float t) {
    float curl = sinf(t * PI) * 0.6f;
    m_pose.torso = boneT({0,-0.3f,0},{1,0,0}, HALF_PI * 0.5f + curl);
    m_pose.head  = boneT({0,0,0},{1,0,0},-curl*0.5f);
    m_pose.backpack = m_pose.torso;

    // Tuck arms
    m_pose.upperArmL = boneT({-0.15f,0.4f,0.1f},{1,0,0}, 1.2f);
    m_pose.upperArmR = boneT({ 0.15f,0.4f,0.1f},{1,0,0}, 1.2f);
    m_pose.lowerArmL = boneT({0,-0.15f,0},{1,0,0}, 0.8f);
    m_pose.lowerArmR = boneT({0,-0.15f,0},{1,0,0}, 0.8f);

    // Tuck legs
    m_pose.upperLegL = boneT({-0.12f,-0.3f,0.1f},{1,0,0}, 1.5f);
    m_pose.upperLegR = boneT({ 0.12f,-0.3f,0.1f},{1,0,0}, 1.5f);
    m_pose.lowerLegL = boneT({0,-0.15f,0},{1,0,0},-1.0f);
    m_pose.lowerLegR = boneT({0,-0.15f,0},{1,0,0},-1.0f);
    m_pose.footL     = boneT({0,-0.15f,0});
    m_pose.footR     = boneT({0,-0.15f,0});
}

void Player::computeDeadPose(float t) {
    float fall = clampf(t * 3.0f, 0.0f, 1.0f);
    m_pose.torso = boneT({0,0,0},{1,0,0}, HALF_PI * fall);
    m_pose.head  = boneT({0,0,0},{1,0,0}, 0.3f);
    m_pose.backpack = m_pose.torso;

    m_pose.upperArmL = boneT({-0.22f,0.5f,0},{0,0,1}, 0.8f + fall);
    m_pose.upperArmR = boneT({ 0.22f,0.5f,0},{0,0,1},-0.8f - fall);
    m_pose.lowerArmL = boneT({0,-0.22f,0},{1,0,0}, 0.5f);
    m_pose.lowerArmR = boneT({0,-0.22f,0},{1,0,0}, 0.5f);

    m_pose.upperLegL = boneT({-0.1f,-0.54f,0},{1,0,0},-0.3f*fall);
    m_pose.upperLegR = boneT({ 0.1f,-0.54f,0},{1,0,0}, 0.3f*fall);
    m_pose.lowerLegL = boneT({0,-0.26f,0},{1,0,0}, 0.4f);
    m_pose.lowerLegR = boneT({0,-0.26f,0},{1,0,0}, 0.4f);
    m_pose.footL     = boneT({0,-0.26f,0});
    m_pose.footR     = boneT({0,-0.26f,0});
}

void Player::computeStumblePose(float t) {
    float shake = sinf(t * 30.0f) * (1.0f - t) * 0.25f;
    m_pose.torso = boneT({shake * 0.2f, 0, 0}, {0,0,1}, shake);
    m_pose.head  = boneT({0,0,0},{0,0,1},-shake*0.5f);
    m_pose.backpack = m_pose.torso;

    m_pose.upperArmL = boneT({-0.22f,0.7f,0},{1,0,0}, 0.3f+shake);
    m_pose.upperArmR = boneT({ 0.22f,0.7f,0},{1,0,0}, 0.3f-shake);
    m_pose.lowerArmL = boneT({0,-0.22f,0},{1,0,0},0.3f);
    m_pose.lowerArmR = boneT({0,-0.22f,0},{1,0,0},0.3f);
    m_pose.upperLegL = boneT({-0.1f,-0.54f,0},{1,0,0}, shake*0.5f);
    m_pose.upperLegR = boneT({ 0.1f,-0.54f,0},{1,0,0},-shake*0.5f);
    m_pose.lowerLegL = boneT({0,-0.26f,0});
    m_pose.lowerLegR = boneT({0,-0.26f,0});
    m_pose.footL     = boneT({0,-0.26f,0});
    m_pose.footR     = boneT({0,-0.26f,0});
}

AABB Player::hitbox() const {
    // Standing hitbox
    return AABB{m_pos + Vec3{-0.28f,0.05f,-0.2f}, m_pos + Vec3{0.28f,1.6f,0.2f}};
}

AABB Player::rollHitbox() const {
    // Rolling = crouched hitbox
    return AABB{m_pos + Vec3{-0.3f,0.02f,-0.3f}, m_pos + Vec3{0.3f,0.65f,0.3f}};
}
