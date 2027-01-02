#pragma once

#include <stddef.h>

// Controller button ids for the reassignable Tessel controls. These names are
// also persisted to /data/tessel/controls.cfg (see controls_action_key) and
// mirrored in native/src/sdl3_shim.c.
enum {
    CTRL_BTN_CROSS = 0,
    CTRL_BTN_CIRCLE,
    CTRL_BTN_SQUARE,
    CTRL_BTN_TRIANGLE,
    CTRL_BTN_UP,
    CTRL_BTN_DOWN,
    CTRL_BTN_LEFT,
    CTRL_BTN_RIGHT,
    CTRL_BTN_L1,
    CTRL_BTN_R1,
    CTRL_BTN_L2,
    CTRL_BTN_R2,
    CTRL_BTN_L3,
    CTRL_BTN_R3,
    CTRL_BTN_OPTIONS,
    CTRL_BTN_TOUCHPAD,
    CTRL_BTN_COUNT
};

// Sentinel stored in the mapping arrays when an action follows its built-in
// default for the current swap_triggers / swap_face settings. Missing config
// keys load as defaults, so old controls.cfg files behave exactly as before.
#define CTRL_BIND_DEFAULT (-1)

enum {
    CTRL_PROFILE_MENU = 0,
    CTRL_PROFILE_GAME = 1,
    CTRL_PROFILE_COUNT
};

// Menu and in-game action tables. Protected (essential) actions are listed
// first so they also have the highest duplicate-conflict priority; the launcher
// prevents them from sharing a button, and the SDL shim resolves duplicates
// deterministically as first-action-wins in this order.
enum {
    CTRL_MENU_CLICK = 0,   // left mouse click (protected)
    CTRL_MENU_BACK,        // Escape / close screen (protected)
    CTRL_MENU_IME,         // open PS4 on-screen keyboard (protected)
    CTRL_MENU_SECONDARY,   // right mouse click (protected)
    CTRL_MENU_CURSOR_UP,
    CTRL_MENU_CURSOR_DOWN,
    CTRL_MENU_CURSOR_LEFT,
    CTRL_MENU_CURSOR_RIGHT,
    CTRL_MENU_QUICK_MOVE,  // hold Left Shift
    CTRL_MENU_INVENTORY,   // E
    CTRL_MENU_OFFHAND,     // F
    CTRL_MENU_SCROLL_UP,   // mouse wheel up
    CTRL_MENU_SCROLL_DOWN, // mouse wheel down
    CTRL_MENU_CHAT_TAB,    // Tab in IME chat-confirm context
    CTRL_MENU_CHAT_SEND,   // Enter in IME chat-confirm context
    CTRL_MENU_ACTION_COUNT
};

enum {
    CTRL_GAME_PAUSE = 0,   // Escape / pause menu (protected)
    CTRL_GAME_ATTACK,      // left mouse click (protected)
    CTRL_GAME_USE,         // right mouse click (protected)
    CTRL_GAME_JUMP,        // Space
    CTRL_GAME_SNEAK,       // Left Shift
    CTRL_GAME_INVENTORY,   // E
    CTRL_GAME_OFFHAND,     // F
    CTRL_GAME_PICK_BLOCK,  // middle mouse click
    CTRL_GAME_DROP,        // Q
    CTRL_GAME_CHAT,        // T
    CTRL_GAME_PERSPECTIVE, // F5
    CTRL_GAME_SPRINT,      // Left Ctrl (hold or toggle)
    CTRL_GAME_DEBUG,       // F3
    CTRL_GAME_TAB,         // Tab (player list)
    CTRL_GAME_SCROLL_UP,   // mouse wheel up
    CTRL_GAME_SCROLL_DOWN, // mouse wheel down
    CTRL_GAME_ACTION_COUNT
};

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
    int menu_bind[CTRL_MENU_ACTION_COUNT];
    int game_bind[CTRL_GAME_ACTION_COUNT];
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

// ---- controller button remapping -----------------------------------------
int controls_action_count(int profile);
const char *controls_action_label(int profile, int action);
const char *controls_action_key(int profile, int action);
bool controls_action_protected(int profile, int action);

const char *controls_button_name(int button);
int controls_button_from_name(const char *name);

// Effective binding (explicit override or built-in default for the current
// swap_triggers / swap_face settings).
int controls_default_binding(const ControlSettings *c, int profile, int action);
int controls_binding(const ControlSettings *c, int profile, int action);

// A change is blocked when two protected actions would share a button, or
// when a non-protected action would take a protected action's button (whether
// the protected action is the one being changed or another one). Protected
// actions may take a non-protected action's button; they win in the SDL shim
// (first in table order) and the UI shows an explicit conflict warning. Any
// other duplicate is allowed, resolves first-listed-wins, and also warns.
bool controls_binding_allowed(const ControlSettings *c, int profile, int action,
                              int button);
bool controls_set_binding(ControlSettings *c, int profile, int action,
                          int button, char *err, size_t err_sz);
void controls_reset_bindings(ControlSettings *c);

// Repairs unsafe protected conflicts from hand-edited configs by restoring
// the protected actions in that profile to their defaults, and drops invalid
// button values. Non-protected duplicates are preserved and reported by the
// conflict helpers below.
void controls_sanitize_bindings(ControlSettings *c);
bool controls_action_has_conflict(const ControlSettings *c, int profile,
                                  int action);
bool controls_binding_conflict_desc(const ControlSettings *c, int profile,
                                    char *out, size_t out_sz);
