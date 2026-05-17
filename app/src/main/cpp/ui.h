#pragma once
#include "math_utils.h"
#include "font.h"
#include "gl_utils.h"
#include <string>
#include <vector>
#include <functional>

// ─────────────────────────────────────────────────────────────────────────────
//  Primitive quad renderer for UI panels / buttons
// ─────────────────────────────────────────────────────────────────────────────
class UIRenderer {
public:
    static UIRenderer& get();

    bool init(int screenW, int screenH);
    void destroy();
    void resize(int screenW, int screenH);

    // Draw filled rect with optional round corners (simple approximation)
    void drawRect(float x, float y, float w, float h, const Vec4& color,
                  float alpha = 1.0f);

    // Draw rect with horizontal gradient
    void drawRectGrad(float x, float y, float w, float h,
                      const Vec4& colorL, const Vec4& colorR, float alpha = 1.0f);

    // Draw textured quad
    void drawTexture(float x, float y, float w, float h,
                     const Texture2D& tex, const Vec4& tint = {1,1,1,1},
                     float alpha = 1.0f);

    // Draw ring / progress arc (0..1)
    void drawArc(float cx, float cy, float radius, float thickness,
                 float fillFrac, const Vec4& color, const Vec4& bgColor);

    // Batch flush
    void flush();

    // Screen dimensions
    int screenW() const { return m_screenW; }
    int screenH() const { return m_screenH; }

    FontRenderer& font() { return m_font; }

private:
    UIRenderer() = default;

    struct UIVertex { float x,y,u,v,r,g,b,a; };

    int      m_screenW = 0, m_screenH = 0;
    Mat4     m_ortho;
    GLuint   m_vao = 0, m_vbo = 0;
    std::vector<UIVertex> m_batch;
    FontRenderer m_font;

    void pushQuad(float x, float y, float w, float h,
                  float u0,float v0,float u1,float v1,
                  const Vec4& c0, const Vec4& c1,
                  const Vec4& c2, const Vec4& c3);
    void pushSolidQuad(float x, float y, float w, float h, const Vec4& col);
};

// ─────────────────────────────────────────────────────────────────────────────
//  Touch / pointer event
// ─────────────────────────────────────────────────────────────────────────────
struct TouchEvent {
    float x, y;
    enum Type { DOWN, MOVE, UP } type;
    int   id = 0;
};

// ─────────────────────────────────────────────────────────────────────────────
//  UI element base
// ─────────────────────────────────────────────────────────────────────────────
struct UIElement {
    float x, y, w, h;
    bool  visible = true;
    float alpha   = 1.0f;

    bool contains(float px, float py) const {
        return px >= x && px <= x+w && py >= y && py <= y+h;
    }
};

// ─────────────────────────────────────────────────────────────────────────────
//  Button
// ─────────────────────────────────────────────────────────────────────────────
struct UIButton : UIElement {
    std::string label;
    Vec4        color       = {0.25f, 0.55f, 0.95f, 1.0f};
    Vec4        pressColor  = {0.15f, 0.35f, 0.75f, 1.0f};
    Vec4        labelColor  = {1,1,1,1};
    float       labelSize   = 42.0f;
    bool        pressed     = false;
    float       pressTimer  = 0.0f;
    std::function<void()> onClick;

    void update(float dt);
    void draw();
    bool onTouch(const TouchEvent& e);
};

// ─────────────────────────────────────────────────────────────────────────────
//  Label
// ─────────────────────────────────────────────────────────────────────────────
struct UILabel : UIElement {
    std::string text;
    Vec4        color  = {1,1,1,1};
    float       size   = 36.0f;
    TextAlign   align  = TextAlign::Center;

    void draw();
};

// ─────────────────────────────────────────────────────────────────────────────
//  Progress bar
// ─────────────────────────────────────────────────────────────────────────────
struct UIProgressBar : UIElement {
    float       value  = 0.5f;  // 0..1
    Vec4        bgColor = {0.2f,0.2f,0.2f,0.7f};
    Vec4        fgColor = {0.3f,0.85f,0.4f,1.0f};
    float       smooth = 0.0f;  // smoothed display value

    void update(float dt) { smooth = lerp(smooth, value, 8.0f*dt); }
    void draw();
};

// ─────────────────────────────────────────────────────────────────────────────
//  Animation state for screens
// ─────────────────────────────────────────────────────────────────────────────
struct UIAnim {
    float  t       = 0;
    float  duration= 0.35f;
    bool   in      = true;   // true=entering, false=exiting
    bool   done    = false;

    float progress() const { return clampf(t/duration, 0, 1); }
    float easedT()   const { return in ? Ease::outBack(progress())
                                       : 1.0f - Ease::inBack(progress()); }
    void  update(float dt) {
        t += dt;
        if (t >= duration) done = true;
    }
    void  startIn()  { t=0; in=true;  done=false; }
    void  startOut() { t=0; in=false; done=false; }
};

// ─────────────────────────────────────────────────────────────────────────────
//  Screens — forward declarations
// ─────────────────────────────────────────────────────────────────────────────
class Game;  // forward

class UIScreenBase {
public:
    virtual ~UIScreenBase() = default;
    virtual void update(float dt) = 0;
    virtual void draw()           = 0;
    virtual bool onTouch(const TouchEvent& e) = 0;

    UIAnim anim;
    bool   active = true;
};

// ─────────────────────────────────────────────────────────────────────────────
//  Main Menu screen
// ─────────────────────────────────────────────────────────────────────────────
class UIMainMenu : public UIScreenBase {
public:
    UIMainMenu(Game* game);
    void update(float dt) override;
    void draw()           override;
    bool onTouch(const TouchEvent& e) override;

    UIButton btnPlay, btnSettings, btnShop;
    UILabel  lblTitle, lblHighScore;
    float    titleBob = 0;

private:
    Game* m_game;
};

// ─────────────────────────────────────────────────────────────────────────────
//  HUD (in-game)
// ─────────────────────────────────────────────────────────────────────────────
class UIHud : public UIScreenBase {
public:
    UIHud(Game* game);
    void update(float dt) override;
    void draw()           override;
    bool onTouch(const TouchEvent& e) override;

    UIButton btnPause;
    UIProgressBar boostBar;

    void setScore(int64_t s)   { m_score    = s; }
    void setDistance(float d)  { m_distance = d; }
    void setCoins(int c)       { m_coins    = c; }
    void setLives(int l)       { m_lives    = l; }
    void setMultiplier(int m)  { m_multi    = m; }
    void setPowerUpTimes(float mag, float sh, float mul, float bst) {
        m_magnetT=mag; m_shieldT=sh; m_multiT=mul; m_boostT=bst;
    }
    void showMessage(const std::string& msg, float duration = 1.5f);

private:
    Game*   m_game;
    int64_t m_score    = 0;
    float   m_distance = 0;
    int     m_coins    = 0;
    int     m_lives    = 3;
    int     m_multi    = 1;
    float   m_magnetT  = 0, m_shieldT = 0, m_multiT = 0, m_boostT = 0;
    std::string m_msg;
    float   m_msgTimer = 0;
    float   m_scoreDisplayed = 0;

    void drawHearts();
    void drawPowerUpBar(float x, float y, float remaining, float total,
                        const Vec4& color, const std::string& icon);
    void drawScoreDisplay();
};

// ─────────────────────────────────────────────────────────────────────────────
//  Pause screen
// ─────────────────────────────────────────────────────────────────────────────
class UIPause : public UIScreenBase {
public:
    UIPause(Game* game);
    void update(float dt) override;
    void draw()           override;
    bool onTouch(const TouchEvent& e) override;

    UIButton btnResume, btnHome, btnRestart;

private:
    Game* m_game;
};

// ─────────────────────────────────────────────────────────────────────────────
//  Game Over screen
// ─────────────────────────────────────────────────────────────────────────────
class UIGameOver : public UIScreenBase {
public:
    UIGameOver(Game* game);
    void update(float dt) override;
    void draw()           override;
    bool onTouch(const TouchEvent& e) override;

    void setResults(int64_t score, float dist, int coins, bool newHigh);

    UIButton btnRestart, btnHome, btnRevive;

private:
    Game*    m_game;
    int64_t  m_score    = 0;
    float    m_distance = 0;
    int      m_coins    = 0;
    bool     m_newHigh  = false;
    float    m_showT    = 0;
};

// ─────────────────────────────────────────────────────────────────────────────
//  Settings screen
// ─────────────────────────────────────────────────────────────────────────────
class UISettings : public UIScreenBase {
public:
    UISettings(Game* game);
    void update(float dt) override;
    void draw()           override;
    bool onTouch(const TouchEvent& e) override;

    UIButton btnBack;
    UIButton btnMusicToggle, btnSFXToggle, btnGraphicsToggle;

private:
    Game* m_game;
};

// ─────────────────────────────────────────────────────────────────────────────
//  UIManager — owns all screens, routes touch events
// ─────────────────────────────────────────────────────────────────────────────
class UIManager {
public:
    static UIManager& get();

    bool init(int screenW, int screenH, Game* game);
    void destroy();
    void resize(int screenW, int screenH);
    void update(float dt);
    void draw();
    bool onTouch(const TouchEvent& e);

    void showMainMenu();
    void showHUD();
    void showPause();
    void showGameOver(int64_t score, float dist, int coins, bool newHigh);
    void showSettings();

    UIHud&      hud()      { return *m_hud;      }
    UIMainMenu& mainMenu() { return *m_mainMenu;  }
    UIGameOver& gameOver() { return *m_gameOver;  }
    UIPause&    pause()    { return *m_pause;     }

private:
    UIManager() = default;

    Game*          m_game     = nullptr;
    UIMainMenu*    m_mainMenu = nullptr;
    UIHud*         m_hud      = nullptr;
    UIPause*       m_pause    = nullptr;
    UIGameOver*    m_gameOver = nullptr;
    UISettings*    m_settings = nullptr;

    UIScreenBase*  m_active   = nullptr;
    UIScreenBase*  m_overlay  = nullptr;  // pause overlays HUD

    void setActive(UIScreenBase* screen);
};
