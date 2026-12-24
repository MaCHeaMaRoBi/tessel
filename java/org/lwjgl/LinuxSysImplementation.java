package org.lwjgl;

import org.lwjgl.opengl.TesselBridge;

/** Owned LWJGL 2 SysImplementation for the Orbis runtime (no X11/AWT). */
final class LinuxSysImplementation implements SysImplementation {
    static {
        // Match LWJGL 2's Linux initialization order: bring up the AWT
        // Toolkit provider before the GL/input layer. Our Orbis provider
        // (TesselToolkit) avoids X11 and keeps clipboard/IME support.
        try {
            java.awt.Toolkit.getDefaultToolkit();
        } catch (Throwable ignored) {
        }
    }

    LinuxSysImplementation() {
    }

    public int getRequiredJNIVersion() {
        return 19;
    }

    public int getJNIVersion() {
        return 19;
    }

    public int getPointerSize() {
        return 8;
    }

    public void setDebug(boolean debug) {
    }

    public long getTimerResolution() {
        return 1000L;
    }

    public long getTime() {
        return System.currentTimeMillis();
    }

    public void alert(String title, String message) {
    }

    public boolean openURL(String url) {
        return false;
    }

    public String getClipboard() {
        try {
            return TesselBridge.getClipboard();
        } catch (Throwable t) {
            return null;
        }
    }

    public boolean has64Bit() {
        return true;
    }
}
