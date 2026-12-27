#pragma once

#include <stddef.h>

// Launcher-editable Minecraft pad mapping options, persisted to
// /data/tessel/controls.cfg and consumed by the SDL3 shim PRX.
struct ControlSettings {
    int look_sensitivity; // 0 = low, 1 = normal, 2 = high
    int invert_y;         // 0 = off, 1 = on
    int sprint_toggle;    // 0 = hold L3, 1 = toggle with L3
    int swap_triggers;    // 0 = R2 attack/L2 use, 1 = swapped
    int swap_face;        // 0 = Triangle inventory/Square off-hand, 1 = swapped
    int deadzone;         // 0 = small, 1 = normal, 2 = large
    int ime_chat_confirm; // 0 = off, 1 = keep chat/command IME open for suggestions
    int mouse_keyboard;   // 0 = off (default), 1 = USB mouse/keyboard input enabled
    int mouse_sensitivity;// 0 = low, 1 = normal, 2 = high
};

enum {
    CTRL_OPT_LOOK = 0,
    CTRL_OPT_INVERT_Y,
    CTRL_OPT_SPRINT,
    CTRL_OPT_SWAP_TRIGGERS,
    CTRL_OPT_SWAP_FACE,
    CTRL_OPT_DEADZONE,
    CTRL_OPT_IME_CHAT_CONFIRM,
    CTRL_OPT_MOUSE_KEYBOARD,
    CTRL_OPT_MOUSE_SENSITIVITY,
    CTRL_OPT_COUNT
};

void controls_defaults(ControlSettings *c);
void controls_cycle(ControlSettings *c, int option);
bool controls_load(const char *path, ControlSettings *c);
bool controls_save(const char *path, const ControlSettings *c);
const char *controls_option_label(int option);
const char *controls_option_value(const ControlSettings *c, int option);
