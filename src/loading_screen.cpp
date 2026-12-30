#include "loading_screen.h"
#include "log.h"
#include "startup_timeline.h"

#include <cstdio>
#include <cstring>

#include <orbis/VideoOut.h>
#include <orbis/libkernel.h>

static const size_t LOADING_ALIGN = 0x200000ull;

LoadingScreen::LoadingScreen()
    : video_(-1), registered_(false), map_(NULL), phys_(0),
      alloc_size_(0), pixel_bytes_(0), width_(0), height_(0), stop_(false) {}

LoadingScreen::~LoadingScreen() {
    stop();
}

bool LoadingScreen::allocate(int width, int height) {
    if (width <= 0 || height <= 0 || map_) return false;
    size_t need = (size_t)width * (size_t)height * 4u;
    size_t alloc = (need + LOADING_ALIGN - 1) & ~(LOADING_ALIGN - 1);
    off_t phys = 0;
    int32_t rc = sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(),
                                               alloc, LOADING_ALIGN,
                                               ORBIS_KERNEL_WC_GARLIC, &phys);
    if (rc != 0) {
        logf("loading: allocate direct memory failed 0x%08x", (unsigned)rc);
        return false;
    }
    void *map = NULL;
    rc = sceKernelMapDirectMemory(&map, alloc, 0x33, 0, phys, LOADING_ALIGN);
    if (rc != 0) {
        logf("loading: map direct memory failed 0x%08x", (unsigned)rc);
        sceKernelReleaseDirectMemory(phys, alloc);
        return false;
    }
    width_ = width;
    height_ = height;
    pixel_bytes_ = need;
    alloc_size_ = alloc;
    phys_ = (long long)phys;
    map_ = map;
    return true;
}

bool LoadingScreen::present() {
    if (!map_ || width_ <= 0 || height_ <= 0) return false;
    if (video_ >= 0) return true;

    video_ = sceVideoOutOpen(ORBIS_VIDEO_USER_MAIN, ORBIS_VIDEO_OUT_BUS_MAIN, 0, NULL);
    if (video_ < 0) {
        logf("loading: sceVideoOutOpen failed 0x%08x", (unsigned)video_);
        video_ = -1;
        return false;
    }
    sceVideoOutSetFlipRate(video_, 0);

    OrbisVideoOutBufferAttribute attr;
    memset(&attr, 0, sizeof(attr));
    // Match Scene2D's buffer format/layout so the copied frame shows unchanged.
    sceVideoOutSetBufferAttribute(&attr, 0x80000000, 1, 0,
                                  (uint32_t)width_, (uint32_t)height_,
                                  (uint32_t)width_);
    void *addrs[1] = { map_ };
    int32_t rc = sceVideoOutRegisterBuffers(video_, 0, addrs, 1, &attr);
    if (rc != 0) {
        logf("loading: sceVideoOutRegisterBuffers failed 0x%08x", (unsigned)rc);
        sceVideoOutClose(video_);
        video_ = -1;
        return false;
    }
    registered_ = true;

    // The frame buffer is write-combined direct memory; make the CPU copy
    // visible before the display controller scans it out.
    __sync_synchronize();
    rc = sceVideoOutSubmitFlip(video_, 0, ORBIS_VIDEO_OUT_FLIP_VSYNC, 1);
    if (rc != 0) {
        logf("loading: sceVideoOutSubmitFlip failed 0x%08x", (unsigned)rc);
        if (registered_) {
            sceVideoOutUnregisterBuffers(video_, 0);
            registered_ = false;
        }
        if (video_ >= 0) {
            sceVideoOutClose(video_);
            video_ = -1;
        }
        return false;
    }
    return true;
}

static bool game_display_loaded() {
    OrbisKernelModule mods[128];
    size_t avail = 0;
    if (sceKernelGetModuleList(mods, 128, &avail) < 0) return false;
    size_t n = avail < 128 ? avail : 128;
    for (size_t i = 0; i < n; i++) {
        OrbisKernelModuleInfo info;
        memset(&info, 0, sizeof(info));
        info.size = sizeof(info);
        if (sceKernelGetModuleInfo(mods[i], &info) < 0) continue;
        info.name[sizeof(info.name) - 1] = '\0';
        if (tessel_loading_display_module(info.name)) return true;
    }
    return false;
}

void LoadingScreen::watch_for_game_display() {
    if (video_ < 0) return;
    if (watcher_.joinable()) return;
    stop_.store(false, std::memory_order_relaxed);
    watcher_ = std::thread([this]() {
        while (!stop_.load(std::memory_order_relaxed)) {
            if (game_display_loaded()) {
                startup_timeline_mark("game:display_ready");
                logf("loading: Minecraft display module loaded, releasing loading screen");
                release();
                return;
            }
            sceKernelUsleep(50000);
        }
    });
}

void LoadingScreen::release() {
    if (video_ >= 0) {
        if (registered_) sceVideoOutUnregisterBuffers(video_, 0);
        sceVideoOutClose(video_);
        video_ = -1;
        registered_ = false;
    }
    if (map_ && alloc_size_ > 0) {
        sceKernelReleaseDirectMemory((off_t)phys_, alloc_size_);
    }
    map_ = NULL;
    phys_ = 0;
    alloc_size_ = 0;
    pixel_bytes_ = 0;
}

void LoadingScreen::stop() {
    stop_.store(true, std::memory_order_relaxed);
    if (watcher_.joinable()) watcher_.join();
    release();
}
