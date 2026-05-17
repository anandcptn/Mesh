package com.streetdash.game;

import android.content.Context;
import android.opengl.GLSurfaceView;
import android.view.MotionEvent;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

public class GameSurface extends GLSurfaceView {

    public GameSurface(Context context) {
        super(context);
        setEGLContextClientVersion(3);
        setPreserveEGLContextOnPause(true);
        setRenderer(new GameRenderer());
        setRenderMode(GLSurfaceView.RENDERMODE_CONTINUOUSLY);
    }

    @Override
    public boolean onTouchEvent(MotionEvent e) {
        int action    = e.getActionMasked();
        int ptrIndex  = e.getActionIndex();
        int pointerId = e.getPointerId(ptrIndex);
        float x       = e.getX(ptrIndex);
        float y       = e.getY(ptrIndex);

        // For MOVE events dispatch all active pointers
        if (action == MotionEvent.ACTION_MOVE) {
            for (int i = 0; i < e.getPointerCount(); i++) {
                NativeLib.onTouchEvent(action, e.getPointerId(i), e.getX(i), e.getY(i));
            }
        } else {
            NativeLib.onTouchEvent(action, pointerId, x, y);
        }
        return true;
    }

    private static class GameRenderer implements GLSurfaceView.Renderer {
        @Override
        public void onSurfaceCreated(GL10 gl, EGLConfig config) {
            // width/height not yet known; will be set in onSurfaceChanged
        }

        @Override
        public void onSurfaceChanged(GL10 gl, int width, int height) {
            NativeLib.onSurfaceCreated(width, height);
            NativeLib.onSurfaceChanged(width, height);
        }

        @Override
        public void onDrawFrame(GL10 gl) {
            NativeLib.onDrawFrame();
        }
    }
}
