#include "game.h"
#include "input.h"
#include "ui.h"
#include "gl_utils.h"
#include <jni.h>
#include <android/log.h>
#include <GLES3/gl3.h>
#include <cstring>
#include <cstdlib>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "StreetDash", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR,"StreetDash", __VA_ARGS__)

extern "C" {

JNIEXPORT void JNICALL
Java_com_streetdash_game_NativeLib_onSurfaceCreated(JNIEnv*, jclass,
                                                      jint width, jint height) {
    LOGI("onSurfaceCreated %dx%d", width, height);
    static bool inited = false;
    if (!inited) {
        inited = Game::get().init(width, height);
        if (!inited) LOGE("Game::init FAILED");
    } else {
        Game::get().resize(width, height);
    }
    glViewport(0, 0, width, height);
}

JNIEXPORT void JNICALL
Java_com_streetdash_game_NativeLib_onSurfaceChanged(JNIEnv*, jclass,
                                                      jint width, jint height) {
    LOGI("onSurfaceChanged %dx%d", width, height);
    Game::get().resize(width, height);
    glViewport(0, 0, width, height);
}

JNIEXPORT void JNICALL
Java_com_streetdash_game_NativeLib_onDrawFrame(JNIEnv*, jclass) {
    Game::get().update();
    Game::get().render();
}

JNIEXPORT void JNICALL
Java_com_streetdash_game_NativeLib_onPause(JNIEnv*, jclass) {
    Game::get().pause();
}

JNIEXPORT void JNICALL
Java_com_streetdash_game_NativeLib_onResume(JNIEnv*, jclass) {
    Game::get().resume();
}

JNIEXPORT void JNICALL
Java_com_streetdash_game_NativeLib_onDestroy(JNIEnv*, jclass) {
    Game::get().destroy();
}

JNIEXPORT void JNICALL
Java_com_streetdash_game_NativeLib_onTouchEvent(JNIEnv*, jclass,
                                                  jint action, jint pointerId,
                                                  jfloat x,    jfloat y) {
    TouchPhase phase;
    int maskedAction = action & 0xFF;
    switch (maskedAction) {
    case 0:  phase = TouchPhase::Down;   break;
    case 1:  phase = TouchPhase::Up;     break;
    case 2:  phase = TouchPhase::Move;   break;
    case 5:  phase = TouchPhase::Down;   break;
    case 6:  phase = TouchPhase::Up;     break;
    default: phase = TouchPhase::Cancel; break;
    }
    InputManager::get().pushEvent(x, y, phase, pointerId);
}

JNIEXPORT jlong JNICALL
Java_com_streetdash_game_NativeLib_getScore(JNIEnv*, jclass) {
    return (jlong)Game::get().score();
}

JNIEXPORT jlong JNICALL
Java_com_streetdash_game_NativeLib_getHighScore(JNIEnv*, jclass) {
    return (jlong)Game::get().highScore();
}

JNIEXPORT jfloat JNICALL
Java_com_streetdash_game_NativeLib_getDistance(JNIEnv*, jclass) {
    return (jfloat)Game::get().distance();
}

JNIEXPORT jint JNICALL
Java_com_streetdash_game_NativeLib_getCoins(JNIEnv*, jclass) {
    return (jint)Game::get().coins();
}

JNIEXPORT jint JNICALL
Java_com_streetdash_game_NativeLib_getGameState(JNIEnv*, jclass) {
    return (jint)Game::get().state();
}

} // extern "C"
