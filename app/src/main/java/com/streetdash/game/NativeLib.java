package com.streetdash.game;

public class NativeLib {
    static {
        System.loadLibrary("streetdash");
    }
    public static native void onSurfaceCreated(int width, int height);
    public static native void onSurfaceChanged(int width, int height);
    public static native void onDrawFrame();
    public static native void onPause();
    public static native void onResume();
    public static native void onDestroy();
    public static native void onTouchEvent(int action, int pointerId, float x, float y);
    public static native long   getScore();
    public static native long   getHighScore();
    public static native float  getDistance();
    public static native int    getCoins();
    public static native int    getGameState();
}
