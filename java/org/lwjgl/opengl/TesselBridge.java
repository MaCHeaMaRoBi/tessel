package org.lwjgl.opengl;

/** JNI bridge to the owned LWJGL 2 Orbis platform shim. */
public final class TesselBridge {
    public static native boolean init();
    public static native boolean createWindow(int width, int height, String title, boolean resizable);
    public static native void destroyWindow();
    public static native boolean createContext();
    public static native void destroyContext();
    public static native void makeCurrent(boolean current);
    public static native boolean isContextCurrent();
    public static native void swapBuffers();
    public static native void setSwapInterval(int interval);
    public static native long getProcAddress(String name);
    public static native void pumpEvents();
    public static native void getKeyboardState(byte[] state);
    public static native int getKeyboardEvents(byte[] out, int maxBytes);
    public static native void getMouseState(boolean grabbed, int[] coords, byte[] buttons);
    public static native int getMouseEvents(byte[] out, int maxBytes);
    public static native void setGrabbed(boolean grabbed);
    public static native void warpCursor(int x, int sdlY);
    public static native boolean isCloseRequested();
    public static native boolean isVisible();
    public static native boolean isActive();
    public static native boolean wasResized();
    public static native void clearResized();
    public static native int getWidth();
    public static native int getHeight();
    public static native int getX();
    public static native int getY();
    public static native void setTitle(String title);
    public static native void setResizable(boolean resizable);
    public static native int getButtonCount();
    public static native String getClipboard();
    public static native void setClipboard(String text);
    public static native void startTextInput();
    public static native void stopTextInput();
}
