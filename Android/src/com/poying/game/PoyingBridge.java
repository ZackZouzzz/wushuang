package com.poying.game;

public final class PoyingBridge {
    static {
        System.loadLibrary("Poying");
    }

    private PoyingBridge() {}

    public static native void nativeSurfaceCreated();
    public static native void nativeSurfaceChanged(int width, int height);
    public static native void nativeSetMove(float x, float y);
    public static native void nativePressAction(int actionId);
    public static native void nativeCommand(int cmdId);
    public static native byte[] nativeGetSoundWav(int soundIndex);
    public static native void nativeStepAndRender(int[] outState, int[] outRadar);
}
