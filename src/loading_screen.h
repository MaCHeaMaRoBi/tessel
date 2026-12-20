// Minimal persistent loading screen for the JVM/Minecraft startup gap.
//
// Scene2D owns 192 MiB of direct memory and must be destroyed before loading
// the JVM. This helper takes a copy of the rendered loading frame into a single
// small scan-out buffer (8 MiB for 1080p) and keeps it on screen until Minecraft
// loads its SDL display module, at which point the buffer/video-out handle is
// released so Mesa's WSI can register its own swapchain without conflict.
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <thread>

// True once Minecraft's SDL module (which creates its window/swapchain) appears
// in the process module list. Pure predicate shared with the host self-check.
inline bool tessel_loading_display_module(const char *name) {
    return name && strstr(name, "libSDL3.so") != NULL;
}

class LoadingScreen {
public:
    LoadingScreen();
    ~LoadingScreen();

    LoadingScreen(const LoadingScreen &) = delete;
    LoadingScreen &operator=(const LoadingScreen &) = delete;

    // Allocates and maps the single scan-out frame buffer in direct memory.
    bool allocate(int width, int height);
    void *pixels() { return map_; }
    size_t pixel_bytes() const { return pixel_bytes_; }

    // Opens video-out, registers the frame buffer and submits the first flip.
    // Call only after Scene2D has been destroyed and closed its video-out handle.
    bool present();

    // Releases the loading screen from a background thread as soon as the game
    // loads its display module, before it creates its Vulkan scan-out.
    void watch_for_game_display();
    // Stops the watcher and releases any remaining video-out/direct memory.
    void stop();

private:
    void release();

    int video_;
    bool registered_;
    void *map_;
    long long phys_;
    size_t alloc_size_;
    size_t pixel_bytes_;
    int width_;
    int height_;
    std::atomic<bool> stop_;
    std::thread watcher_;
};
