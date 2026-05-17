package com.streetdash.game;

import android.app.Activity;
import android.os.Bundle;
import android.view.WindowManager;

public class MainActivity extends Activity {

    private GameSurface mSurface;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN);
        mSurface = new GameSurface(this);
        setContentView(mSurface);
    }

    @Override
    protected void onResume() {
        super.onResume();
        mSurface.onResume();
        NativeLib.onResume();
    }

    @Override
    protected void onPause() {
        super.onPause();
        NativeLib.onPause();
        mSurface.onPause();
    }

    @Override
    protected void onDestroy() {
        NativeLib.onDestroy();
        super.onDestroy();
    }
}
