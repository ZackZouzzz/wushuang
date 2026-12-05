package com.poying.game;

import android.app.Activity;
import android.media.AudioAttributes;
import android.media.SoundPool;
import android.opengl.GLSurfaceView;
import android.os.Build;
import android.os.Bundle;
import android.view.KeyEvent;
import android.view.View;
import android.view.Window;
import android.view.WindowManager;
import android.widget.FrameLayout;
import java.io.File;
import java.io.FileOutputStream;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

public final class MainActivity extends Activity implements GLSurfaceView.Renderer, TouchOverlayView.Listener {
    private GLSurfaceView glView;
    private TouchOverlayView overlayView;
    private SoundPool soundPool;
    private final int[] soundIds = new int[6];
    private final int[] hudSnapshot = new int[28];
    private final int[] radarSnapshot = new int[70];
    private volatile boolean muted = false;
    private boolean keyW, keyA, keyS, keyD;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        requestWindowFeature(Window.FEATURE_NO_TITLE);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON
                | WindowManager.LayoutParams.FLAG_FULLSCREEN);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            WindowManager.LayoutParams lp = getWindow().getAttributes();
            lp.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            getWindow().setAttributes(lp);
        }
        applyImmersiveFullscreen();

        initAudio();

        FrameLayout root = new FrameLayout(this);
        glView = new GLSurfaceView(this);
        glView.setEGLContextClientVersion(2);
        glView.setEGLConfigChooser(8, 8, 8, 8, 16, 0);
        glView.setPreserveEGLContextOnPause(true);
        glView.setRenderer(this);
        glView.setRenderMode(GLSurfaceView.RENDERMODE_CONTINUOUSLY);

        overlayView = new TouchOverlayView(this, this);

        root.addView(glView, new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));
        root.addView(overlayView, new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));
        setContentView(root);
    }

    private void initAudio() {
        AudioAttributes attrs = new AudioAttributes.Builder()
                .setUsage(AudioAttributes.USAGE_GAME)
                .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                .build();
        soundPool = new SoundPool.Builder()
                .setMaxStreams(6)
                .setAudioAttributes(attrs)
                .build();
        File cacheDir = getCacheDir();
        for (int i = 0; i < 6; i++) {
            try {
                byte[] wav = PoyingBridge.nativeGetSoundWav(i);
                File f = new File(cacheDir, "poying_sfx_" + i + ".wav");
                try (FileOutputStream out = new FileOutputStream(f)) {
                    out.write(wav);
                }
                soundIds[i] = soundPool.load(f.getAbsolutePath(), 1);
            } catch (Exception ignored) {
                soundIds[i] = 0;
            }
        }
    }

    private void applyImmersiveFullscreen() {
        View decor = getWindow().getDecorView();
        decor.setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                | View.SYSTEM_UI_FLAG_FULLSCREEN);
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) applyImmersiveFullscreen();
    }

    @Override
    protected void onResume() {
        super.onResume();
        applyImmersiveFullscreen();
        if (glView != null) glView.onResume();
        if (soundPool != null) soundPool.autoResume();
    }

    @Override
    protected void onPause() {
        PoyingBridge.nativeCommand(7);
        if (soundPool != null) soundPool.autoPause();
        if (glView != null) glView.onPause();
        super.onPause();
    }

    @Override
    protected void onDestroy() {
        if (soundPool != null) {
            soundPool.release();
            soundPool = null;
        }
        super.onDestroy();
    }

    @Override
    public void onToggleMute() {
        muted = !muted;
    }

    @Override
    public boolean isMuted() {
        return muted;
    }

    @Override
    public void onSurfaceCreated(GL10 gl, EGLConfig config) {
        PoyingBridge.nativeSurfaceCreated();
    }

    @Override
    public void onSurfaceChanged(GL10 gl, int width, int height) {
        PoyingBridge.nativeSurfaceChanged(width, height);
    }

    @Override
    public void onDrawFrame(GL10 gl) {
        PoyingBridge.nativeStepAndRender(hudSnapshot, radarSnapshot);
        int sfx = hudSnapshot[0];
        if (sfx >= 0 && sfx < 6) {
            if (!muted && soundPool != null && soundIds[sfx] != 0) {
                float vol = (sfx == 4 || sfx == 3) ? 1.0f : 0.85f;
                soundPool.play(soundIds[sfx], vol, vol, 1, 0, 1.0f);
            }
            if ((sfx == 3 || sfx == 4) && overlayView != null) {
                overlayView.vibrateHeavy();
            }
        }
        if (overlayView != null) {
            overlayView.updateHudState(hudSnapshot, radarSnapshot);
        }
    }

    private void syncKeyAxis() {
        float x = (keyD ? 1f : 0f) - (keyA ? 1f : 0f);
        float y = (keyW ? 1f : 0f) - (keyS ? 1f : 0f);
        PoyingBridge.nativeSetMove(x, y);
    }

    @Override
    public boolean onKeyDown(int keyCode, KeyEvent event) {
        if (keyCode == KeyEvent.KEYCODE_BACK) {
            if (event.getRepeatCount() == 0) PoyingBridge.nativeCommand(4);
            return true;
        }
        if (event.getRepeatCount() > 0) return super.onKeyDown(keyCode, event);
        switch (keyCode) {
            case KeyEvent.KEYCODE_W: case KeyEvent.KEYCODE_DPAD_UP:    keyW = true; syncKeyAxis(); return true;
            case KeyEvent.KEYCODE_S: case KeyEvent.KEYCODE_DPAD_DOWN:  keyS = true; syncKeyAxis(); return true;
            case KeyEvent.KEYCODE_A: case KeyEvent.KEYCODE_DPAD_LEFT:  keyA = true; syncKeyAxis(); return true;
            case KeyEvent.KEYCODE_D: case KeyEvent.KEYCODE_DPAD_RIGHT: keyD = true; syncKeyAxis(); return true;
            case KeyEvent.KEYCODE_J: case KeyEvent.KEYCODE_BUTTON_X:   PoyingBridge.nativePressAction(1); return true;
            case KeyEvent.KEYCODE_K: case KeyEvent.KEYCODE_BUTTON_Y:   PoyingBridge.nativePressAction(2); return true;
            case KeyEvent.KEYCODE_SPACE: case KeyEvent.KEYCODE_BUTTON_A: PoyingBridge.nativePressAction(3); return true;
            case KeyEvent.KEYCODE_L: case KeyEvent.KEYCODE_U: case KeyEvent.KEYCODE_BUTTON_B: PoyingBridge.nativePressAction(4); return true;
            case KeyEvent.KEYCODE_Q: PoyingBridge.nativeCommand(8); return true;
            case KeyEvent.KEYCODE_E: case KeyEvent.KEYCODE_BUTTON_R1: PoyingBridge.nativePressAction(5); return true;
            case KeyEvent.KEYCODE_F: case KeyEvent.KEYCODE_BUTTON_THUMBR: PoyingBridge.nativeCommand(9); return true;
            case KeyEvent.KEYCODE_R: PoyingBridge.nativeCommand(1); return true;
            case KeyEvent.KEYCODE_ENTER: PoyingBridge.nativeCommand(2); return true;
            case KeyEvent.KEYCODE_TAB: PoyingBridge.nativeCommand(3); return true;
            case KeyEvent.KEYCODE_F3: PoyingBridge.nativeCommand(5); return true;
            default: return super.onKeyDown(keyCode, event);
        }
    }

    @Override
    public boolean onKeyUp(int keyCode, KeyEvent event) {
        switch (keyCode) {
            case KeyEvent.KEYCODE_W: case KeyEvent.KEYCODE_DPAD_UP:    keyW = false; syncKeyAxis(); return true;
            case KeyEvent.KEYCODE_S: case KeyEvent.KEYCODE_DPAD_DOWN:  keyS = false; syncKeyAxis(); return true;
            case KeyEvent.KEYCODE_A: case KeyEvent.KEYCODE_DPAD_LEFT:  keyA = false; syncKeyAxis(); return true;
            case KeyEvent.KEYCODE_D: case KeyEvent.KEYCODE_DPAD_RIGHT: keyD = false; syncKeyAxis(); return true;
            default: return super.onKeyUp(keyCode, event);
        }
    }
}
