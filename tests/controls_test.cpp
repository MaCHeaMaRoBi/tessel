#include "controls.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>

int main() {
    char root[] = "/tmp/tessel_controls_test_XXXXXX";
    assert(mkdtemp(root) != NULL);
    char path[512];
    snprintf(path, sizeof(path), "%s/controls.cfg", root);
    remove(path);
    ControlSettings c;
    controls_load(path, &c); // missing file -> defaults
    assert(c.look_sensitivity == 1 && c.invert_y == 0 && c.sprint_toggle == 0);
    assert(c.swap_triggers == 0 && c.swap_face == 0 && c.deadzone == 1);
    assert(c.ime_chat_confirm == 0);
    assert(c.mouse_keyboard == 0 && c.mouse_sensitivity == 1);

    controls_cycle(&c, CTRL_OPT_LOOK);
    controls_cycle(&c, CTRL_OPT_INVERT_Y);
    controls_cycle(&c, CTRL_OPT_SPRINT);
    controls_cycle(&c, CTRL_OPT_SWAP_TRIGGERS);
    controls_cycle(&c, CTRL_OPT_SWAP_FACE);
    controls_cycle(&c, CTRL_OPT_DEADZONE);
    controls_cycle(&c, CTRL_OPT_IME_CHAT_CONFIRM);
    controls_cycle(&c, CTRL_OPT_MOUSE_KEYBOARD);
    controls_cycle(&c, CTRL_OPT_MOUSE_SENSITIVITY);
    controls_cycle(&c, CTRL_OPT_MOUSE_SENSITIVITY);
    assert(c.look_sensitivity == 2 && c.invert_y == 1 && c.sprint_toggle == 1);
    assert(c.swap_triggers == 1 && c.swap_face == 1 && c.deadzone == 2);
    assert(c.ime_chat_confirm == 1);
    assert(c.mouse_keyboard == 1 && c.mouse_sensitivity == 0);
    // Cycle high -> low wraps.
    controls_cycle(&c, CTRL_OPT_MOUSE_SENSITIVITY);
    controls_cycle(&c, CTRL_OPT_MOUSE_SENSITIVITY);
    assert(c.mouse_sensitivity == 2);
    assert(controls_save(path, &c));

    ControlSettings r;
    assert(controls_load(path, &r));
    assert(r.look_sensitivity == 2 && r.invert_y == 1 && r.sprint_toggle == 1);
    assert(r.swap_triggers == 1 && r.swap_face == 1 && r.deadzone == 2);
    assert(r.ime_chat_confirm == 1);
    assert(r.mouse_keyboard == 1 && r.mouse_sensitivity == 2);
    {
        FILE *cf = std::fopen(path, "rb");
        assert(cf);
        char cfg[1024];
        size_t cn = std::fread(cfg, 1, sizeof(cfg) - 1, cf);
        std::fclose(cf);
        cfg[cn] = '\0';
        assert(std::strstr(cfg, "ime_chat_confirm=1\n") != NULL);
        assert(std::strstr(cfg, "mouse_keyboard=1\n") != NULL);
        assert(std::strstr(cfg, "mouse_sensitivity=high\n") != NULL);
    }
    assert(std::strcmp(controls_option_label(CTRL_OPT_SPRINT), "Sprint mode") == 0);
    assert(std::strcmp(controls_option_value(&r, CTRL_OPT_SPRINT), "Toggle L3") == 0);
    assert(std::strcmp(controls_option_label(CTRL_OPT_MOUSE_KEYBOARD),
                       "Mouse and keyboard") == 0);
    assert(std::strcmp(controls_option_value(&r, CTRL_OPT_MOUSE_KEYBOARD), "On") == 0);
    assert(std::strcmp(controls_option_label(CTRL_OPT_MOUSE_SENSITIVITY),
                       "Mouse sensitivity") == 0);
    assert(std::strcmp(controls_option_value(&r, CTRL_OPT_MOUSE_SENSITIVITY),
                       "High") == 0);

    // Cycling wraps at both ends and reports matching values.
    controls_cycle(&r, CTRL_OPT_LOOK);
    assert(r.look_sensitivity == 0);
    assert(std::strcmp(controls_option_value(&r, CTRL_OPT_LOOK), "Low") == 0);
    controls_cycle(&r, CTRL_OPT_LOOK);
    assert(r.look_sensitivity == 1);
    assert(std::strcmp(controls_option_value(&r, CTRL_OPT_LOOK), "Normal") == 0);
    controls_cycle(&r, CTRL_OPT_DEADZONE);
    assert(r.deadzone == 0);
    assert(std::strcmp(controls_option_value(&r, CTRL_OPT_DEADZONE), "Small") == 0);
    assert(std::strcmp(controls_option_label(CTRL_OPT_LOOK), "Look sensitivity") == 0);
    assert(std::strcmp(controls_option_label(CTRL_OPT_INVERT_Y), "Invert Y axis") == 0);
    assert(std::strcmp(controls_option_label(CTRL_OPT_SWAP_TRIGGERS), "Swap L2 / R2") == 0);
    assert(std::strcmp(controls_option_label(CTRL_OPT_SWAP_FACE), "Swap Triangle / Square") == 0);
    assert(std::strcmp(controls_option_label(CTRL_OPT_DEADZONE), "Stick deadzone") == 0);
    assert(std::strcmp(controls_option_label(CTRL_OPT_IME_CHAT_CONFIRM),
                       "IME chat confirm mode") == 0);
    assert(std::strcmp(controls_option_value(&r, CTRL_OPT_IME_CHAT_CONFIRM), "On") == 0);
    controls_cycle(&r, CTRL_OPT_IME_CHAT_CONFIRM);
    assert(r.ime_chat_confirm == 0);
    assert(std::strcmp(controls_option_value(&r, CTRL_OPT_IME_CHAT_CONFIRM), "Off") == 0);
    assert(std::strcmp(controls_option_label(999), "") == 0);
    assert(std::strcmp(controls_option_value(&r, 999), "") == 0);
    assert(std::strcmp(controls_option_value(NULL, CTRL_OPT_LOOK), "") == 0);

    // Null argument handling.
    controls_defaults(NULL);
    controls_cycle(NULL, CTRL_OPT_LOOK);
    assert(!controls_load(NULL, &r));
    assert(!controls_load(path, NULL));
    assert(!controls_save(NULL, &r));
    assert(!controls_save(path, NULL));
    assert(!controls_save("", &r));

    // Whitespace/CRLF config parsing.
    char ws_path[512];
    snprintf(ws_path, sizeof(ws_path), "%s/controls_ws.cfg", root);
    FILE *wf = std::fopen(ws_path, "wb");
    assert(wf);
    std::fputs("  look_sensitivity = high \r\ninvert_y = on\r\ndeadzone=small\r\n"
               "ime_chat_confirm = on\r\nmouse_keyboard = on\r\n"
               "mouse_sensitivity = low\r\n", wf);
    std::fclose(wf);
    ControlSettings w;
    assert(controls_load(ws_path, &w));
    assert(w.look_sensitivity == 2 && w.invert_y == 1 && w.deadzone == 0);
    assert(w.ime_chat_confirm == 1);
    assert(w.mouse_keyboard == 1 && w.mouse_sensitivity == 0);
    remove(ws_path);

    // Existing 1.14/1.15 controls.cfg files without the new keys stay
    // default-off (confirmed IME/chat and pad-only behavior).
    char old_path[512];
    snprintf(old_path, sizeof(old_path), "%s/controls_old.cfg", root);
    FILE *of = std::fopen(old_path, "wb");
    assert(of);
    std::fputs("look_sensitivity=normal\ninvert_y=0\nsprint_toggle=0\n"
               "swap_triggers=0\nswap_face=0\ndeadzone=normal\n", of);
    std::fclose(of);
    ControlSettings oldc;
    assert(controls_load(old_path, &oldc));
    assert(oldc.ime_chat_confirm == 0);
    assert(oldc.mouse_keyboard == 0 && oldc.mouse_sensitivity == 1);
    assert(oldc.look_sensitivity == 1 && oldc.deadzone == 1);
    remove(old_path);

    // Explicit off values stay off; unknown/invalid values default off.
    char off_path[512];
    snprintf(off_path, sizeof(off_path), "%s/controls_off.cfg", root);
    FILE *ff = std::fopen(off_path, "wb");
    assert(ff);
    std::fputs("ime_chat_confirm=0\n", ff);
    std::fclose(ff);
    assert(controls_load(off_path, &oldc) && oldc.ime_chat_confirm == 0);
    ff = std::fopen(off_path, "wb");
    assert(ff);
    std::fputs("ime_chat_confirm=off\n", ff);
    std::fclose(ff);
    assert(controls_load(off_path, &oldc) && oldc.ime_chat_confirm == 0);
    remove(off_path);

    // Saving clamps out-of-range values.
    char clamp_path[512];
    snprintf(clamp_path, sizeof(clamp_path), "%s/controls_clamp.cfg", root);
    ControlSettings cl;
    controls_defaults(&cl);
    cl.look_sensitivity = 99;
    cl.deadzone = -3;
    cl.mouse_sensitivity = 99;
    assert(controls_save(clamp_path, &cl));
    ControlSettings cr;
    assert(controls_load(clamp_path, &cr));
    assert(cr.look_sensitivity == 2 && cr.deadzone == 0);
    assert(cr.mouse_sensitivity == 2);
    remove(clamp_path);

    // ---- controller button remapping ----
    ControlSettings b;
    controls_defaults(&b);
    assert(controls_action_count(CTRL_PROFILE_MENU) == CTRL_MENU_ACTION_COUNT);
    assert(controls_action_count(CTRL_PROFILE_GAME) == CTRL_GAME_ACTION_COUNT);
    assert(controls_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_CLICK) == CTRL_BTN_CROSS);
    assert(controls_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_BACK) == CTRL_BTN_OPTIONS);
    assert(controls_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_IME) == CTRL_BTN_TOUCHPAD);
    assert(controls_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_SECONDARY) == CTRL_BTN_CIRCLE);
    assert(controls_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_CURSOR_UP) == CTRL_BTN_UP);
    assert(controls_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_CURSOR_DOWN) == CTRL_BTN_DOWN);
    assert(controls_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_CURSOR_LEFT) == CTRL_BTN_LEFT);
    assert(controls_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_CURSOR_RIGHT) == CTRL_BTN_RIGHT);
    assert(controls_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_QUICK_MOVE) == CTRL_BTN_L2);
    assert(controls_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_INVENTORY) == CTRL_BTN_TRIANGLE);
    assert(controls_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_OFFHAND) == CTRL_BTN_SQUARE);
    assert(controls_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_SCROLL_UP) == CTRL_BTN_L1);
    assert(controls_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_SCROLL_DOWN) == CTRL_BTN_R1);
    assert(controls_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_CHAT_TAB) == CTRL_BTN_R3);
    assert(controls_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_CHAT_SEND) == CTRL_BTN_R2);
    assert(controls_binding(&b, CTRL_PROFILE_GAME, CTRL_GAME_PAUSE) == CTRL_BTN_OPTIONS);
    assert(controls_binding(&b, CTRL_PROFILE_GAME, CTRL_GAME_ATTACK) == CTRL_BTN_R2);
    assert(controls_binding(&b, CTRL_PROFILE_GAME, CTRL_GAME_USE) == CTRL_BTN_L2);
    assert(controls_binding(&b, CTRL_PROFILE_GAME, CTRL_GAME_JUMP) == CTRL_BTN_CROSS);
    assert(controls_binding(&b, CTRL_PROFILE_GAME, CTRL_GAME_SNEAK) == CTRL_BTN_CIRCLE);
    assert(controls_binding(&b, CTRL_PROFILE_GAME, CTRL_GAME_INVENTORY) == CTRL_BTN_TRIANGLE);
    assert(controls_binding(&b, CTRL_PROFILE_GAME, CTRL_GAME_OFFHAND) == CTRL_BTN_SQUARE);
    assert(controls_binding(&b, CTRL_PROFILE_GAME, CTRL_GAME_PICK_BLOCK) == CTRL_BTN_LEFT);
    assert(controls_binding(&b, CTRL_PROFILE_GAME, CTRL_GAME_DROP) == CTRL_BTN_DOWN);
    assert(controls_binding(&b, CTRL_PROFILE_GAME, CTRL_GAME_CHAT) == CTRL_BTN_RIGHT);
    assert(controls_binding(&b, CTRL_PROFILE_GAME, CTRL_GAME_PERSPECTIVE) == CTRL_BTN_UP);
    assert(controls_binding(&b, CTRL_PROFILE_GAME, CTRL_GAME_SPRINT) == CTRL_BTN_L3);
    assert(controls_binding(&b, CTRL_PROFILE_GAME, CTRL_GAME_DEBUG) == CTRL_BTN_R3);
    assert(controls_binding(&b, CTRL_PROFILE_GAME, CTRL_GAME_TAB) == CTRL_BTN_TOUCHPAD);
    assert(controls_binding(&b, CTRL_PROFILE_GAME, CTRL_GAME_SCROLL_UP) == CTRL_BTN_L1);
    assert(controls_binding(&b, CTRL_PROFILE_GAME, CTRL_GAME_SCROLL_DOWN) == CTRL_BTN_R1);
    assert(controls_action_protected(CTRL_PROFILE_MENU, CTRL_MENU_CLICK));
    assert(controls_action_protected(CTRL_PROFILE_MENU, CTRL_MENU_BACK));
    assert(controls_action_protected(CTRL_PROFILE_MENU, CTRL_MENU_IME));
    assert(controls_action_protected(CTRL_PROFILE_MENU, CTRL_MENU_SECONDARY));
    assert(!controls_action_protected(CTRL_PROFILE_MENU, CTRL_MENU_CURSOR_UP));
    assert(controls_action_protected(CTRL_PROFILE_GAME, CTRL_GAME_PAUSE));
    assert(controls_action_protected(CTRL_PROFILE_GAME, CTRL_GAME_ATTACK));
    assert(controls_action_protected(CTRL_PROFILE_GAME, CTRL_GAME_USE));
    assert(!controls_action_protected(CTRL_PROFILE_GAME, CTRL_GAME_JUMP));

    // Button names round-trip and unknown names are rejected.
    for (int btn = 0; btn < CTRL_BTN_COUNT; btn++) {
        assert(std::strcmp(controls_button_name(btn), "") != 0);
        assert(controls_button_from_name(controls_button_name(btn)) == btn);
    }
    assert(controls_button_from_name("bogus") == -1);
    assert(controls_button_from_name(NULL) == -1);
    assert(std::strcmp(controls_button_name(99), "") == 0);

    // swap_triggers / swap_face only change defaults, never double-swap.
    b.swap_face = 1;
    b.swap_triggers = 1;
    assert(controls_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_INVENTORY) == CTRL_BTN_SQUARE);
    assert(controls_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_OFFHAND) == CTRL_BTN_TRIANGLE);
    assert(controls_binding(&b, CTRL_PROFILE_GAME, CTRL_GAME_INVENTORY) == CTRL_BTN_SQUARE);
    assert(controls_binding(&b, CTRL_PROFILE_GAME, CTRL_GAME_OFFHAND) == CTRL_BTN_TRIANGLE);
    assert(controls_binding(&b, CTRL_PROFILE_GAME, CTRL_GAME_ATTACK) == CTRL_BTN_L2);
    assert(controls_binding(&b, CTRL_PROFILE_GAME, CTRL_GAME_USE) == CTRL_BTN_R2);
    b.swap_face = 0;
    b.swap_triggers = 0;

    // Rebinding an action and persisting only the explicit override.
    char bind_path[512];
    snprintf(bind_path, sizeof(bind_path), "%s/controls_bind.cfg", root);
    char berr[160] = "";
    assert(controls_set_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_INVENTORY,
                                CTRL_BTN_R1, berr, sizeof(berr)));
    assert(controls_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_INVENTORY) == CTRL_BTN_R1);
    assert(controls_set_binding(&b, CTRL_PROFILE_GAME, CTRL_GAME_JUMP,
                                CTRL_BTN_L3, berr, sizeof(berr)));
    assert(controls_binding(&b, CTRL_PROFILE_GAME, CTRL_GAME_JUMP) == CTRL_BTN_L3);
    assert(controls_save(bind_path, &b));
    ControlSettings br;
    assert(controls_load(bind_path, &br));
    assert(controls_binding(&br, CTRL_PROFILE_MENU, CTRL_MENU_INVENTORY) == CTRL_BTN_R1);
    assert(controls_binding(&br, CTRL_PROFILE_GAME, CTRL_GAME_JUMP) == CTRL_BTN_L3);
    {
        FILE *bf = std::fopen(bind_path, "rb");
        assert(bf);
        char cfg[2048];
        size_t bn = std::fread(cfg, 1, sizeof(cfg) - 1, bf);
        std::fclose(bf);
        cfg[bn] = '\0';
        assert(std::strstr(cfg, "menu_inventory=r1\n") != NULL);
        assert(std::strstr(cfg, "game_jump=l3\n") != NULL);
    }

    // Non-protected duplicates are allowed and described; protected buttons
    // cannot be taken by another action, and protected actions cannot collide.
    assert(controls_set_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_CURSOR_UP,
                                CTRL_BTN_R1, berr, sizeof(berr)));
    assert(controls_action_has_conflict(&b, CTRL_PROFILE_MENU, CTRL_MENU_INVENTORY));
    char cdesc[256] = "";
    assert(controls_binding_conflict_desc(&b, CTRL_PROFILE_MENU, cdesc,
                                          sizeof(cdesc)));
    assert(std::strstr(cdesc, "first listed wins") != NULL);
    assert(controls_binding_conflict_desc(&b, CTRL_PROFILE_GAME, cdesc,
                                          sizeof(cdesc)));
    assert(!controls_binding_allowed(&b, CTRL_PROFILE_MENU, CTRL_MENU_QUICK_MOVE,
                                     CTRL_BTN_CROSS));
    assert(!controls_set_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_QUICK_MOVE,
                                 CTRL_BTN_CROSS, berr, sizeof(berr)));
    assert(berr[0] != '\0');
    assert(controls_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_QUICK_MOVE) == CTRL_BTN_L2);
    assert(!controls_set_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_BACK,
                                 CTRL_BTN_CROSS, berr, sizeof(berr)));
    // A protected action may take a non-protected action's button (protected
    // stays first in table order and wins in the shim; warning is shown).
    assert(controls_set_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_BACK,
                                CTRL_BTN_L2, berr, sizeof(berr)));
    assert(controls_binding(&b, CTRL_PROFILE_MENU, CTRL_MENU_BACK) == CTRL_BTN_L2);

    // Unsafe hand-edited config: two protected actions share a button and an
    // invalid button value is dropped; loader repairs to protected defaults.
    char bad_path[512];
    snprintf(bad_path, sizeof(bad_path), "%s/controls_bad.cfg", root);
    FILE *badf = std::fopen(bad_path, "wb");
    assert(badf);
    std::fputs("menu_click=options\nmenu_back=options\nmenu_inventory=bogus\n"
               "game_jump=l3\n", badf);
    std::fclose(badf);
    ControlSettings badc;
    assert(controls_load(bad_path, &badc));
    assert(controls_binding(&badc, CTRL_PROFILE_MENU, CTRL_MENU_CLICK) == CTRL_BTN_CROSS);
    assert(controls_binding(&badc, CTRL_PROFILE_MENU, CTRL_MENU_BACK) == CTRL_BTN_OPTIONS);
    assert(controls_binding(&badc, CTRL_PROFILE_MENU, CTRL_MENU_INVENTORY) == CTRL_BTN_TRIANGLE);
    assert(controls_binding(&badc, CTRL_PROFILE_GAME, CTRL_GAME_JUMP) == CTRL_BTN_L3);
    remove(bad_path);

    // Reset restores both profiles to built-in defaults while keeping swap flags.
    ControlSettings reset = b;
    reset.swap_face = 1;
    controls_reset_bindings(&reset);
    assert(controls_binding(&reset, CTRL_PROFILE_MENU, CTRL_MENU_INVENTORY) == CTRL_BTN_SQUARE);
    assert(controls_binding(&reset, CTRL_PROFILE_GAME, CTRL_GAME_JUMP) == CTRL_BTN_CROSS);
    assert(controls_binding_conflict_desc(&reset, CTRL_PROFILE_MENU, cdesc, sizeof(cdesc)) == false);

    // Every protected action stays reachable on every button not owned by
    // another protected action; protected defaults are mutually exclusive.
    ControlSettings reach;
    controls_defaults(&reach);
    for (int profile = 0; profile < CTRL_PROFILE_COUNT; profile++) {
        int count = controls_action_count(profile);
        for (int a = 0; a < count; a++) {
            if (!controls_action_protected(profile, a)) continue;
            bool other_protected_used[CTRL_BTN_COUNT] = {false};
            for (int other = 0; other < count; other++) {
                if (other == a || !controls_action_protected(profile, other))
                    continue;
                other_protected_used[controls_binding(&reach, profile, other)] = true;
            }
            for (int btn = 0; btn < CTRL_BTN_COUNT; btn++) {
                bool allowed = controls_binding_allowed(&reach, profile, a, btn);
                assert(allowed == !other_protected_used[btn]);
                if (!allowed) continue;
                ControlSettings trial = reach;
                assert(controls_set_binding(&trial, profile, a, btn, berr, sizeof(berr)));
                assert(controls_binding(&trial, profile, a) == btn);
                // Another protected action can still be assigned/kept and the
                // mapping persists through save/load.
            }
        }
    }
    // Sanitizer repairs protected conflicts and invalid values while keeping
    // non-protected custom mappings.
    ControlSettings messy;
    controls_defaults(&messy);
    messy.menu_bind[CTRL_MENU_CLICK] = CTRL_BTN_OPTIONS;
    messy.menu_bind[CTRL_MENU_BACK] = CTRL_BTN_OPTIONS;
    messy.menu_bind[CTRL_MENU_INVENTORY] = CTRL_BTN_R1;
    messy.game_bind[CTRL_GAME_PAUSE] = CTRL_BTN_L2;
    messy.game_bind[CTRL_GAME_ATTACK] = CTRL_BTN_L2;
    messy.game_bind[CTRL_GAME_JUMP] = 99;
    controls_sanitize_bindings(&messy);
    assert(controls_binding(&messy, CTRL_PROFILE_MENU, CTRL_MENU_CLICK) == CTRL_BTN_CROSS);
    assert(controls_binding(&messy, CTRL_PROFILE_MENU, CTRL_MENU_BACK) == CTRL_BTN_OPTIONS);
    assert(controls_binding(&messy, CTRL_PROFILE_MENU, CTRL_MENU_INVENTORY) == CTRL_BTN_R1);
    assert(controls_binding(&messy, CTRL_PROFILE_GAME, CTRL_GAME_PAUSE) == CTRL_BTN_OPTIONS);
    assert(controls_binding(&messy, CTRL_PROFILE_GAME, CTRL_GAME_ATTACK) == CTRL_BTN_R2);
    assert(controls_binding(&messy, CTRL_PROFILE_GAME, CTRL_GAME_JUMP) == CTRL_BTN_CROSS);

    // Default settings save the exact legacy controls.cfg lines (no binding
    // keys); old controls.cfg files without remap keys keep default mappings.
    char default_path[512];
    snprintf(default_path, sizeof(default_path), "%s/controls_defaults.cfg", root);
    ControlSettings defaults;
    controls_defaults(&defaults);
    assert(controls_save(default_path, &defaults));
    {
        FILE *df = std::fopen(default_path, "rb");
        assert(df);
        char cfg[2048];
        size_t dn = std::fread(cfg, 1, sizeof(cfg) - 1, df);
        std::fclose(df);
        cfg[dn] = '\0';
        assert(std::strstr(cfg, "menu_click=") == NULL);
        assert(std::strstr(cfg, "game_pause=") == NULL);
        int lines = 0;
        for (const char *p = cfg; *p; p++)
            if (*p == '\n') lines++;
        assert(lines == 9);
        assert(std::strstr(cfg, "look_sensitivity=normal\n") != NULL);
        assert(std::strstr(cfg, "mouse_sensitivity=normal\n") != NULL);
    }
    ControlSettings defaults_loaded;
    assert(controls_load(default_path, &defaults_loaded));
    for (int profile = 0; profile < CTRL_PROFILE_COUNT; profile++) {
        int count = controls_action_count(profile);
        for (int a = 0; a < count; a++)
            assert(controls_binding(&defaults_loaded, profile, a) ==
                   controls_default_binding(&defaults_loaded, profile, a));
    }
    remove(default_path);

    // Old config without remap keys and swap enabled stays exact defaults.
    char swap_path[512];
    snprintf(swap_path, sizeof(swap_path), "%s/controls_swap.cfg", root);
    FILE *swf = std::fopen(swap_path, "wb");
    assert(swf);
    std::fputs("swap_face=1\nswap_triggers=1\n", swf);
    std::fclose(swf);
    ControlSettings swc;
    assert(controls_load(swap_path, &swc));
    assert(controls_binding(&swc, CTRL_PROFILE_MENU, CTRL_MENU_INVENTORY) == CTRL_BTN_SQUARE);
    assert(controls_binding(&swc, CTRL_PROFILE_GAME, CTRL_GAME_OFFHAND) == CTRL_BTN_TRIANGLE);
    assert(controls_binding(&swc, CTRL_PROFILE_GAME, CTRL_GAME_ATTACK) == CTRL_BTN_L2);
    assert(controls_binding(&swc, CTRL_PROFILE_GAME, CTRL_GAME_USE) == CTRL_BTN_R2);
    remove(swap_path);
    remove(bind_path);

    remove(path);
    rmdir(root);
    std::printf("controls self-check OK\n");
    return 0;
}
