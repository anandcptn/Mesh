#pragma once
#include "math_utils.h"
#include "player.h"
#include "world.h"
#include "obstacle.h"
#include "renderer.h"
#include "ui.h"
#include "audio.h"
#include "savedata.h"
#include "input.h"
#include <string>

// ─────────────────────────────────────────────────────────────────────────────
//  Game state machine
// ─────────────────────────────────────────────────────────────────────────────
enum class GameState {
    Loading,
    MainMenu,
    Playing,
    Paused,
    GameOver,
    RevivePrompt,
};

// ─────────────────────────────────────────────────────────────────────────────
//  Run statistics
// ─────────────────────────────────────────────────────────────────────────────
struct RunStats {
    int64_t score       = 0;
    float   distance    = 0;
    int     coins       = 0;
    int     jumps       = 0;
    int     rolls       = 0;
    float   maxSpeed    = 0;
    int     obstHit     = 0;
    bool    isNewHigh   = false;
};

// ─────────────────────────────────────────────────────────────────────────────
//  Game — central singleton
// ─────────────────────────────────────────────────────────────────────────────
class Game {
public:
    static Game& get();

    // Android lifecycle
    bool init(int screenW, int screenH);
    void resize(int screenW, int screenH);
    void update();           // called each frame
    void render();
    void destroy();
    void pause();            // app paused (goes to background)
    void resume();           // app resumed

    // Screen dimensions
    int  screenW() const { return m_screenW; }
    int  screenH() const { return m_screenH; }

    // ── Game flow (called by UI buttons) ────────────────────────────────────
    void startRun();
    void pauseGame();
    void resumeGame();
    void goToMainMenu();
    void revivePlayer();
    bool canRevive() const { return !m_usedRevive; }

    // ── Accessors used by UI ─────────────────────────────────────────────────
    GameState state()     const { return m_state; }
    int64_t   score()     const { return m_stats.score; }
    int64_t   highScore() const { return m_highScore; }
    float     distance()  const { return m_stats.distance; }
    int       coins()     const { return m_stats.coins; }
    float     gameSpeed() const { return m_gameSpeed; }
    const RunStats& runStats() const { return m_stats; }

private:
    Game() = default;

    GameState      m_state        = GameState::Loading;
    int            m_screenW      = 0, m_screenH = 0;
    int64_t        m_highScore    = 0;
    bool           m_usedRevive   = false;

    // Core systems
    Player         m_player;
    WorldManager   m_world;
    ObstacleManager m_obstacles;
    SaveData       m_saveData;

    // Timing
    int64_t        m_lastFrameNs  = 0;
    float          m_dt           = 0.016f;
    float          m_time         = 0;

    // Run state
    float          m_scrollZ      = 0;
    float          m_gameSpeed    = 8.0f;    // units/sec, ramps up
    float          m_difficulty   = 0.0f;   // 0→1 over time
    RunStats       m_stats;
    int            m_comboCoins   = 0;
    float          m_comboTimer   = 0;
    int            m_combo        = 0;
    bool           m_gameStarted  = false;

    // Swipe detection
    float          m_touchDownX   = 0, m_touchDownY = 0;
    int64_t        m_touchDownMs  = 0;
    bool           m_touching     = false;
    int            m_touchId      = -1;
    static constexpr float  SWIPE_THRESHOLD = 60.0f;
    static constexpr int    SWIPE_MAX_MS    = 500;

    // Screen-flash for hit feedback
    float          m_hitFlash     = 0;
    float          m_neonFlash    = 0;

    // Particle emitter IDs for continuous effects
    int            m_trailEmitter = -1;
    int            m_boostEmitter = -1;

    // Update sub-systems
    void updatePlaying(float dt);
    void processGestures(float dt);
    void updateScore(float dt);
    void checkCollisions();
    void checkCoinMagnet();
    void updateCombo(bool gotCoin);
    void updateCameraShake();
    void spawnEffects();
    void onCoinCollected(const Vec3& pos);
    void onPowerUpCollected(const Pickup& p);
    void onPlayerHit();
    void onPlayerDied();
    void finalizeRun();

    float calcDifficulty() const;
    float calcSpeed() const;

    int64_t nowMs() const;
};
