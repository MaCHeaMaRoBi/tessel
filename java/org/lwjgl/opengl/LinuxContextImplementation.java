package org.lwjgl.opengl;

import java.nio.ByteBuffer;
import java.nio.IntBuffer;
import org.lwjgl.LWJGLException;

/** Owned replacement for LWJGL 2's X11/GLX context implementation. */
final class LinuxContextImplementation implements ContextImplementation {
    LinuxContextImplementation() {
    }

    private static ByteBuffer handle() {
        ByteBuffer h = ByteBuffer.allocateDirect(4);
        h.putInt(0, 0x4c574a32);
        h.position(0);
        return h;
    }

    public ByteBuffer create(PeerInfo peer_info, IntBuffer attrib_list,
                             ByteBuffer shared_context_handle) throws LWJGLException {
        if (!TesselBridge.createContext())
            throw new LWJGLException("Could not create OpenGL context");
        return handle();
    }

    public void swapBuffers() throws LWJGLException {
        TesselBridge.swapBuffers();
    }

    public void releaseDrawable(ByteBuffer context_handle) throws LWJGLException {
        TesselBridge.makeCurrent(false);
    }

    public void releaseCurrentContext() throws LWJGLException {
        TesselBridge.makeCurrent(false);
    }

    public void update(ByteBuffer context_handle) {
    }

    public void makeCurrent(PeerInfo peer_info, ByteBuffer context_handle) throws LWJGLException {
        TesselBridge.makeCurrent(true);
    }

    public boolean isCurrent(ByteBuffer context_handle) throws LWJGLException {
        return TesselBridge.isContextCurrent();
    }

    public void setSwapInterval(int interval) {
        TesselBridge.setSwapInterval(interval);
    }

    public void destroy(PeerInfo peer_info, ByteBuffer context_handle) throws LWJGLException {
        TesselBridge.makeCurrent(false);
        TesselBridge.destroyContext();
    }
}
