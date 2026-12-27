// Owned helpers for the OpenOrbis Scene2D wrapper used by the launcher.
//
// The toolchain sample's Scene2D constructor and Init() never initialize
// frameBufferCount or activeFrameBufferIdx. The launcher's text renderer and
// frame-buffer helpers validate those fields, so stale heap contents could
// reject every draw (for example blanking all launcher text) depending on the
// allocator's prior contents. Bind the known buffer count right after
// construction and before Init()/any rendering call.
#pragma once

#include "graphics.h"

void tessel_scene2d_prepare(Scene2D *scene, int frameBufferCount);
