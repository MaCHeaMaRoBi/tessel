// Scene2D teardown lives with the launcher (not the shared toolchain sample):
// release video-out/direct memory before loading the JVM and Mesa display.
#include "graphics.h"

#include <orbis/VideoOut.h>
#include <orbis/libkernel.h>

Scene2D::~Scene2D() {
    if (this->video >= 0) {
        sceVideoOutUnregisterBuffers(this->video, 0);
        sceVideoOutClose(this->video);
        this->video = -1;
    }
    if (this->flipQueue) {
        sceKernelDeleteEqueue(this->flipQueue);
        this->flipQueue = 0;
    }
    if (this->videoMem && this->directMemAllocationSize > 0) {
        sceKernelReleaseDirectMemory(this->directMemOff, this->directMemAllocationSize);
    }
    this->videoMem = NULL;
    this->videoMemSP = 0;
    this->directMemOff = 0;
    this->directMemAllocationSize = 0;
    delete[] this->frameBuffers;
    this->frameBuffers = NULL;
#ifdef GRAPHICS_USES_FONT
    if (this->ftLib) FT_Done_FreeType(this->ftLib);
    this->ftLib = NULL;
#endif
}
