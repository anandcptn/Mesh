#pragma once
#include "math_utils.h"
#include <array>
#include <functional>

// ─────────────────────────────────────────────────────────────────────────────
//  Swipe gesture recognition for endless runner controls
// ─────────────────────────────────────────────────────────────────────────────
enum class SwipeDir { None, Left, Right, Up, Down };
enum class TapZone  { None, Left, Right, FullScreen };

struct TouchPoint {
    int   id       = -1;
    Vec2  startPos;
    Vec2  currentPos;
    Vec2  lastPos;
    float startTime = 0;
    bool  active    = false;
};

struct GestureEvent {
    SwipeDir swipe  = SwipeDir::None;
    TapZone  tap    = TapZone::None;
    Vec2     pos;
    bool     isDown = false;   // raw touch down
    bool     isUp   = false;   // raw touch up
    bool     valid  = false;
};

class InputManager {
public:
    static InputManager& get();

    // Call from NativeActivity event handler
    void onTouchDown(int id, float x, float y, float time);
    void onTouchMove(int id, float x, float y);
    void onTouchUp  (int id, float x, float y, float time);

    // Call once per frame — returns and clears the latest gesture
    GestureEvent pollGesture();

    // Raw state queries
    bool        isTouching()   const;
    Vec2        touchPos()     const;
    Vec2        touchDelta()   const;

    // Screen dimensions (set by renderer on resize)
    void        setScreenSize(int w, int h);
    int         screenW()      const { return m_screenW; }
    int         screenH()      const { return m_screenH; }

    // Consume all pending gestures (e.g. after scene transition)
    void        flush();

    // Settings
    float  swipeMinDist  = 60.0f;  // pixels
    float  swipeMaxTime  = 0.5f;   // seconds for a swipe to register
    float  tapMaxDist    = 20.0f;  // pixels
    float  tapMaxTime    = 0.25f;  // seconds

private:
    InputManager() = default;

    static constexpr int MAX_TOUCHES = 5;
    std::array<TouchPoint, MAX_TOUCHES> m_touches{};
    GestureEvent  m_pending{};
    bool          m_hasPending = false;
    int           m_screenW    = 1;
    int           m_screenH    = 1;
    float         m_currentTime= 0;

    TouchPoint* findTouch(int id);
    TouchPoint* findFreeSlot();
    void        recognise(const TouchPoint& t, float upTime);
    TapZone     classifyTap(const Vec2& pos) const;
};
