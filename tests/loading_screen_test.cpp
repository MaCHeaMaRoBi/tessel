#include "loading_screen.h"

#include <cassert>
#include <cstdio>

int main() {
    assert(tessel_loading_display_module("libSDL3.so"));
    assert(tessel_loading_display_module("/data/tessel/natives/libSDL3.so"));
    assert(tessel_loading_display_module("libSDL3.so.prx"));
    assert(!tessel_loading_display_module("libvulkan.so.1"));
    assert(!tessel_loading_display_module("libjvm.prx"));
    assert(!tessel_loading_display_module(""));
    assert(!tessel_loading_display_module(NULL));
    std::printf("loading_screen self-check OK\n");
    return 0;
}
