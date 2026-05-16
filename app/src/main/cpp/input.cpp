#include "input.h"
#include "gl_utils.h"
#include <cmath>
#include <cstring>

InputManager& InputManager::get() {
    static InputManager instance;
    return instance;
}

void InputManager::setScreenSize(int w, int h) { m_screenW = w; m_screenH = h; }

void InputManager::flush() {
    m_hasPending = false;
    m_pending    = {};
    for (auto& t : m_touches) t.active = false;
}

TouchPoint* InputManager::findTouch(int id) {
    for (auto& t : m_touches)
        if (t.active && t.id == id) return &t;
    return nullptr;
}

TouchPoint* InputManager::findFreeSlot() {
    for (auto& t : m_touches)
        if (!t.active) return &t;
    return nullptr;
}

void InputManager::onTouchDown(int id, float x, float y, float time) {
    m_currentTime = time;
    TouchPoint* t = findTouch(id);
    if (!t) t = findFreeSlot();
    if (!t) return;
    t->id         = id;
    t->startPos   = {x, y};
    t->currentPos = {x, y};
    t->lastPos    = {x, y};
    t->startTime  = time;
    t->active     = true;

    GestureEvent ev{};
    ev.valid   = true;
    ev.isDown  = true;
    ev.pos     = {x, y};
    m_pending    = ev;
    m_hasPending = true;
}

void InputManager::onTouchMove(int id, float x, float y) {
    TouchPoint* t = findTouch(id);
    if (!t) return;
    t->lastPos    = t->currentPos;
    t->currentPos = {x, y};
}

void InputManager::onTouchUp(int id, float x, float y, float time) {
    m_currentTime = time;
    TouchPoint* t = findTouch(id);
    if (!t) return;
    t->currentPos = {x, y};
    recognise(*t, time);
    t->active = false;
}

void InputManager::recognise(const TouchPoint& t, float upTime) {
    Vec2  delta    = t.currentPos - t.startPos;
    float dist     = delta.length();
    float elapsed  = upTime - t.startTime;

    GestureEvent ev{};
    ev.valid = true;
    ev.isUp  = true;
    ev.pos   = t.currentPos;

    if (dist < tapMaxDist && elapsed < tapMaxTime) {
        ev.tap = classifyTap(t.startPos);
    } else if (dist >= swipeMinDist && elapsed <= swipeMaxTime) {
        float ax = fabsf(delta.x), ay = fabsf(delta.y);
        if (ax > ay) {
            ev.swipe = (delta.x > 0) ? SwipeDir::Right : SwipeDir::Left;
        } else {
            ev.swipe = (delta.y < 0) ? SwipeDir::Up : SwipeDir::Down;
        }
    }

    m_pending    = ev;
    m_hasPending = true;
}

TapZone InputManager::classifyTap(const Vec2& pos) const {
    float third = m_screenW / 3.0f;
    if (pos.x < third)       return TapZone::Left;
    if (pos.x > third * 2.f) return TapZone::Right;
    return TapZone::FullScreen;
}

GestureEvent InputManager::pollGesture() {
    if (m_hasPending) {
        m_hasPending = false;
        return m_pending;
    }
    return {};
}

bool InputManager::isTouching() const {
    for (auto& t : m_touches)
        if (t.active) return true;
    return false;
}

Vec2 InputManager::touchPos() const {
    for (auto& t : m_touches)
        if (t.active) return t.currentPos;
    return {0, 0};
}

Vec2 InputManager::touchDelta() const {
    for (auto& t : m_touches)
        if (t.active) return t.currentPos - t.lastPos;
    return {0, 0};
}
