#include "game.h"
#include "gl_utils.h"
#include "particle.h"
#include "font.h"
#include <ctime>
#include <cstring>
#include <android/log.h>
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,"StreetDash",__VA_ARGS__)

Game& Game::get() { static Game g; return g; }

int64_t Game::nowMs() const {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

bool Game::init(int screenW, int screenH) {
    m_screenW = screenW; m_screenH = screenH;
    LOGI("Game::init %dx%d", screenW, screenH);

    // GL global state
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    // Init subsystems
    if (!ShaderLibrary::get().init())      { LOGI("Shaders failed");    return false; }
    if (!TextureCache::get().init())       { LOGI("Textures failed");   return false; }
    if (!GameMeshes::get().init())         { LOGI("Meshes failed");     return false; }
    if (!AudioManager::get().init())       { LOGI("Audio failed (ok)"); }
    if (!ParticleSystem::get().init(4096)) { LOGI("Particles failed"); return false; }
    if (!Renderer::get().init(screenW, screenH)) { LOGI("Renderer failed"); return false; }
    if (!UIManager::get().init(screenW, screenH, this)) { LOGI("UI failed"); return false; }

    // Load save data
    m_saveData.load("/sdcard/streetdash_save.dat");
    m_highScore = m_saveData.highScore;

    // Start background music
    AudioManager::get().playMusic();

    m_state = GameState::MainMenu;
    UIManager::get().showMainMenu();

    m_lastFrameNs = nowMs();
    LOGI("Game::init OK");
    return true;
}

void Game::resize(int w, int h) {
    m_screenW = w; m_screenH = h;
    Renderer::get().resize(w, h);
    UIManager::get().resize(w, h);
    glViewport(0, 0, w, h);
}

void Game::destroy() {
    finalizeRun();
    ParticleSystem::get().clearAll();
    UIManager::get().destroy();
    Renderer::get().destroy();
    AudioManager::get().destroy();
    GameMeshes::get().destroy();
    TextureCache::get().destroy();
    ShaderLibrary::get().destroy();
}

void Game::pause() {
    AudioManager::get().pauseMusic();
    if (m_state == GameState::Playing) {
        m_state = GameState::Paused;
    }
}

void Game::resume() {
    AudioManager::get().resumeMusic();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Game flow
// ─────────────────────────────────────────────────────────────────────────────
void Game::startRun() {
    LOGI("startRun");
    m_player.reset();
    m_world.reset();
    m_obstacles.reset();
    ParticleSystem::get().clearAll();

    m_scrollZ     = 0;
    m_gameSpeed   = 8.0f;
    m_difficulty  = 0.0f;
    m_time        = 0;
    m_stats       = {};
    m_comboCoins  = 0;
    m_comboTimer  = 0;
    m_combo       = 0;
    m_hitFlash    = 0;
    m_neonFlash   = 0;
    m_usedRevive  = false;
    m_gameStarted = true;
    m_trailEmitter= -1;
    m_boostEmitter= -1;

    m_state = GameState::Playing;
    UIManager::get().showHUD();

    // Start running immediately
    m_player.setState(PlayerState::RUNNING);

    LOGI("startRun complete");
}

void Game::pauseGame() {
    if (m_state != GameState::Playing) return;
    m_state = GameState::Paused;
    UIManager::get().showPause();
    AudioManager::get().pauseMusic();
}

void Game::resumeGame() {
    if (m_state != GameState::Paused) return;
    m_state = GameState::Playing;
    UIManager::get().showHUD();
    AudioManager::get().resumeMusic();
}

void Game::goToMainMenu() {
    finalizeRun();
    m_state = GameState::MainMenu;
    UIManager::get().showMainMenu();
}

void Game::revivePlayer() {
    if (!canRevive() || m_state != GameState::GameOver) return;
    m_usedRevive = true;
    m_state      = GameState::Playing;
    UIManager::get().showHUD();
    m_player.revive();
    // Clear nearby obstacles
    // (player is back in the game with 1 life)
}

// ─────────────────────────────────────────────────────────────────────────────
//  Main update
// ─────────────────────────────────────────────────────────────────────────────
void Game::update() {
    int64_t now    = nowMs();
    float   dtMs   = (float)(now - m_lastFrameNs);
    m_lastFrameNs  = now;
    m_dt           = clampf(dtMs / 1000.0f, 0.001f, 0.05f);  // 20fps min cap

    switch (m_state) {
    case GameState::Playing:
        updatePlaying(m_dt);
        break;
    case GameState::MainMenu:
    case GameState::Paused:
    case GameState::GameOver:
    case GameState::RevivePrompt:
        // Just tick UI
        break;
    default: break;
    }

    UIManager::get().update(m_dt);
}

void Game::render() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (m_state == GameState::Playing ||
        m_state == GameState::Paused  ||
        m_state == GameState::GameOver) {
        Renderer::get().render(m_dt, m_player, m_world, m_obstacles);
    }

    // Hit flash overlay
    if (m_hitFlash > 0) {
        auto& ui = UIRenderer::get();
        ui.drawRect(0, 0, (float)m_screenW, (float)m_screenH,
                    {1.0f, 0.1f, 0.1f, m_hitFlash * 0.45f});
        ui.flush();
        m_hitFlash = maxf(0.0f, m_hitFlash - m_dt * 3.5f);
    }
    // Neon flash
    if (m_neonFlash > 0) {
        auto& ui = UIRenderer::get();
        float hue = fmodf(m_time * 120.0f, 360.0f);
        Vec4 c = Color::fromHSV(hue, 0.8f, 1.0f);
        c.w = m_neonFlash * 0.15f;
        ui.drawRect(0, 0, (float)m_screenW, (float)m_screenH, c);
        ui.flush();
        m_neonFlash = maxf(0.0f, m_neonFlash - m_dt * 2.0f);
    }

    UIManager::get().draw();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Playing update
// ─────────────────────────────────────────────────────────────────────────────
void Game::updatePlaying(float dt) {
    m_time += dt;

    // Speed ramp: 8→22 over ~180 seconds
    m_gameSpeed  = calcSpeed();
    m_difficulty = calcDifficulty();

    // Scroll world
    float scrollSpeed = m_gameSpeed * (m_player.powerUps().boost() ? 1.5f : 1.0f);
    m_scrollZ    -= scrollSpeed * dt;
    m_stats.distance += scrollSpeed * dt;
    if (m_gameSpeed > m_stats.maxSpeed) m_stats.maxSpeed = m_gameSpeed;

    // Update sub-systems
    m_player.update(dt, m_gameSpeed);
    m_world.update(dt, m_scrollZ, m_gameSpeed);
    m_obstacles.update(dt, m_scrollZ, m_gameSpeed, m_difficulty);
    ParticleSystem::get().update(dt);

    // Coin magnet
    checkCoinMagnet();

    // Collision detection
    if (m_player.isAlive() && m_player.state() != PlayerState::STUMBLE) {
        checkCollisions();
    }

    // Update score
    updateScore(dt);

    // Effects
    spawnEffects();
    updateCameraShake();

    // Gesture input
    processGestures(dt);

    // Combo timer
    if (m_comboTimer > 0) {
        m_comboTimer -= dt;
        if (m_comboTimer <= 0) m_combo = 0;
    }

    // Dead player → game over
    if (m_player.isDead()) {
        static float deathDelay = 0;
        deathDelay += dt;
        if (deathDelay > 1.8f) {
            deathDelay = 0;
            onPlayerDied();
        }
    }

    // Update HUD
    auto& hud = UIManager::get().hud();
    hud.setScore(m_stats.score);
    hud.setDistance(m_stats.distance);
    hud.setCoins(m_stats.coins);
    hud.setLives(m_player.lives());
    hud.setMultiplier(m_player.powerUps().scoreMulti());
    hud.setPowerUpTimes(
        m_player.powerUps().magnetTimer,
        m_player.powerUps().shieldTimer,
        m_player.powerUps().multiplierTimer,
        m_player.powerUps().boostTimer);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Score update
// ─────────────────────────────────────────────────────────────────────────────
void Game::updateScore(float dt) {
    // Distance score: 1 point per meter
    int64_t distPts = (int64_t)(m_stats.distance);
    int multi       = m_player.powerUps().scoreMulti();
    m_stats.score   = distPts * multi + (int64_t)m_stats.coins * 10 * multi;
}

float Game::calcSpeed() const {
    // 8 → 22 over 180 seconds, asymptotic
    float t = m_time / 180.0f;
    return 8.0f + 14.0f * (1.0f - expf(-t * 3.0f));
}

float Game::calcDifficulty() const {
    return clampf(m_time / 120.0f, 0.0f, 1.0f);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Collision
// ─────────────────────────────────────────────────────────────────────────────
void Game::checkCollisions() {
    AABB standBox = m_player.hitbox();
    AABB rollBox  = m_player.rollHitbox();
    bool rolling  = m_player.isRolling();

    if (m_obstacles.checkObstacleHit(standBox, rollBox, rolling)) {
        m_player.hit();
        onPlayerHit();
    }

    // Coin collection
    Vec3 pPos   = m_player.position() + Vec3{0, 0.8f, 0};
    float coinR = 0.9f + (m_player.powerUps().magnet() ? 5.0f : 0.0f);

    while (Pickup* p = m_obstacles.checkCoinCollect(pPos, coinR)) {
        onCoinCollected(p->pos);
    }

    // Power-up collection
    while (Pickup* p = m_obstacles.checkPowerUpCollect(pPos, 0)) {
        onPowerUpCollected(*p);
    }
}

void Game::checkCoinMagnet() {
    if (!m_player.powerUps().magnet()) return;
    Vec3 center = m_player.magnetCenter();
    float radius= m_player.magnetRadius();
    m_obstacles.magnetPull(center, radius, ObstacleManager::MAGNET_COIN_SPEED, m_dt);
}

void Game::onCoinCollected(const Vec3& pos) {
    m_stats.coins++;
    m_stats.score += 10 * m_player.powerUps().scoreMulti();
    updateCombo(true);
    ParticleSystem::get().emitCoinCollect(pos, 8);
    AudioManager::get().playSound(SoundID::Coin, 0.6f + randf()*0.3f);

    // Show combo text
    if (m_combo >= 5) {
        std::string msg = "COMBO x" + std::to_string(m_combo) + "!";
        UIManager::get().hud().showMessage(msg, 0.8f);
    }
}

void Game::onPowerUpCollected(const Pickup& p) {
    ParticleSystem::get().emitPowerUpGlow(p.pos, {0.5f,0.8f,1.0f,1});
    AudioManager::get().playSound(SoundID::PowerUp, 0.9f);

    switch (p.type) {
    case PickupType::PowerupMagnet:
        m_player.powerUps().activateMagnet();
        UIManager::get().hud().showMessage("MAGNET!", 1.5f);
        break;
    case PickupType::PowerupShield:
        m_player.powerUps().activateShield();
        UIManager::get().hud().showMessage("SHIELD!", 1.5f);
        break;
    case PickupType::PowerupMultiplier:
        m_player.powerUps().activateMultiplier();
        UIManager::get().hud().showMessage("2x SCORE!", 1.5f);
        break;
    case PickupType::PowerupBoost:
        m_player.powerUps().activateBoost();
        UIManager::get().hud().showMessage("SPEED BOOST!", 1.5f);
        AudioManager::get().playSound(SoundID::Boost, 1.0f);
        m_neonFlash = 1.0f;
        break;
    default: break;
    }
}

void Game::onPlayerHit() {
    m_hitFlash = 1.0f;
    m_stats.obstHit++;
    m_combo = 0; m_comboTimer = 0;
    Renderer::get().camera().shake(0.5f, m_dt);
}

void Game::onPlayerDied() {
    finalizeRun();
    m_state = GameState::GameOver;
    UIManager::get().showGameOver(m_stats.score, m_stats.distance,
                                  m_stats.coins, m_stats.isNewHigh);
}

void Game::updateCombo(bool gotCoin) {
    if (gotCoin) {
        m_combo++;
        m_comboTimer = 2.0f;
        // Bonus score for combos
        if (m_combo >= 10) m_stats.score += 50;
        else if (m_combo >= 5) m_stats.score += 20;
    }
}

void Game::spawnEffects() {
    Vec3 pPos = m_player.position();

    // Speed lines when boost active
    if (m_player.powerUps().boost()) {
        static float boostEffectTimer = 0;
        boostEffectTimer += m_dt;
        if (boostEffectTimer > 0.15f) {
            boostEffectTimer = 0;
            ParticleSystem::get().emitSpeedLines(pPos);
        }
    }

    // Dust trail when running
    if (m_player.state() == PlayerState::RUNNING) {
        static float dustTimer = 0;
        dustTimer += m_dt;
        if (dustTimer > 0.12f) {
            dustTimer = 0;
            Vec3 footPos = pPos + Vec3{0, 0.05f, 0.2f};
            ParticleSystem::get().emitTrail(footPos,
                m_player.powerUps().boost() ?
                Vec4{1.0f, 0.5f, 0.1f, 0.7f} :
                Vec4{0.8f, 0.8f, 0.7f, 0.35f});
        }
    }

    // Shield glow ring
    if (m_player.powerUps().shield()) {
        static float shTimer = 0;
        shTimer += m_dt;
        if (shTimer > 0.4f) {
            shTimer = 0;
            ParticleSystem::get().emitPowerUpGlow(pPos+Vec3{0,0.8f,0},
                                                   {0.2f,0.9f,0.4f,0.8f});
        }
    }

    // Neon section confetti
    if (m_world.isNeonSection()) {
        static float neonTimer = 0;
        neonTimer += m_dt;
        if (neonTimer > 2.5f) {
            neonTimer = 0;
            Vec3 confPos = pPos + Vec3{(randf()-0.5f)*6, 3.0f, -5};
            ParticleSystem::get().emitConfetti(confPos, 20);
            m_neonFlash = 0.4f;
        }
    }
}

void Game::updateCameraShake() {
    if (m_player.wasHit()) {
        m_player.clearHitFlag();
        Renderer::get().camera().shake(0.8f, m_dt);
    }
}

void Game::finalizeRun() {
    if (!m_gameStarted) return;
    m_gameStarted = false;
    ParticleSystem::get().clearAll();

    // Check high score
    if (m_stats.score > m_highScore) {
        m_highScore            = m_stats.score;
        m_stats.isNewHigh      = true;
        m_saveData.highScore   = m_highScore;
        m_saveData.totalCoins += m_stats.coins;
        m_saveData.save("/sdcard/streetdash_save.dat");
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Gesture processing (swipe detection from raw touch events)
// ─────────────────────────────────────────────────────────────────────────────
void Game::processGestures(float dt) {
    auto& input = InputManager::get();
    auto events = input.drainEvents();

    for (auto& ev : events) {
        TouchEvent uiEv;
        uiEv.x = ev.x; uiEv.y = ev.y; uiEv.id = ev.id;
        uiEv.type = (ev.phase == TouchPhase::Down)   ? TouchEvent::DOWN :
                    (ev.phase == TouchPhase::Up)      ? TouchEvent::UP   :
                                                        TouchEvent::MOVE;

        // Let UI handle it first (pause button etc.)
        if (UIManager::get().onTouch(uiEv)) continue;

        // Swipe gesture for player control
        if (ev.phase == TouchPhase::Down && !m_touching) {
            m_touching     = true;
            m_touchId      = ev.id;
            m_touchDownX   = ev.x;
            m_touchDownY   = ev.y;
            m_touchDownMs  = nowMs();
        }
        else if (ev.phase == TouchPhase::Up && ev.id == m_touchId) {
            m_touching = false;
            float dx  = ev.x - m_touchDownX;
            float dy  = ev.y - m_touchDownY;
            int64_t elapsed = nowMs() - m_touchDownMs;

            if (elapsed < SWIPE_MAX_MS) {
                float adx = fabsf(dx), ady = fabsf(dy);
                if (adx > SWIPE_THRESHOLD && adx > ady * 1.2f) {
                    if (dx > 0) m_player.doSwipeRight();
                    else        m_player.doSwipeLeft();
                } else if (ady > SWIPE_THRESHOLD && ady > adx * 1.2f) {
                    if (dy < 0) m_player.doSwipeUp();     // swipe up = jump
                    else        m_player.doSwipeDown();   // swipe down = roll
                } else if (adx < 20 && ady < 20 && elapsed < 200) {
                    // Tap = jump
                    m_player.doSwipeUp();
                }
            }
        }
    }
}
