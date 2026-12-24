package org.lwjgl.opengl;

import java.nio.ByteBuffer;

/** Opaque peer-info token for the owned LWJGL 2 platform layer. */
final class TesselPeerInfo extends PeerInfo {
    TesselPeerInfo() {
        super(ByteBuffer.allocateDirect(4));
    }

    protected void doLockAndInitHandle() {
    }

    protected void doUnlock() {
    }
}
