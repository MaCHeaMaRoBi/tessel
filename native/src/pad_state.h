/* Raw PS4 pad snapshot shared by libSDL3 and libglfw for native controller
 * mode. Values are unmodified controller inputs: sticks -1..1 with no Tessel
 * dead-zone/curve and triggers 0..1. */
#ifndef TESSEL_PAD_STATE_H
#define TESSEL_PAD_STATE_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct TesselPadRawState {
    int connected;
    int cross, circle, square, triangle;
    int up, down, left, right;
    int l1, r1, l2, r2, l3, r3;
    int options, touchpad;
    float left_x, left_y, right_x, right_y;
    float left_trigger, right_trigger;
} TesselPadRawState;

/* Returns 1 when a pad is available and fills out; 0 when unavailable.
 * While the PS4 IME owns the pad, state is neutral but connected remains 1. */
int tessel_sdl_pad_state(TesselPadRawState *out);

#ifdef __cplusplus
}
#endif

#endif /* TESSEL_PAD_STATE_H */
