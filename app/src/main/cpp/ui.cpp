#include "ui.h"
#include "shader.h"
#include "texture.h"
#include "game.h"
#include "audio.h"
#include <cstdio>
#include <cstring>
#include <cmath>

// ─────────────────────────────────────────────────────────────────────────────
//  UIRenderer
// ─────────────────────────────────────────────────────────────────────────────
UIRenderer& UIRenderer::get() { static UIRenderer r; return r; }

bool UIRenderer::init(int w, int h) {
    m_screenW = w; m_screenH = h;
    m_ortho   = Mat4::Ortho(0, (float)w, 0, (float)h, -1, 1);

    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(UIVertex)*6*4096, nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,sizeof(UIVertex),(void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,sizeof(UIVertex),(void*)(2*sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2,4,GL_FLOAT,GL_FALSE,sizeof(UIVertex),(void*)(4*sizeof(float)));
    glBindVertexArray(0);

    m_font.init();
    m_font.setOrtho(m_ortho);
    return true;
}

void UIRenderer::destroy() {
    m_font.destroy();
    if (m_vao) glDeleteVertexArrays(1, &m_vao);
    if (m_vbo) glDeleteBuffers(1, &m_vbo);
    m_vao = m_vbo = 0;
}

void UIRenderer::resize(int w, int h) {
    m_screenW = w; m_screenH = h;
    m_ortho   = Mat4::Ortho(0,(float)w,0,(float)h,-1,1);
    m_font.setOrtho(m_ortho);
}

void UIRenderer::pushQuad(float x, float y, float w, float h,
                           float u0,float v0,float u1,float v1,
                           const Vec4& c0,const Vec4& c1,
                           const Vec4& c2,const Vec4& c3) {
    UIVertex verts[6];
    verts[0]={x,  y,  u0,v0, c0.x,c0.y,c0.z,c0.w};
    verts[1]={x+w,y,  u1,v0, c1.x,c1.y,c1.z,c1.w};
    verts[2]={x+w,y+h,u1,v1, c2.x,c2.y,c2.z,c2.w};
    verts[3]={x,  y,  u0,v0, c0.x,c0.y,c0.z,c0.w};
    verts[4]={x+w,y+h,u1,v1, c2.x,c2.y,c2.z,c2.w};
    verts[5]={x,  y+h,u0,v1, c3.x,c3.y,c3.z,c3.w};
    for (auto& v : verts) m_batch.push_back(v);
}

void UIRenderer::pushSolidQuad(float x,float y,float w,float h,const Vec4& c) {
    pushQuad(x,y,w,h, 0,0,1,1, c,c,c,c);
}

void UIRenderer::drawRect(float x,float y,float w,float h,const Vec4& color,float alpha) {
    Vec4 c = {color.x,color.y,color.z,color.w*alpha};
    pushSolidQuad(x,y,w,h,c);
}

void UIRenderer::drawRectGrad(float x,float y,float w,float h,
                               const Vec4& cL,const Vec4& cR,float alpha) {
    Vec4 l={cL.x,cL.y,cL.z,cL.w*alpha};
    Vec4 r={cR.x,cR.y,cR.z,cR.w*alpha};
    pushQuad(x,y,w,h, 0,0,1,1, l,r,r,l);
}

void UIRenderer::drawTexture(float x,float y,float w,float h,
                              const Texture2D& tex,const Vec4& tint,float alpha) {
    flush();  // flush pending before switching texture
    Vec4 c = {tint.x,tint.y,tint.z,tint.w*alpha};
    pushSolidQuad(x,y,w,h,c);
    flush();
}

void UIRenderer::drawArc(float cx,float cy,float radius,float thickness,
                          float fillFrac,const Vec4& color,const Vec4& bgColor) {
    // Drawn as a set of thin rects approximating an arc — for HUD rings
    const int SEGS = 40;
    float r0 = radius - thickness * 0.5f;
    float r1 = radius + thickness * 0.5f;
    for (int i = 0; i < SEGS; i++) {
        float t0 = (float)i     / SEGS;
        float t1 = (float)(i+1) / SEGS;
        float a0 = t0 * TWO_PI - HALF_PI;
        float a1 = t1 * TWO_PI - HALF_PI;
        Vec4 col = (t0 < fillFrac) ? color : bgColor;
        // Tiny quad approximation (centre point + small rect)
        float mx = cx + cosf((a0+a1)*0.5f) * radius;
        float my = cy + sinf((a0+a1)*0.5f) * radius;
        float sz = radius * TWO_PI / SEGS * 1.1f;
        pushSolidQuad(mx - sz*0.5f, my - sz*0.5f, sz, sz, col);
    }
}

void UIRenderer::flush() {
    if (m_batch.empty()) return;

    auto& sh = ShaderLibrary::get().ui();
    sh.use();
    sh.setMat4("uOrtho",  m_ortho);
    sh.setInt("uTex",     0);
    sh.setBool("uUseTex", false);
    TextureCache::get().concrete().bind(0);

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    size_t maxVerts = 4096 * 6;
    size_t drawn    = 0;
    while (drawn < m_batch.size()) {
        size_t chunk = std::min(m_batch.size()-drawn, maxVerts);
        glBufferSubData(GL_ARRAY_BUFFER, 0, chunk*sizeof(UIVertex), &m_batch[drawn]);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)chunk);
        drawn += chunk;
    }
    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    m_batch.clear();
}

// ─────────────────────────────────────────────────────────────────────────────
//  UIButton
// ─────────────────────────────────────────────────────────────────────────────
void UIButton::update(float dt) {
    if (pressTimer > 0) pressTimer -= dt;
}

void UIButton::draw() {
    if (!visible) return;
    auto& ui  = UIRenderer::get();
    auto& fnt = ui.font();

    float pressScale = (pressTimer > 0) ? (1.0f - pressTimer * 0.3f) : 1.0f;
    float pw = w * pressScale, ph = h * pressScale;
    float px = x + (w - pw) * 0.5f,  py = y + (h - ph) * 0.5f;

    Vec4 bg = (pressTimer > 0) ? pressColor : color;
    bg.w   *= alpha;

    // Shadow
    ui.drawRect(px + 3, py - 3, pw, ph, {0,0,0,0.4f*alpha});
    // Button face
    ui.drawRect(px, py, pw, ph, bg, alpha);
    // Highlight top
    ui.drawRect(px, py+ph-4, pw, 4, {1,1,1,0.15f*alpha});
    ui.flush();

    fnt.beginBatch();
    fnt.drawText(label, px+pw*0.5f, py+ph*0.5f - labelSize*0.45f,
                 labelSize, {labelColor.x,labelColor.y,labelColor.z,labelColor.w*alpha},
                 TextAlign::Center, 0.03f);
    fnt.endBatch();
}

bool UIButton::onTouch(const TouchEvent& e) {
    if (!visible || alpha < 0.05f) return false;
    if (e.type == TouchEvent::DOWN && contains(e.x, e.y)) {
        pressTimer = 0.15f;
        pressed    = true;
        AudioManager::get().playSound(SoundID::MenuClick, 0.8f);
        return true;
    }
    if (e.type == TouchEvent::UP && pressed && contains(e.x, e.y)) {
        pressed = false;
        if (onClick) onClick();
        return true;
    }
    if (e.type == TouchEvent::UP) pressed = false;
    return false;
}

// ─────────────────────────────────────────────────────────────────────────────
//  UILabel
// ─────────────────────────────────────────────────────────────────────────────
void UILabel::draw() {
    if (!visible) return;
    auto& fnt = UIRenderer::get().font();
    fnt.beginBatch();
    Vec4 c = {color.x,color.y,color.z,color.w*alpha};
    fnt.drawText(text, x+w*0.5f, y, size, c, align, 0.02f);
    fnt.endBatch();
}

// ─────────────────────────────────────────────────────────────────────────────
//  UIProgressBar
// ─────────────────────────────────────────────────────────────────────────────
void UIProgressBar::draw() {
    if (!visible) return;
    auto& ui = UIRenderer::get();
    ui.drawRect(x, y, w, h, bgColor, alpha);
    if (smooth > 0.01f)
        ui.drawRect(x, y, w * clampf(smooth,0,1), h, fgColor, alpha);
    ui.flush();
}

// ─────────────────────────────────────────────────────────────────────────────
//  UIMainMenu
// ─────────────────────────────────────────────────────────────────────────────
UIMainMenu::UIMainMenu(Game* game) : m_game(game) {
    float sw = (float)UIRenderer::get().screenW();
    float sh = (float)UIRenderer::get().screenH();
    float cx = sw * 0.5f;

    lblTitle.x     = cx - 300; lblTitle.y = sh*0.72f;
    lblTitle.w     = 600;      lblTitle.h = 120;
    lblTitle.text  = "STREET DASH";
    lblTitle.size  = 90.0f;
    lblTitle.color = {1.0f,0.85f,0.1f,1.0f};
    lblTitle.align = TextAlign::Center;

    lblHighScore.x    = cx-200; lblHighScore.y = sh*0.63f;
    lblHighScore.w    = 400;    lblHighScore.h = 60;
    lblHighScore.text = "HIGH SCORE: 0";
    lblHighScore.size = 38.0f;
    lblHighScore.color= {0.8f,0.9f,1.0f,1.0f};
    lblHighScore.align= TextAlign::Center;

    float bw=420, bh=90, bx=cx-bw*0.5f;
    btnPlay.x=bx; btnPlay.y=sh*0.42f; btnPlay.w=bw; btnPlay.h=bh;
    btnPlay.label="PLAY"; btnPlay.labelSize=52.0f;
    btnPlay.color={0.15f,0.75f,0.25f,1};
    btnPlay.onClick=[this]{ m_game->startRun(); };

    btnSettings.x=bx; btnSettings.y=sh*0.29f; btnSettings.w=bw; btnSettings.h=bh;
    btnSettings.label="SETTINGS"; btnSettings.labelSize=44.0f;
    btnSettings.color={0.3f,0.4f,0.6f,1};
    btnSettings.onClick=[this]{ UIManager::get().showSettings(); };

    btnShop.x=bx; btnShop.y=sh*0.16f; btnShop.w=bw; btnShop.h=bh;
    btnShop.label="SHOP"; btnShop.labelSize=44.0f;
    btnShop.color={0.7f,0.4f,0.1f,1};
    btnShop.onClick=[]{ /* TODO */ };
}

void UIMainMenu::update(float dt) {
    titleBob += dt;
    anim.update(dt);
    float a = anim.easedT();
    btnPlay.alpha=btnSettings.alpha=btnShop.alpha=a;
    lblTitle.alpha=lblHighScore.alpha=a;
    btnPlay.update(dt); btnSettings.update(dt); btnShop.update(dt);

    // Update high score label
    char buf[64];
    snprintf(buf,sizeof(buf),"HIGH SCORE: %lld", (long long)m_game->highScore());
    lblHighScore.text = buf;
}

void UIMainMenu::draw() {
    auto& ui = UIRenderer::get();
    float sw = (float)ui.screenW(), sh = (float)ui.screenH();
    float a  = anim.easedT();

    // Dark overlay background
    ui.drawRect(0,0,sw,sh,{0.02f,0.04f,0.10f,0.88f},a);
    ui.flush();

    // Animated title bob
    float bob = sinf(titleBob * 1.8f) * 6.0f;
    float savedY = lblTitle.y;
    lblTitle.y  += bob;
    lblTitle.draw();
    lblTitle.y   = savedY;

    lblHighScore.draw();
    btnPlay.draw();
    btnSettings.draw();
    btnShop.draw();

    // Version text
    auto& fnt = ui.font();
    fnt.beginBatch();
    fnt.drawText("v1.0", 20, 20, 22, {0.5f,0.5f,0.5f,0.5f*a}, TextAlign::Left, 0.02f);
    fnt.endBatch();
}

bool UIMainMenu::onTouch(const TouchEvent& e) {
    return btnPlay.onTouch(e) || btnSettings.onTouch(e) || btnShop.onTouch(e);
}

// ─────────────────────────────────────────────────────────────────────────────
//  UIHud
// ─────────────────────────────────────────────────────────────────────────────
UIHud::UIHud(Game* game) : m_game(game) {
    float sw = (float)UIRenderer::get().screenW();
    float sh = (float)UIRenderer::get().screenH();

    btnPause.x=sw-100; btnPause.y=sh-100;
    btnPause.w=80; btnPause.h=80;
    btnPause.label="||"; btnPause.labelSize=36.0f;
    btnPause.color={0.2f,0.2f,0.2f,0.7f};
    btnPause.onClick=[this]{ m_game->pauseGame(); };

    boostBar.x=sw*0.2f; boostBar.y=80; boostBar.w=sw*0.6f; boostBar.h=14;
    boostBar.fgColor={1.0f,0.6f,0.1f,1.0f};
    boostBar.visible=false;
}

void UIHud::update(float dt) {
    anim.update(dt);
    btnPause.update(dt);
    boostBar.update(dt);
    // Smooth score display
    m_scoreDisplayed = lerp(m_scoreDisplayed, (float)m_score, 8.0f*dt);
    if (m_msgTimer > 0) m_msgTimer -= dt;
}

void UIHud::showMessage(const std::string& msg, float duration) {
    m_msg      = msg;
    m_msgTimer = duration;
}

void UIHud::drawHearts() {
    auto& ui = UIRenderer::get();
    float sw = (float)ui.screenW();
    float startX = 20.0f;
    float y      = (float)ui.screenH() - 80.0f;
    for (int i = 0; i < Player::MAX_LIVES; i++) {
        bool filled = (i < m_lives);
        Vec4 col = filled ? Vec4{1.0f,0.25f,0.25f,1.0f} : Vec4{0.3f,0.3f,0.3f,0.5f};
        // Draw heart as two circles + diamond (approximate with quad)
        ui.drawRect(startX + i*52, y, 42, 40, col, anim.easedT());
    }
    ui.flush();
}

void UIHud::drawPowerUpBar(float x, float y, float remaining, float total,
                            const Vec4& color, const std::string& icon) {
    if (remaining <= 0) return;
    auto& ui = UIRenderer::get();
    float frac = remaining / total;
    // Background
    ui.drawRect(x, y, 180, 22, {0.1f,0.1f,0.1f,0.7f}, 1.0f);
    // Fill
    Vec4 c = color; c.w = 0.9f;
    ui.drawRect(x, y, 180.0f * frac, 22, c, 1.0f);
    ui.flush();
    // Label
    auto& fnt = ui.font();
    fnt.beginBatch();
    fnt.drawText(icon + " " + std::to_string((int)remaining) + "s",
                 x + 90, y + 2, 20, {1,1,1,0.95f}, TextAlign::Center, 0.02f);
    fnt.endBatch();
}

void UIHud::drawScoreDisplay() {
    auto& ui  = UIRenderer::get();
    auto& fnt = ui.font();
    float sw  = (float)ui.screenW();

    // Score background pill
    float pillW = 320, pillH = 70;
    float pillX = (sw - pillW) * 0.5f;
    float pillY = (float)ui.screenH() - pillH - 20;

    ui.drawRect(pillX, pillY, pillW, pillH, {0.0f,0.0f,0.0f,0.55f}, anim.easedT());
    ui.flush();

    char buf[32];
    snprintf(buf, sizeof(buf), "%lld", (long long)m_score);
    fnt.beginBatch();
    fnt.drawText(buf, sw*0.5f, pillY+10, 50, {1.0f,0.95f,0.3f,1.0f},
                 TextAlign::Center, 0.03f);
    fnt.endBatch();

    // Multiplier badge
    if (m_multi > 1) {
        char mbuf[8]; snprintf(mbuf,sizeof(mbuf),"x%d",m_multi);
        fnt.beginBatch();
        fnt.drawText(mbuf, pillX + pillW + 20, pillY+15, 32,
                     {1.0f,0.4f,1.0f,1.0f}, TextAlign::Left, 0.02f);
        fnt.endBatch();
    }
}

void UIHud::draw() {
    auto& ui  = UIRenderer::get();
    auto& fnt = ui.font();
    float sw  = (float)ui.screenW();
    float a   = anim.easedT();

    drawHearts();
    drawScoreDisplay();

    // Coins top-right
    char cbuf[32]; snprintf(cbuf,sizeof(cbuf),"$ %d",m_coins);
    fnt.beginBatch();
    fnt.drawText(cbuf, sw - 20, (float)ui.screenH()-55, 34,
                 {1.0f,0.9f,0.2f,a}, TextAlign::Right, 0.02f);
    fnt.endBatch();

    // Distance
    char dbuf[32]; snprintf(dbuf,sizeof(dbuf),"%.0f m",(double)m_distance);
    fnt.beginBatch();
    fnt.drawText(dbuf, 20, (float)ui.screenH()-55, 30,
                 {0.8f,0.9f,1.0f,a*0.9f}, TextAlign::Left, 0.02f);
    fnt.endBatch();

    // Power-up bars
    float barY = (float)ui.screenH() - 170;
    constexpr float DUR = PowerUps::DEFAULT_DURATION;
    drawPowerUpBar(20, barY,     m_magnetT, DUR, {0.3f,0.6f,1.0f,1}, "MAG");
    drawPowerUpBar(20, barY-30,  m_shieldT, DUR, {0.2f,0.9f,0.4f,1}, "SHD");
    drawPowerUpBar(20, barY-60,  m_multiT,  DUR, {1.0f,0.4f,1.0f,1}, "x2");
    drawPowerUpBar(20, barY-90,  m_boostT,  DUR, {1.0f,0.6f,0.1f,1}, "BST");

    btnPause.alpha = a;
    btnPause.draw();

    // Mid-screen message
    if (m_msgTimer > 0) {
        float msgAlpha = clampf(m_msgTimer / 0.5f, 0, 1);
        fnt.beginBatch();
        fnt.drawText(m_msg, sw*0.5f, (float)ui.screenH()*0.6f, 56,
                     {1,1,0.3f,msgAlpha}, TextAlign::Center, 0.03f);
        fnt.endBatch();
    }
}

bool UIHud::onTouch(const TouchEvent& e) {
    return btnPause.onTouch(e);
}

// ─────────────────────────────────────────────────────────────────────────────
//  UIPause
// ─────────────────────────────────────────────────────────────────────────────
UIPause::UIPause(Game* game) : m_game(game) {
    float sw=(float)UIRenderer::get().screenW();
    float sh=(float)UIRenderer::get().screenH();
    float bw=380, bh=86, bx=(sw-bw)*0.5f;

    btnResume.x=bx; btnResume.y=sh*0.55f; btnResume.w=bw; btnResume.h=bh;
    btnResume.label="RESUME"; btnResume.labelSize=46;
    btnResume.color={0.15f,0.7f,0.3f,1};
    btnResume.onClick=[this]{ m_game->resumeGame(); };

    btnRestart.x=bx; btnRestart.y=sh*0.42f; btnRestart.w=bw; btnRestart.h=bh;
    btnRestart.label="RESTART"; btnRestart.labelSize=46;
    btnRestart.color={0.6f,0.3f,0.1f,1};
    btnRestart.onClick=[this]{ m_game->startRun(); };

    btnHome.x=bx; btnHome.y=sh*0.29f; btnHome.w=bw; btnHome.h=bh;
    btnHome.label="MAIN MENU"; btnHome.labelSize=42;
    btnHome.color={0.3f,0.3f,0.5f,1};
    btnHome.onClick=[this]{ m_game->goToMainMenu(); };
}

void UIPause::update(float dt) {
    anim.update(dt);
    float a=anim.easedT();
    btnResume.alpha=btnRestart.alpha=btnHome.alpha=a;
    btnResume.update(dt); btnRestart.update(dt); btnHome.update(dt);
}

void UIPause::draw() {
    auto& ui=UIRenderer::get(); float a=anim.easedT();
    float sw=(float)ui.screenW(), sh=(float)ui.screenH();
    ui.drawRect(0,0,sw,sh,{0,0,0,0.6f},a); ui.flush();
    auto& fnt=ui.font();
    fnt.beginBatch();
    fnt.drawText("PAUSED",sw*0.5f,sh*0.72f,80,{1,1,1,a},TextAlign::Center,0.04f);
    fnt.endBatch();
    btnResume.draw(); btnRestart.draw(); btnHome.draw();
}

bool UIPause::onTouch(const TouchEvent& e) {
    return btnResume.onTouch(e)||btnRestart.onTouch(e)||btnHome.onTouch(e);
}

// ─────────────────────────────────────────────────────────────────────────────
//  UIGameOver
// ─────────────────────────────────────────────────────────────────────────────
UIGameOver::UIGameOver(Game* game) : m_game(game) {
    float sw=(float)UIRenderer::get().screenW();
    float sh=(float)UIRenderer::get().screenH();
    float bw=380, bh=86, bx=(sw-bw)*0.5f;

    btnRestart.x=bx; btnRestart.y=sh*0.32f; btnRestart.w=bw; btnRestart.h=bh;
    btnRestart.label="PLAY AGAIN"; btnRestart.labelSize=44;
    btnRestart.color={0.15f,0.7f,0.3f,1};
    btnRestart.onClick=[this]{ m_game->startRun(); };

    btnRevive.x=bx; btnRevive.y=sh*0.44f; btnRevive.w=bw; btnRevive.h=bh;
    btnRevive.label="REVIVE"; btnRevive.labelSize=44;
    btnRevive.color={0.7f,0.5f,0.1f,1};
    btnRevive.onClick=[this]{ m_game->revivePlayer(); };

    btnHome.x=bx; btnHome.y=sh*0.20f; btnHome.w=bw; btnHome.h=bh;
    btnHome.label="MAIN MENU"; btnHome.labelSize=42;
    btnHome.color={0.3f,0.3f,0.5f,1};
    btnHome.onClick=[this]{ m_game->goToMainMenu(); };
}

void UIGameOver::setResults(int64_t score, float dist, int coins, bool newHigh) {
    m_score=score; m_distance=dist; m_coins=coins; m_newHigh=newHigh; m_showT=0;
}

void UIGameOver::update(float dt) {
    anim.update(dt); m_showT+=dt;
    float a=anim.easedT();
    btnRestart.alpha=btnHome.alpha=a;
    btnRevive.alpha=(m_game->canRevive())?a:0.3f*a;
    btnRestart.update(dt); btnRevive.update(dt); btnHome.update(dt);
}

void UIGameOver::draw() {
    auto& ui=UIRenderer::get(); float a=anim.easedT();
    float sw=(float)ui.screenW(), sh=(float)ui.screenH();
    ui.drawRect(0,0,sw,sh,{0.05f,0.01f,0.01f,0.85f},a); ui.flush();

    auto& fnt=ui.font();
    fnt.beginBatch();
    fnt.drawText("GAME OVER",sw*0.5f,sh*0.76f,86,{1.0f,0.2f,0.1f,a},TextAlign::Center,0.04f);

    if (m_newHigh)
        fnt.drawText("NEW BEST!",sw*0.5f,sh*0.68f,52,{1.0f,0.9f,0.1f,a*sinf(m_showT*4)*0.4f+0.6f},
                     TextAlign::Center,0.03f);

    char buf[64];
    snprintf(buf,sizeof(buf),"Score: %lld",(long long)m_score);
    fnt.drawText(buf, sw*0.5f, sh*0.62f, 44, {1,1,1,a}, TextAlign::Center, 0.02f);
    snprintf(buf,sizeof(buf),"Distance: %.0f m",(double)m_distance);
    fnt.drawText(buf, sw*0.5f, sh*0.56f, 38, {0.8f,0.9f,1,a}, TextAlign::Center, 0.02f);
    snprintf(buf,sizeof(buf),"Coins: %d",m_coins);
    fnt.drawText(buf, sw*0.5f, sh*0.51f, 38, {1.0f,0.9f,0.2f,a}, TextAlign::Center, 0.02f);
    fnt.endBatch();

    btnRevive.draw(); btnRestart.draw(); btnHome.draw();
}

bool UIGameOver::onTouch(const TouchEvent& e) {
    if (m_game->canRevive()) btnRevive.onTouch(e);
    return btnRestart.onTouch(e)||btnHome.onTouch(e);
}

// ─────────────────────────────────────────────────────────────────────────────
//  UISettings
// ─────────────────────────────────────────────────────────────────────────────
UISettings::UISettings(Game* game) : m_game(game) {
    float sw=(float)UIRenderer::get().screenW();
    float sh=(float)UIRenderer::get().screenH();
    float bw=380, bh=80, bx=(sw-bw)*0.5f;

    btnBack.x=20; btnBack.y=sh-100; btnBack.w=140; btnBack.h=70;
    btnBack.label="< BACK"; btnBack.labelSize=36;
    btnBack.color={0.3f,0.3f,0.3f,0.8f};
    btnBack.onClick=[this]{ UIManager::get().showMainMenu(); };

    btnMusicToggle.x=bx; btnMusicToggle.y=sh*0.58f; btnMusicToggle.w=bw; btnMusicToggle.h=bh;
    btnMusicToggle.label="MUSIC: ON"; btnMusicToggle.labelSize=40;
    btnMusicToggle.color={0.2f,0.5f,0.8f,1};
    btnMusicToggle.onClick=[this]{
        bool on = AudioManager::get().toggleMusic();
        btnMusicToggle.label = on ? "MUSIC: ON" : "MUSIC: OFF";
    };

    btnSFXToggle.x=bx; btnSFXToggle.y=sh*0.45f; btnSFXToggle.w=bw; btnSFXToggle.h=bh;
    btnSFXToggle.label="SFX: ON"; btnSFXToggle.labelSize=40;
    btnSFXToggle.color={0.2f,0.5f,0.8f,1};
    btnSFXToggle.onClick=[this]{
        bool on = AudioManager::get().toggleSFX();
        btnSFXToggle.label = on ? "SFX: ON" : "SFX: OFF";
    };
}

void UISettings::update(float dt) {
    anim.update(dt); float a=anim.easedT();
    btnBack.alpha=btnMusicToggle.alpha=btnSFXToggle.alpha=a;
    btnBack.update(dt); btnMusicToggle.update(dt); btnSFXToggle.update(dt);
}

void UISettings::draw() {
    auto& ui=UIRenderer::get(); float a=anim.easedT();
    float sw=(float)ui.screenW(), sh=(float)ui.screenH();
    ui.drawRect(0,0,sw,sh,{0.05f,0.07f,0.12f,0.92f},a); ui.flush();
    auto& fnt=ui.font();
    fnt.beginBatch();
    fnt.drawText("SETTINGS",sw*0.5f,sh*0.76f,72,{1,1,1,a},TextAlign::Center,0.04f);
    fnt.endBatch();
    btnBack.draw(); btnMusicToggle.draw(); btnSFXToggle.draw();
}

bool UISettings::onTouch(const TouchEvent& e) {
    return btnBack.onTouch(e)||btnMusicToggle.onTouch(e)||btnSFXToggle.onTouch(e);
}

// ─────────────────────────────────────────────────────────────────────────────
//  UIManager
// ─────────────────────────────────────────────────────────────────────────────
UIManager& UIManager::get() { static UIManager m; return m; }

bool UIManager::init(int screenW, int screenH, Game* game) {
    m_game = game;
    UIRenderer::get().init(screenW, screenH);
    m_mainMenu = new UIMainMenu(game);
    m_hud      = new UIHud(game);
    m_pause    = new UIPause(game);
    m_gameOver = new UIGameOver(game);
    m_settings = new UISettings(game);
    showMainMenu();
    return true;
}

void UIManager::destroy() {
    UIRenderer::get().destroy();
    delete m_mainMenu; m_mainMenu=nullptr;
    delete m_hud;      m_hud=nullptr;
    delete m_pause;    m_pause=nullptr;
    delete m_gameOver; m_gameOver=nullptr;
    delete m_settings; m_settings=nullptr;
}

void UIManager::resize(int w, int h) {
    UIRenderer::get().resize(w, h);
}

void UIManager::setActive(UIScreenBase* screen) {
    screen->anim.startIn();
    m_active  = screen;
    m_overlay = nullptr;
}

void UIManager::showMainMenu() {
    setActive(m_mainMenu);
}

void UIManager::showHUD() {
    setActive(m_hud);
}

void UIManager::showPause() {
    m_overlay = m_pause;
    m_pause->anim.startIn();
}

void UIManager::showGameOver(int64_t score, float dist, int coins, bool newHigh) {
    m_gameOver->setResults(score, dist, coins, newHigh);
    setActive(m_gameOver);
}

void UIManager::showSettings() {
    setActive(m_settings);
}

void UIManager::update(float dt) {
    if (m_active)  m_active->update(dt);
    if (m_overlay) m_overlay->update(dt);
}

void UIManager::draw() {
    if (m_active)  m_active->draw();
    if (m_overlay) m_overlay->draw();
    // Always flush pending UI
    UIRenderer::get().flush();
}

bool UIManager::onTouch(const TouchEvent& e) {
    if (m_overlay && m_overlay->onTouch(e)) return true;
    if (m_active  && m_active->onTouch(e))  return true;
    return false;
}
