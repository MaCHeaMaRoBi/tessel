package org.lwjgl.opengl;

import java.awt.Canvas;
import java.nio.ByteBuffer;
import java.nio.FloatBuffer;
import java.nio.IntBuffer;
import org.lwjgl.LWJGLException;

/** Owned replacement for LWJGL 2's X11/GLX display and input implementation. */
final class LinuxDisplay implements DisplayImplementation {
    private static final int WIDTH = 1920;
    private static final int HEIGHT = 1080;
    private boolean grab;
    private DisplayMode mode = new DisplayMode(WIDTH, HEIGHT, 60, 32);
    private final byte[] keyState = new byte[256];
    private final int[] mouseCoords = new int[3];
    private final byte[] mouseButtons = new byte[16];
    private final int[] mouseCoordsOut = new int[3];
    private final byte[] mouseButtonsOut = new byte[16];
    private final byte[] keyScratch = new byte[4096];
    private final byte[] mouseScratch = new byte[4096];

    LinuxDisplay() {
    }

    public void createWindow(DrawableLWJGL drawable, DisplayMode mode, Canvas parent,
                             int x, int y) throws LWJGLException {
        if (mode == null) mode = this.mode;
        this.mode = mode;
        if (!TesselBridge.createWindow(WIDTH, HEIGHT, "Minecraft", true))
            throw new LWJGLException("Could not create window");
    }

    public void destroyWindow() {
        TesselBridge.destroyWindow();
    }

    public void switchDisplayMode(DisplayMode mode) throws LWJGLException {
        if (mode != null) this.mode = mode;
    }

    public void resetDisplayMode() {
    }

    public int getGammaRampLength() {
        return 0;
    }

    public void setGammaRamp(FloatBuffer gammaRamp) throws LWJGLException {
    }

    public String getAdapter() {
        return "Mesa";
    }

    public String getVersion() {
        return "OpenGL";
    }

    public DisplayMode init() throws LWJGLException {
        if (!TesselBridge.init())
            throw new LWJGLException("Could not initialize SDL3 bridge");
        return new DisplayMode(WIDTH, HEIGHT, 60, 32);
    }

    public void setTitle(String title) {
        TesselBridge.setTitle(title == null ? "Minecraft" : title);
    }

    public boolean isCloseRequested() {
        return TesselBridge.isCloseRequested();
    }

    public boolean isVisible() {
        return TesselBridge.isVisible();
    }

    public boolean isActive() {
        return TesselBridge.isActive();
    }

    public boolean isDirty() {
        return false;
    }

    public PeerInfo createPeerInfo(PixelFormat pixel_format, ContextAttribs attribs)
            throws LWJGLException {
        return new TesselPeerInfo();
    }

    public void update() {
        TesselBridge.pumpEvents();
    }

    public void reshape(int x, int y, int width, int height) {
    }

    public DisplayMode[] getAvailableDisplayModes() throws LWJGLException {
        return new DisplayMode[] {new DisplayMode(WIDTH, HEIGHT, 60, 32)};
    }

    public int getPbufferCapabilities() {
        return 0;
    }

    public boolean isBufferLost(PeerInfo peer) {
        return false;
    }

    public PeerInfo createPbuffer(int width, int height, PixelFormat pixel_format,
                                  ContextAttribs attribs, IntBuffer pixel_format_attribs,
                                  IntBuffer shared_context_attribs) throws LWJGLException {
        throw new LWJGLException("Pbuffers not supported");
    }

    public void setPbufferAttrib(PeerInfo peer, int attrib, int value) {
    }

    public void bindTexImageToPbuffer(PeerInfo peer, int buffer) {
    }

    public void releaseTexImageFromPbuffer(PeerInfo peer, int buffer) {
    }

    public int setIcon(ByteBuffer[] icons) {
        return 0;
    }

    public void setResizable(boolean resizable) {
        TesselBridge.setResizable(resizable);
    }

    public boolean wasResized() {
        boolean r = TesselBridge.wasResized();
        if (r) TesselBridge.clearResized();
        return r;
    }

    public int getWidth() {
        return TesselBridge.getWidth();
    }

    public int getHeight() {
        return TesselBridge.getHeight();
    }

    public int getX() {
        return TesselBridge.getX();
    }

    public int getY() {
        return TesselBridge.getY();
    }

    public float getPixelScaleFactor() {
        return 1.0f;
    }

    public boolean hasWheel() {
        return true;
    }

    public int getButtonCount() {
        return TesselBridge.getButtonCount();
    }

    public void createMouse() throws LWJGLException {
    }

    public void destroyMouse() {
    }

    public void pollMouse(IntBuffer coord_buffer, ByteBuffer buttons) {
        TesselBridge.getMouseState(grab, mouseCoords, mouseButtons);
        coord_buffer.put(0, mouseCoords[0]);
        coord_buffer.put(1, mouseCoords[1]);
        coord_buffer.put(2, mouseCoords[2]);
        int n = getButtonCount();
        if (n > mouseButtons.length) n = mouseButtons.length;
        if (buttons != null) {
            int lim = buttons.capacity();
            if (n > lim) n = lim;
            for (int i = 0; i < n; i++) buttons.put(i, mouseButtons[i]);
        }
    }

    public void readMouse(ByteBuffer buffer) {
        int max = buffer.remaining();
        int n = TesselBridge.getMouseEvents(mouseScratch, max);
        if (n > 0) buffer.put(mouseScratch, 0, n);
    }

    public void grabMouse(boolean grab) {
        if (this.grab == grab) return;
        this.grab = grab;
        TesselBridge.setGrabbed(grab);
    }

    public int getNativeCursorCapabilities() {
        return 0;
    }

    public void setCursorPosition(int x, int y) {
        TesselBridge.warpCursor(x, getHeight() - 1 - y);
    }

    public void setNativeCursor(Object handle) throws LWJGLException {
    }

    public int getMinCursorSize() {
        return 0;
    }

    public int getMaxCursorSize() {
        return 0;
    }

    public void createKeyboard() throws LWJGLException {
    }

    public void destroyKeyboard() {
    }

    public void pollKeyboard(ByteBuffer keyDownBuffer) {
        TesselBridge.getKeyboardState(keyState);
        keyDownBuffer.position(0);
        keyDownBuffer.put(keyState, 0, 256);
        keyDownBuffer.position(0);
    }

    public void readKeyboard(ByteBuffer buffer) {
        int max = buffer.remaining();
        int n = TesselBridge.getKeyboardEvents(keyScratch, max);
        if (n > 0) buffer.put(keyScratch, 0, n);
    }

    public Object createCursor(int width, int height, int xHotspot, int yHotspot,
                               int numImages, IntBuffer images, IntBuffer delays)
            throws LWJGLException {
        return null;
    }

    public void destroyCursor(Object cursor_handle) {
    }

    public boolean isInsideWindow() {
        return true;
    }
}
