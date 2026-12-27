// Scene2D teardown lives with the launcher (not the shared toolchain sample):
// release video-out/direct memory before loading the JVM and Mesa display.
#define class struct
#include "graphics.h"
#undef class
#include "scene2d_ext.h"

#include <orbis/VideoOut.h>
#include <orbis/libkernel.h>

void tessel_scene2d_prepare(Scene2D *scene, int frameBufferCount) {
    if (!scene) return;
    scene->frameBufferCount = frameBufferCount;
    scene->activeFrameBufferIdx = 0;
}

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
