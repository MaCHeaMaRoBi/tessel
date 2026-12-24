/* Minimal OpenAL 1.1 implementation for the PS4 Minecraft launcher.
 * Software mixes Minecraft's OpenAL calls at 48 kHz stereo S16 and hands
 * 512-frame blocks to sceAudioOut on the single MAIN port. Own code only. */
#include <float.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef OPENAL_HOST_TEST
#include <orbis/libkernel.h>
#include <orbis/AudioOut.h>
#include <orbis/UserService.h>
#include "tessel_diag.h"
#endif

#define AL_FALSE 0
#define AL_TRUE 1
#define AL_NO_ERROR 0
#define AL_INVALID_NAME 0xA001
#define AL_INVALID_ENUM 0xA002
#define AL_INVALID_VALUE 0xA003
#define AL_INVALID_OPERATION 0xA004
#define AL_OUT_OF_MEMORY 0xA005

#define AL_SOURCE_RELATIVE 0x0202
#define AL_CONE_INNER_ANGLE 4097
#define AL_CONE_OUTER_ANGLE 4098
#define AL_PITCH 4099
#define AL_POSITION 4100
#define AL_DIRECTION 4101
#define AL_VELOCITY 4102
#define AL_LOOPING 4103
#define AL_BUFFER 4105
#define AL_GAIN 4106
#define AL_ORIENTATION 4111
#define AL_SOURCE_STATE 4112
#define AL_INITIAL 4113
#define AL_PLAYING 4114
#define AL_PAUSED 4115
#define AL_STOPPED 4116
#define AL_BUFFERS_QUEUED 4117
#define AL_BUFFERS_PROCESSED 4118
#define AL_REFERENCE_DISTANCE 4128
#define AL_ROLLOFF_FACTOR 4129
#define AL_CONE_OUTER_GAIN 4130
#define AL_MAX_DISTANCE 4131

#define AL_DISTANCE_MODEL 53248
#define AL_NONE 0
#define AL_INVERSE_DISTANCE 53249
#define AL_INVERSE_DISTANCE_CLAMPED 53250
#define AL_LINEAR_DISTANCE 53251
#define AL_LINEAR_DISTANCE_CLAMPED 53252
#define AL_EXPONENT_DISTANCE 53253
#define AL_EXPONENT_DISTANCE_CLAMPED 53254

#define AL_FORMAT_MONO8 4352
#define AL_FORMAT_MONO16 4353
#define AL_FORMAT_STEREO8 4354
#define AL_FORMAT_STEREO16 4355

#define AL_FREQUENCY 8193
#define AL_BITS 8194
#define AL_CHANNELS 8195
#define AL_SIZE 8196

#define AL_SOURCE_DISTANCE_MODEL 0x0200

#define ALC_MAJOR_VERSION 4096
#define ALC_MINOR_VERSION 4097
#define ALC_ATTRIBUTES_SIZE 4098
#define ALC_ALL_ATTRIBUTES 4099
#define ALC_DEFAULT_DEVICE_SPECIFIER 4100
#define ALC_DEVICE_SPECIFIER 4101
#define ALC_EXTENSIONS 4102
#define ALC_MONO_SOURCES 4112
#define ALC_ALL_DEVICES_SPECIFIER 4115
#define ALC_HRTF_SOFT 0x1992
#define ALC_HRTF_STATUS_SOFT 0x1993
#define ALC_NUM_HRTF_SPECIFIERS_SOFT 0x1994
#define ALC_HRTF_SPECIFIER_SOFT 0x1995
#define ALC_HRTF_ID_SOFT 0x1996
#define ALC_OUTPUT_LIMITER_SOFT 0x199A
#define ALC_HRTF_DISABLED_SOFT 0x0000
#define ALC_HRTF_ENABLED_SOFT 0x0001
#define ALC_DONT_CARE_SOFT 0x0002

#define MAX_SOURCES 256
#define MAX_BUFFERS 16384
#define QUEUE_MAX 64
#define MIX_RATE 48000
#define MIX_FRAMES 512

/* Lightweight spherical-head HRTF. 64-frame ring covers the max ITD
 * (~0.67 ms / 32 frames at 48 kHz) plus interpolation and smoothing. */
#define HRTF_DELAY_SIZE 64
#define HRTF_DELAY_MASK (HRTF_DELAY_SIZE - 1)
#define HRTF_MAX_ITD_FRAMES (0.000667f * (float)MIX_RATE)
#define HRTF_SPECIFIER_NAME "Tessel Stereo HRTF"
#define HRTF_SPECIFIER_COUNT 1

typedef struct {
    float delay_l, delay_r; /* target ITD delays in frames */
    float gain_l, gain_r;   /* contralateral ILD */
    float lp_l, lp_r;       /* one-pole low-pass coefficients */
} HrtfParams;

typedef struct {
    float buf_l[HRTF_DELAY_SIZE];
    float buf_r[HRTF_DELAY_SIZE];
    uint32_t pos;
    float lp_state_l, lp_state_r;
    float delay_l, delay_r;
    float gain_l, gain_r;
    float lp_l, lp_r;
    int primed;
} HrtfState;

#define O_WRONLY 1
#define O_APPEND 0x8
#define O_CREAT 0x200
#define OPENAL_LOG_PATH "/data/tessel/openal.log"

typedef struct {
    int16_t *pcm;        /* native channel-count signed 16-bit PCM */
    uint32_t frames;     /* sample frames */
    int32_t rate;
    int32_t size_bytes;  /* original alBufferData size */
    int32_t channels;
    int32_t bits;
    int32_t format;
    int32_t refs;        /* sources holding this buffer */
    uint32_t gen;        /* generation for lock-dropped data revalidation */
    uint8_t in_use;
    uint8_t deleted;     /* free when refs reaches 0 */
} Buffer;

typedef struct {
    int32_t in_use;
    int32_t state;
    int32_t static_buffer;
    int32_t loop;
    int32_t relative;
    int32_t distance_model; /* -1 = use global */
    float pitch;
    float gain;
    float pos[3];
    float vel[3];
    float direction[3];
    float cone_inner;
    float cone_outer;
    float cone_outer_gain;
    float ref_dist;
    float rolloff;
    float max_dist;
    double cursor;          /* frame position in current buffer */
    int32_t q_ids[QUEUE_MAX];
    int32_t q_head;
    int32_t q_total;
    int32_t q_processed;
    HrtfState hrtf;         /* per-source binaural filter state */
} Source;

static Buffer g_buffers[MAX_BUFFERS];
static Source g_sources[MAX_SOURCES];
static uint32_t g_buffer_gen;

static int32_t g_al_error;
static int32_t g_alc_error;
static int32_t g_distance_model = AL_INVERSE_DISTANCE_CLAMPED;
static int32_t g_distance_model_enabled;
static float g_doppler_factor = 1.0f;
static float g_doppler_velocity = 343.3f;

static float g_listener_pos[3];
static float g_listener_vel[3];
static float g_listener_orient[6] = { 0.0f, 0.0f, -1.0f, 0.0f, 1.0f, 0.0f };
static float g_listener_gain = 1.0f;

static void *g_context;
static int g_backend_started;
static int g_hrtf_enabled;
static int g_hrtf_id;
static int g_output_limiter = 1;
#ifndef OPENAL_HOST_TEST
static int32_t g_audio_port = -1;
#endif

static void *find_sym(const char *name);

/* ---- logging and locking ---- */
__attribute__((unused))
static void slog(const char *fmt, ...) {
    char b[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    if (n <= 0) return;
    if (n >= (int)sizeof b) n = (int)sizeof b - 1;
#ifndef OPENAL_HOST_TEST
    if (!tessel_diag_verbose_enabled()) return;
    sceKernelDebugOutText(0, b);
    int fd = sceKernelOpen(OPENAL_LOG_PATH, O_WRONLY | O_APPEND | O_CREAT, 0644);
    if (fd >= 0) {
        sceKernelWrite(fd, b, (size_t)n);
        sceKernelClose(fd);
    }
#else
    fputs(b, stderr);
#endif
}

#ifndef OPENAL_HOST_TEST
static OrbisPthreadMutex g_mutex;
static volatile int g_mutex_state; /* 0=uninit, 1=mutex, 2=spin fallback */
static volatile int g_mutex_spin;

static int state_init_mutex(void) {
    while (__atomic_test_and_set(&g_mutex_spin, __ATOMIC_ACQUIRE)) {}
    int state = __atomic_load_n(&g_mutex_state, __ATOMIC_RELAXED);
    if (state == 0) {
        int rc = scePthreadMutexInit(&g_mutex, NULL, "openal");
        if (rc == 0) {
            state = 1;
        } else {
            state = 2;
            slog("[openal] scePthreadMutexInit rc=0x%08x, using spin lock\n", (unsigned)rc);
        }
        __atomic_store_n(&g_mutex_state, state, __ATOMIC_RELEASE);
    }
    __atomic_clear(&g_mutex_spin, __ATOMIC_RELEASE);
    return state;
}

static void state_lock(void) {
    int state = __atomic_load_n(&g_mutex_state, __ATOMIC_ACQUIRE);
    if (state == 0) state = state_init_mutex();
    if (state == 1)
        scePthreadMutexLock(&g_mutex);
    else
        while (__atomic_test_and_set(&g_mutex_spin, __ATOMIC_ACQUIRE)) {}
}

static void state_unlock(void) {
    int state = __atomic_load_n(&g_mutex_state, __ATOMIC_RELAXED);
    if (state == 1)
        scePthreadMutexUnlock(&g_mutex);
    else
        __atomic_clear(&g_mutex_spin, __ATOMIC_RELEASE);
}
#else
static void state_lock(void) {}
static void state_unlock(void) {}
#endif

static void al_error(int32_t err) {
    if (g_al_error == AL_NO_ERROR) g_al_error = err;
}

static void alc_error(int32_t err) {
    if (g_alc_error == AL_NO_ERROR) g_alc_error = err;
}

/* ---- buffer helpers ---- */
static Buffer *buffer_get(int32_t id) {
    if (id <= 0 || id > MAX_BUFFERS) return NULL;
    Buffer *b = &g_buffers[id - 1];
    return b->in_use ? b : NULL;
}

static Buffer *buffer_get_live(int32_t id) {
    Buffer *b = buffer_get(id);
    return (b && !b->deleted) ? b : NULL;
}

static void buffer_free(Buffer *b) {
    free(b->pcm);
    memset(b, 0, sizeof *b);
}

static void buffer_ref(int32_t id) {
    Buffer *b = buffer_get(id);
    if (b) b->refs++;
}

static void buffer_unref(int32_t id) {
    Buffer *b = buffer_get(id);
    if (!b) return;
    if (b->refs > 0) b->refs--;
    if (b->refs == 0 && b->deleted) buffer_free(b);
}

static int32_t source_valid(int32_t id) {
    return id > 0 && id <= MAX_SOURCES && g_sources[id - 1].in_use;
}

static Buffer *source_current_buffer(const Source *s) {
    if (s->static_buffer) return buffer_get(s->static_buffer);
    if (s->q_processed < s->q_total) {
        int32_t idx = (s->q_head + s->q_processed) % QUEUE_MAX;
        return buffer_get(s->q_ids[idx]);
    }
    return NULL;
}

/* Next queued buffer after the current one (wrapping when looping), used for
 * boundary interpolation. */
static const Buffer *queued_next_buffer(const Source *s) {
    if (s->q_total <= 0) return NULL;
    int32_t next = s->q_processed + 1;
    if (next < s->q_total) {
        int32_t idx = (s->q_head + next) % QUEUE_MAX;
        return buffer_get(s->q_ids[idx]);
    }
    if (s->loop) {
        int32_t idx = s->q_head % QUEUE_MAX;
        return buffer_get(s->q_ids[idx]);
    }
    return NULL;
}

static void buffer_frame_at(const Buffer *b, int32_t idx, float *l, float *r) {
    if (b->channels == 1) {
        float v = (float)b->pcm[idx];
        *l = v;
        *r = v;
    } else {
        *l = (float)b->pcm[idx * 2];
        *r = (float)b->pcm[idx * 2 + 1];
    }
}

/* Called when the current buffer has finished. For a queued source,
 * s->cursor holds the absolute cursor that crossed the old buffer end, so
 * the fractional overshoot is carried into the next buffer (scaled if the
 * sample rates differ). Returns 1 if another buffer (or a looped pass)
 * should play, 0 if the source stopped. */
static int source_advance(Source *s) {
    if (s->static_buffer) {
        Buffer *b = buffer_get(s->static_buffer);
        if (!b || b->frames == 0) {
            s->state = AL_STOPPED;
            s->cursor = 0.0;
            return 0;
        }
        if (s->loop) {
            double frames = (double)b->frames;
            if (!isfinite(s->cursor) || s->cursor < 0.0) {
                s->cursor = 0.0;
            } else if (s->cursor >= frames) {
                double wrapped = fmod(s->cursor, frames);
                if (!isfinite(wrapped) || wrapped < 0.0) wrapped = 0.0;
                s->cursor = wrapped;
            }
            return 1;
        }
        s->state = AL_STOPPED;
        s->cursor = 0.0;
        return 0;
    }
    if (s->q_processed < s->q_total) {
        int32_t cur_idx = (s->q_head + s->q_processed) % QUEUE_MAX;
        Buffer *cur = buffer_get(s->q_ids[cur_idx]);
        double old_frames = (cur && cur->frames > 0) ? (double)cur->frames : 0.0;
        double old_rate = (cur && cur->rate > 0) ? (double)cur->rate : (double)MIX_RATE;
        double over = s->cursor - old_frames;
        if (!isfinite(over) || over < 0.0) over = 0.0;
        s->q_processed++;
        if (s->q_processed >= s->q_total) {
            if (s->loop && s->q_total > 0) {
                s->q_processed = 0;
            } else {
                s->state = AL_STOPPED;
                s->cursor = 0.0;
                return 0;
            }
        }
        Buffer *nextb = buffer_get(s->q_ids[(s->q_head + s->q_processed) % QUEUE_MAX]);
        double next_rate = (nextb && nextb->rate > 0) ? (double)nextb->rate : old_rate;
        double carried = over * (next_rate / old_rate);
        if (!isfinite(carried) || carried < 0.0) carried = 0.0;
        s->cursor = carried;
        return 1;
    }
    s->state = AL_STOPPED;
    s->cursor = 0.0;
    return 0;
}

/* ---- attenuation ---- */
static float clamp01(float v) {
    if (!(v > 0.0f)) return 0.0f;
    if (v > 1.0f) return 1.0f;
    return v;
}

static int32_t source_model(const Source *s) {
    return (g_distance_model_enabled && s->distance_model >= 0)
               ? s->distance_model : g_distance_model;
}

/* Cone attenuation: tx,ty,tz is the vector from source to listener. */
static float source_cone_gain(const Source *s, float tx, float ty, float tz) {
    float dx = s->direction[0], dy = s->direction[1], dz = s->direction[2];
    float d2 = dx * dx + dy * dy + dz * dz;
    float t2 = tx * tx + ty * ty + tz * tz;
    if (!(d2 > 1.0e-12f) || !(t2 > 1.0e-12f)) return 1.0f;
    if (!isfinite(d2) || !isfinite(t2)) return 1.0f;
    float cosv = (dx * tx + dy * ty + dz * tz) / sqrtf(d2 * t2);
    if (!(cosv > -1.0f)) cosv = -1.0f;
    if (!(cosv < 1.0f)) cosv = 1.0f;
    float angle = acosf(cosv) * (180.0f / 3.14159265358979323846f);
    float inner = s->cone_inner;
    float outer = s->cone_outer;
    if (inner < 0.0f) inner = 0.0f;
    if (inner > 360.0f) inner = 360.0f;
    if (outer < 0.0f) outer = 0.0f;
    if (outer > 360.0f) outer = 360.0f;
    if (angle <= inner * 0.5f) return 1.0f;
    if (angle >= outer * 0.5f) return clamp01(s->cone_outer_gain);
    float denom = (outer - inner) * 0.5f;
    if (!(denom > 0.0f)) return clamp01(s->cone_outer_gain);
    float t = (angle - inner * 0.5f) / denom;
    t = clamp01(t);
    return clamp01(1.0f + (s->cone_outer_gain - 1.0f) * t);
}

/* Stereo balance for mono spatialized sources. Center (pan=0) is unity on
 * both channels so unpositioned/AL_NONE/stereo playback is unchanged. */
static void source_pan(const Source *s, float *pl, float *pr) {
    *pl = 1.0f;
    *pr = 1.0f;
    if (source_model(s) == AL_NONE) return;
    float dx, dy, dz, lateral;
    if (s->relative) {
        dx = s->pos[0]; dy = s->pos[1]; dz = s->pos[2];
        lateral = dx; /* relative coords are listener-local; +X is right */
    } else {
        dx = s->pos[0] - g_listener_pos[0];
        dy = s->pos[1] - g_listener_pos[1];
        dz = s->pos[2] - g_listener_pos[2];
        float fx = g_listener_orient[0], fy = g_listener_orient[1], fz = g_listener_orient[2];
        float ux = g_listener_orient[3], uy = g_listener_orient[4], uz = g_listener_orient[5];
        float rx = fy * uz - fz * uy;
        float ry = fz * ux - fx * uz;
        float rz = fx * uy - fy * ux;
        float r2 = rx * rx + ry * ry + rz * rz;
        if (!(r2 > 1.0e-12f) || !isfinite(r2)) {
            rx = 1.0f; ry = 0.0f; rz = 0.0f;
        } else {
            float inv = 1.0f / sqrtf(r2);
            rx *= inv; ry *= inv; rz *= inv;
        }
        lateral = dx * rx + dy * ry + dz * rz;
    }
    float d2 = dx * dx + dy * dy + dz * dz;
    if (!(d2 > 1.0e-12f) || !isfinite(d2) || !isfinite(lateral)) return;
    float pan = lateral / sqrtf(d2);
    if (!isfinite(pan)) return;
    if (pan > 1.0f) pan = 1.0f;
    if (pan < -1.0f) pan = -1.0f;
    if (pan > 0.0f) *pl = 1.0f - pan;
    else if (pan < 0.0f) *pr = 1.0f + pan;
}

/* ---- lightweight software HRTF ---- */
static void hrtf_state_reset(Source *s) {
    memset(&s->hrtf, 0, sizeof s->hrtf);
}

static void hrtf_reset_all(void) {
    for (int i = 0; i < MAX_SOURCES; i++) hrtf_state_reset(&g_sources[i]);
}

/* Compute ITD/ILD/filter targets from the source direction in the listener
 * frame (+X right, +Y up, -Z forward). Elevation is part of the 3D unit
 * vector, with a mild downward/rear spectral darkening for front/back cue. */
static void hrtf_source_params(const Source *s, HrtfParams *p) {
    p->delay_l = 0.0f; p->delay_r = 0.0f;
    p->gain_l = 1.0f; p->gain_r = 1.0f;
    p->lp_l = 1.0f; p->lp_r = 1.0f;
    if (source_model(s) == AL_NONE) return;

    float lateral, vertical, forward;
    if (s->relative) {
        float dx = s->pos[0], dy = s->pos[1], dz = s->pos[2];
        float d2 = dx * dx + dy * dy + dz * dz;
        if (!(d2 > 1.0e-12f) || !isfinite(d2)) return;
        float inv = 1.0f / sqrtf(d2);
        lateral = dx * inv;
        vertical = dy * inv;
        forward = -dz * inv;
    } else {
        float dx = s->pos[0] - g_listener_pos[0];
        float dy = s->pos[1] - g_listener_pos[1];
        float dz = s->pos[2] - g_listener_pos[2];
        float d2 = dx * dx + dy * dy + dz * dz;
        if (!(d2 > 1.0e-12f) || !isfinite(d2)) return;
        float inv_d = 1.0f / sqrtf(d2);

        float fx = g_listener_orient[0], fy = g_listener_orient[1], fz = g_listener_orient[2];
        float fl2 = fx * fx + fy * fy + fz * fz;
        if (!(fl2 > 1.0e-12f) || !isfinite(fl2)) {
            fx = 0.0f; fy = 0.0f; fz = -1.0f;
        } else {
            float fi = 1.0f / sqrtf(fl2);
            fx *= fi; fy *= fi; fz *= fi;
        }
        float ux = g_listener_orient[3], uy = g_listener_orient[4], uz = g_listener_orient[5];
        float rx = fy * uz - fz * uy;
        float ry = fz * ux - fx * uz;
        float rz = fx * uy - fy * ux;
        float r2 = rx * rx + ry * ry + rz * rz;
        if (!(r2 > 1.0e-12f) || !isfinite(r2)) {
            rx = 1.0f; ry = 0.0f; rz = 0.0f;
        } else {
            float ri = 1.0f / sqrtf(r2);
            rx *= ri; ry *= ri; rz *= ri;
        }
        /* Effective up = right x forward, guaranteed orthogonal. */
        ux = ry * fz - rz * fy;
        uy = rz * fx - rx * fz;
        uz = rx * fy - ry * fx;

        lateral = (dx * rx + dy * ry + dz * rz) * inv_d;
        vertical = (dx * ux + dy * uy + dz * uz) * inv_d;
        forward = (dx * fx + dy * fy + dz * fz) * inv_d;
    }
    if (lateral > 1.0f) lateral = 1.0f;
    if (lateral < -1.0f) lateral = -1.0f;
    if (vertical > 1.0f) vertical = 1.0f;
    if (vertical < -1.0f) vertical = -1.0f;
    if (forward > 1.0f) forward = 1.0f;
    if (forward < -1.0f) forward = -1.0f;
    if (!isfinite(lateral) || !isfinite(vertical) || !isfinite(forward)) return;

    float itd = HRTF_MAX_ITD_FRAMES * lateral;
    if (itd > HRTF_MAX_ITD_FRAMES) itd = HRTF_MAX_ITD_FRAMES;
    if (itd < -HRTF_MAX_ITD_FRAMES) itd = -HRTF_MAX_ITD_FRAMES;
    if (itd > 0.0f) p->delay_l = itd;      /* source on right: left ear later */
    else if (itd < 0.0f) p->delay_r = -itd;

    float shadow_l = lateral > 0.0f ? lateral : 0.0f;
    float shadow_r = lateral < 0.0f ? -lateral : 0.0f;
    float rear = forward < 0.0f ? -forward : 0.0f;
    float below = vertical < 0.0f ? -vertical : 0.0f;
    float extra = 0.45f * rear + 0.15f * below;
    if (extra > 0.7f) extra = 0.7f;

    p->gain_l = 1.0f - 0.45f * shadow_l;
    p->gain_r = 1.0f - 0.45f * shadow_r;
    float amt_l = shadow_l + extra * (1.0f - shadow_l);
    float amt_r = shadow_r + extra * (1.0f - shadow_r);
    if (amt_l > 0.95f) amt_l = 0.95f;
    if (amt_r > 0.95f) amt_r = 0.95f;
    p->lp_l = 1.0f - 0.85f * amt_l;
    p->lp_r = 1.0f - 0.85f * amt_r;
}

static float hrtf_delay_read(const float *buf, uint32_t pos, float delay) {
    if (!(delay > 0.0f) || !isfinite(delay)) delay = 0.0f;
    if (delay > (float)(HRTF_DELAY_SIZE - 2)) delay = (float)(HRTF_DELAY_SIZE - 2);
    uint32_t i = (uint32_t)delay;
    float frac = delay - (float)i;
    float a = buf[(pos - i) & HRTF_DELAY_MASK];
    float b = buf[(pos - i - 1u) & HRTF_DELAY_MASK];
    return a + (b - a) * frac;
}

static void hrtf_process_sample(HrtfState *h, const HrtfParams *p, float x,
                                float *out_l, float *out_r) {
    if (!isfinite(x)) x = 0.0f;
    if (!h->primed) {
        h->delay_l = p->delay_l; h->delay_r = p->delay_r;
        h->gain_l = p->gain_l; h->gain_r = p->gain_r;
        h->lp_l = p->lp_l; h->lp_r = p->lp_r;
        h->primed = 1;
    } else {
        const float a = 0.02f;
        h->delay_l += (p->delay_l - h->delay_l) * a;
        h->delay_r += (p->delay_r - h->delay_r) * a;
        h->gain_l += (p->gain_l - h->gain_l) * a;
        h->gain_r += (p->gain_r - h->gain_r) * a;
        h->lp_l += (p->lp_l - h->lp_l) * a;
        h->lp_r += (p->lp_r - h->lp_r) * a;
    }
    uint32_t pos = h->pos;
    h->buf_l[pos] = x;
    h->buf_r[pos] = x;
    float dl = hrtf_delay_read(h->buf_l, pos, h->delay_l);
    float dr = hrtf_delay_read(h->buf_r, pos, h->delay_r);
    h->lp_state_l += h->lp_l * (dl - h->lp_state_l);
    h->lp_state_r += h->lp_r * (dr - h->lp_state_r);
    if (!isfinite(h->lp_state_l)) h->lp_state_l = 0.0f;
    if (!isfinite(h->lp_state_r)) h->lp_state_r = 0.0f;
    float yl = h->lp_state_l * h->gain_l;
    float yr = h->lp_state_r * h->gain_r;
    *out_l = isfinite(yl) ? yl : 0.0f;
    *out_r = isfinite(yr) ? yr : 0.0f;
    h->pos = (pos + 1u) & HRTF_DELAY_MASK;
}

static float source_gain(const Source *s) {
    int32_t model = source_model(s);
    float att = 1.0f;
    if (model != AL_NONE) {
        float dx, dy, dz;
        if (s->relative) {
            dx = s->pos[0]; dy = s->pos[1]; dz = s->pos[2];
        } else {
            dx = s->pos[0] - g_listener_pos[0];
            dy = s->pos[1] - g_listener_pos[1];
            dz = s->pos[2] - g_listener_pos[2];
        }
        float d = sqrtf(dx * dx + dy * dy + dz * dz);
        float ref = s->ref_dist;
        float roll = s->rolloff < 0.0f ? 0.0f : s->rolloff;
        float maxd = s->max_dist;
        switch (model) {
        case AL_INVERSE_DISTANCE:
        case AL_INVERSE_DISTANCE_CLAMPED:
            if (ref <= 0.0f || roll <= 0.0f) { att = 1.0f; break; }
            if (d < ref) d = ref;
            if (model == AL_INVERSE_DISTANCE_CLAMPED && d > maxd) d = maxd;
            att = ref / (ref + roll * (d - ref));
            break;
        case AL_LINEAR_DISTANCE:
        case AL_LINEAR_DISTANCE_CLAMPED:
            if (d < ref) d = ref;
            if (model == AL_LINEAR_DISTANCE_CLAMPED && d > maxd) d = maxd;
            if (maxd > ref)
                att = 1.0f - roll * (d - ref) / (maxd - ref);
            else if (maxd < ref)
                att = d <= ref ? 1.0f : 0.0f;
            else
                att = d <= ref ? 1.0f : 0.0f;
            break;
        case AL_EXPONENT_DISTANCE:
        case AL_EXPONENT_DISTANCE_CLAMPED:
            if (ref <= 0.0f || d <= 0.0f) { att = 1.0f; break; }
            if (d < ref) d = ref;
            if (model == AL_EXPONENT_DISTANCE_CLAMPED && d > maxd) d = maxd;
            att = powf(d / ref, -roll);
            break;
        default:
            att = 1.0f;
            break;
        }
        att = clamp01(att);
        att *= source_cone_gain(s, -dx, -dy, -dz);
        att = clamp01(att);
    }
    return att;
}

/* ---- software mixer ---- */
static void mix_block(int16_t *out, int frames) {
    float mix_l[MIX_FRAMES];
    float mix_r[MIX_FRAMES];
    if (frames > MIX_FRAMES) frames = MIX_FRAMES;
    if (frames <= 0) return;
    for (int i = 0; i < frames; i++) { mix_l[i] = 0.0f; mix_r[i] = 0.0f; }

    for (int si = 0; si < MAX_SOURCES; si++) {
        Source *s = &g_sources[si];
        if (!s->in_use || s->state != AL_PLAYING) continue;
        float gain = s->gain * g_listener_gain * source_gain(s);
        if (!isfinite(gain)) gain = 0.0f;
        float pan_l, pan_r;
        source_pan(s, &pan_l, &pan_r);
        HrtfParams hrtf_p;
        int hrtf_ready = 0;
        int emitted = 0;
        int transitions = 0;
        while (emitted < frames && s->state == AL_PLAYING && transitions < QUEUE_MAX + 4) {
            Buffer *b = source_current_buffer(s);
            if (!b || b->frames == 0) {
                if (b && b->frames == 0) {
                    s->cursor = (double)b->frames;
                    transitions++;
                    if (!source_advance(s)) break;
                    continue;
                }
                s->state = AL_STOPPED;
                break;
            }
            int mono = (b->channels == 1);
            int use_hrtf = 0;
            if (mono && g_hrtf_enabled && source_model(s) != AL_NONE) {
                if (!hrtf_ready) {
                    hrtf_source_params(s, &hrtf_p);
                    hrtf_ready = 1;
                }
                use_hrtf = 1;
            }
            float gl = gain * (mono ? (use_hrtf ? 1.0f : pan_l) : 1.0f);
            float gr = gain * (mono ? (use_hrtf ? 1.0f : pan_r) : 1.0f);
            double step = (double)b->rate / (double)MIX_RATE * (double)s->pitch;
            if (!(step > 0.0) || !isfinite(step)) step = 1.0e-6;
            double cursor = s->cursor;
            if (!isfinite(cursor) || cursor < 0.0) cursor = 0.0;
            double bframes = (double)b->frames;
            int inner_broke = 0;
            while (emitted < frames) {
                if (cursor >= bframes) {
                    s->cursor = cursor;
                    transitions++;
                    if (!source_advance(s)) { inner_broke = 1; break; }
                    inner_broke = 1;
                    break;
                }
                int32_t i0 = (int32_t)cursor;
                float frac = (float)(cursor - (double)i0);
                float l0, r0, l1, r1;
                buffer_frame_at(b, i0, &l0, &r0);
                if (i0 + 1 < (int32_t)b->frames) {
                    buffer_frame_at(b, i0 + 1, &l1, &r1);
                } else if (!s->static_buffer) {
                    const Buffer *nb = queued_next_buffer(s);
                    if (nb && nb->frames > 0 && nb->pcm)
                        buffer_frame_at(nb, 0, &l1, &r1);
                    else if (s->loop)
                        buffer_frame_at(b, 0, &l1, &r1);
                    else {
                        l1 = l0;
                        r1 = r0;
                    }
                } else if (s->loop) {
                    buffer_frame_at(b, 0, &l1, &r1);
                } else {
                    l1 = l0;
                    r1 = r0;
                }
                if (use_hrtf) {
                    float m = l0 + (l1 - l0) * frac;
                    float hl, hr;
                    hrtf_process_sample(&s->hrtf, &hrtf_p, m * gain, &hl, &hr);
                    mix_l[emitted] += hl;
                    mix_r[emitted] += hr;
                } else {
                    float sl = (l0 + (l1 - l0) * frac) * gl;
                    float sr = (r0 + (r1 - r0) * frac) * gr;
                    mix_l[emitted] += sl;
                    mix_r[emitted] += sr;
                }
                emitted++;
                cursor += step;
            }
            if (!inner_broke) {
                s->cursor = cursor;
                break;
            }
            if (s->state != AL_PLAYING) break;
        }
    }

    for (int i = 0; i < frames; i++) {
        float vl = mix_l[i];
        float vr = mix_r[i];
        if (!isfinite(vl)) vl = 0.0f;
        else if (vl > 32767.0f) vl = 32767.0f;
        else if (vl < -32768.0f) vl = -32768.0f;
        if (!isfinite(vr)) vr = 0.0f;
        else if (vr > 32767.0f) vr = 32767.0f;
        else if (vr < -32768.0f) vr = -32768.0f;
        int32_t il = (int32_t)(vl >= 0.0f ? vl + 0.5f : vl - 0.5f);
        int32_t ir = (int32_t)(vr >= 0.0f ? vr + 0.5f : vr - 0.5f);
        out[i * 2] = (int16_t)il;
        out[i * 2 + 1] = (int16_t)ir;
    }
}

/* ---- PS4 sceAudioOut backend ---- */
/* sceAudioOutOutput returns the accepted sample count on success (512 for a
 * 512-frame block), so only negative values are errors. Treating the positive
 * success value as an error and sleeping 10 ms per block starves the port and
 * produces periodic 256-frame silent gaps (audible music clicks). */
static int audio_output_error(int32_t rc) {
    return rc < 0;
}

#ifndef OPENAL_HOST_TEST
static void *audio_thread(void *arg) {
    (void)arg;
    // The mixer must feed sceAudioOut a 512-frame block every ~10.7 ms. At the
    // default thread priority it is starved during heavy render/GC frames
    // (FPS drops), causing audible crackle/distortion. Run the mixer at the
    // highest FIFO priority so it preempts the render thread only for the short
    // mix+submit window and then blocks in sceAudioOutOutput again.
    int32_t prc = scePthreadSetprio(scePthreadSelf(),
                                    ORBIS_KERNEL_PRIO_FIFO_HIGHEST);
    slog("[openal] mixer thread prio rc=0x%08x\n", (unsigned)prc);
    int16_t block[MIX_FRAMES * 2];
    int failures = 0;
    for (;;) {
        state_lock();
        if (!g_context)
            memset(block, 0, sizeof block);
        else
            mix_block(block, MIX_FRAMES);
        state_unlock();
        int32_t rc = sceAudioOutOutput(g_audio_port, block);
        if (audio_output_error(rc)) {
            if (failures < 8)
                slog("[openal] sceAudioOutOutput rc=0x%08x\n", (unsigned)rc);
            failures++;
            sceKernelUsleep(10000);
        } else {
            failures = 0;
        }
    }
    return NULL;
}
#endif

static void audio_backend_start(void) {
    if (g_backend_started) return;
#ifndef OPENAL_HOST_TEST
    slog("[openal] backend start\n");
    int32_t rc = sceUserServiceInitialize(NULL);
    slog("[openal] sceUserServiceInitialize rc=0x%08x\n", (unsigned)rc);
    rc = sceAudioOutInit();
    slog("[openal] sceAudioOutInit rc=0x%08x\n", (unsigned)rc);
    if (rc != 0 && (uint32_t)rc != 0x8026000Eu) {
        slog("[openal] audio init failed, staying silent\n");
        return;
    }
    int32_t port = sceAudioOutOpen(ORBIS_USER_SERVICE_USER_ID_SYSTEM,
                                   ORBIS_AUDIO_OUT_PORT_TYPE_MAIN, 0,
                                   MIX_FRAMES, MIX_RATE,
                                   ORBIS_AUDIO_OUT_PARAM_FORMAT_S16_STEREO);
    slog("[openal] sceAudioOutOpen(512,48000,S16_STEREO) rc=0x%08x\n", (unsigned)port);
    if (port < 0) {
        slog("[openal] audio open failed, staying silent\n");
        return;
    }
    int32_t vol[8];
    for (int i = 0; i < 8; i++) vol[i] = 32768;
    int32_t vrc = sceAudioOutSetVolume(port, 0xFF, vol);
    slog("[openal] sceAudioOutSetVolume rc=0x%08x\n", (unsigned)vrc);
    g_audio_port = port;
    OrbisPthread tid;
    rc = scePthreadCreate(&tid, NULL, audio_thread, NULL, "openal-mix");
    if (rc != 0) {
        slog("[openal] scePthreadCreate rc=0x%08x\n", (unsigned)rc);
        int32_t crc = sceAudioOutClose(port);
        if (crc != 0)
            slog("[openal] sceAudioOutClose rc=0x%08x\n", (unsigned)crc);
        g_audio_port = -1;
        return;
    }
    g_backend_started = 1;
    slog("[openal] mixer thread started port=0x%08x\n", (unsigned)port);
#else
    g_backend_started = 1;
#endif
}

/* ---- ALC ---- */
void *alcOpenDevice(const char *spec) {
    (void)spec;
    state_lock();
    audio_backend_start();
    state_unlock();
    return (void *)&g_backend_started;
}

int alcCloseDevice(void *dev) {
    (void)dev;
    return AL_TRUE;
}

/* Parse an ALC context attribute list (key/value pairs terminated by 0).
 * HRTF stays disabled unless ALC_HRTF_SOFT is explicitly AL_TRUE. */
static void alc_apply_context_attrs(const int *attrs) {
    int hrtf = 0;
    int hrtf_id = 0;
    int limiter = 1;
    if (attrs) {
        for (int i = 0; i < 64; i += 2) {
            int key = attrs[i];
            if (key == 0) break;
            int val = attrs[i + 1];
            switch (key) {
            case ALC_HRTF_SOFT:
                if (val == AL_TRUE) hrtf = 1;
                else if (val == AL_FALSE) hrtf = 0;
                else alc_error(AL_INVALID_VALUE);
                break;
            case ALC_HRTF_ID_SOFT:
                if (val == ALC_DONT_CARE_SOFT) {
                    hrtf_id = 0;
                } else if (val >= 0 && val < HRTF_SPECIFIER_COUNT) {
                    hrtf_id = val;
                } else {
                    alc_error(AL_INVALID_VALUE);
                }
                break;
            case ALC_OUTPUT_LIMITER_SOFT:
                limiter = val ? 1 : 0;
                break;
            default:
                break;
            }
        }
    }
    g_hrtf_id = hrtf_id;
    g_hrtf_enabled = hrtf;
    g_output_limiter = limiter;
    hrtf_reset_all();
}

void *alcCreateContext(void *dev, const int *attrs) {
    (void)dev;
    state_lock();
    alc_apply_context_attrs(attrs);
    g_context = (void *)&g_context;
    state_unlock();
    return g_context;
}

int alcMakeContextCurrent(void *ctx) {
    state_lock();
    g_context = ctx;
    state_unlock();
    return AL_TRUE;
}

void alcProcessContext(void *ctx) { (void)ctx; }
void alcSuspendContext(void *ctx) { (void)ctx; }

void alcDestroyContext(void *ctx) {
    state_lock();
    if (g_context == ctx) g_context = NULL;
    state_unlock();
}

void *alcGetCurrentContext(void) {
    state_lock();
    void *ctx = g_context;
    state_unlock();
    return ctx;
}

void *alcGetContextsDevice(void *ctx) {
    (void)ctx;
    return (void *)&g_backend_started;
}

int alcIsExtensionPresent(void *dev, const char *name) {
    (void)dev;
    if (!name) return AL_FALSE;
    return strcmp(name, "ALC_SOFT_HRTF") == 0 ||
           strcmp(name, "ALC_SOFT_system_events") == 0
               ? AL_TRUE
               : AL_FALSE;
}

void *alcGetProcAddress(void *dev, const char *name) {
    (void)dev;
    return name ? find_sym(name) : NULL;
}

void *alcGetProcAddress2(void *dev, const char *name) {
    (void)dev;
    return name ? find_sym(name) : NULL;
}

int alcGetEnumValue(void *dev, const char *name) {
    (void)dev; (void)name;
    return 0;
}

int alcGetError(void *dev) {
    (void)dev;
    state_lock();
    int32_t e = g_alc_error;
    g_alc_error = AL_NO_ERROR;
    state_unlock();
    return e;
}

const char *alcGetString(void *dev, int param) {
    (void)dev;
    switch (param) {
    case ALC_EXTENSIONS:
        return "ALC_SOFT_HRTF ALC_SOFT_system_events";
    case ALC_DEFAULT_DEVICE_SPECIFIER:
    case ALC_DEVICE_SPECIFIER:
    case 4114: /* ALC_DEFAULT_ALL_DEVICES_SPECIFIER */
    case ALC_ALL_DEVICES_SPECIFIER:
        return "PS4 Audio";
    default:
        return NULL;
    }
}

int alcReopenDeviceSOFT(void *dev, const char *name, const int *attrs) {
    (void)name;
    (void)attrs;
    if (!dev) return AL_FALSE;
    /* Single PS4 audio backend: keep the existing output device. */
    return AL_TRUE;
}

/* ALC_SOFT_system_events hooks for LWJGL 3.4.1's CallbackDeviceTracker.
 * Report events as unsupported so Minecraft falls back to its polling
 * tracker; the entry points must still exist or LWJGL capability calls
 * dereference a null function pointer. */
int alcEventIsSupportedSOFT(int event_type, int device_type) {
    (void)event_type;
    (void)device_type;
    return 6618; /* ALC_EVENT_NOT_SUPPORTED_SOFT */
}

int alcEventControlSOFT(int count, const int *events, int enable) {
    (void)count;
    (void)events;
    (void)enable;
    return AL_FALSE;
}

void alcEventCallbackSOFT(void *callback, void *userptr) {
    (void)callback;
    (void)userptr;
}

const char *alcGetStringiSOFT(void *dev, int param, int index) {
    (void)dev;
    if (param == ALC_HRTF_SPECIFIER_SOFT) {
        if (index >= 0 && index < HRTF_SPECIFIER_COUNT)
            return HRTF_SPECIFIER_NAME;
        state_lock();
        alc_error(AL_INVALID_VALUE);
        state_unlock();
        return NULL;
    }
    state_lock();
    alc_error(AL_INVALID_ENUM);
    state_unlock();
    return NULL;
}

int alcResetDeviceSOFT(void *dev, const int *attrs) {
    (void)dev;
    state_lock();
    alc_apply_context_attrs(attrs);
    state_unlock();
    return AL_TRUE;
}

static int32_t alc_query_int(int param) {
    switch (param) {
    case ALC_MAJOR_VERSION: return 1;
    case ALC_MINOR_VERSION: return 1;
    case ALC_ATTRIBUTES_SIZE: return 2;
    case ALC_MONO_SOURCES: return 32;
    case 4113: /* ALC_STEREO_SOURCES */
    case 787:  /* ALC_CONNECTED */
        return 1;
    case ALC_NUM_HRTF_SPECIFIERS_SOFT:
        return HRTF_SPECIFIER_COUNT;
    case ALC_HRTF_SOFT:
        return g_hrtf_enabled ? AL_TRUE : AL_FALSE;
    case ALC_HRTF_STATUS_SOFT:
        return g_hrtf_enabled ? ALC_HRTF_ENABLED_SOFT : ALC_HRTF_DISABLED_SOFT;
    case ALC_HRTF_ID_SOFT:
        return g_hrtf_id;
    case ALC_OUTPUT_LIMITER_SOFT:
        return g_output_limiter ? AL_TRUE : AL_FALSE;
    default:
        return 0;
    }
}

void alcGetIntegerv(void *dev, int param, int size, int *values) {
    (void)dev;
    if (!values || size < 1) return;
    if (param == ALC_ALL_ATTRIBUTES) {
        values[0] = ALC_MONO_SOURCES;
        if (size > 1) values[1] = 32;
        return;
    }
    state_lock();
    values[0] = alc_query_int(param);
    state_unlock();
}

/* ---- AL global state ---- */
int alGetError(void) {
    state_lock();
    int32_t e = g_al_error;
    g_al_error = AL_NO_ERROR;
    state_unlock();
    return e;
}

void alEnable(int cap) {
    state_lock();
    if (cap == AL_SOURCE_DISTANCE_MODEL) g_distance_model_enabled = 1;
    else al_error(AL_INVALID_ENUM);
    state_unlock();
}

void alDisable(int cap) {
    state_lock();
    if (cap == AL_SOURCE_DISTANCE_MODEL) g_distance_model_enabled = 0;
    else al_error(AL_INVALID_ENUM);
    state_unlock();
}

int alIsEnabled(int cap) {
    state_lock();
    int r;
    if (cap == AL_SOURCE_DISTANCE_MODEL) r = g_distance_model_enabled ? AL_TRUE : AL_FALSE;
    else { al_error(AL_INVALID_ENUM); r = AL_FALSE; }
    state_unlock();
    return r;
}

int alGetBoolean(int p) {
    (void)p;
    return AL_FALSE;
}

int alGetInteger(int p) {
    state_lock();
    int32_t v = 0;
    switch (p) {
    case 0xC000: v = (int32_t)g_doppler_factor; break; /* AL_DOPPLER_FACTOR */
    case 0xC001: v = (int32_t)g_doppler_velocity; break; /* AL_DOPPLER_VELOCITY */
    case 0xC003: v = (int32_t)g_doppler_velocity; break; /* AL_SPEED_OF_SOUND */
    default: v = 0; break;
    }
    state_unlock();
    return v;
}

float alGetFloat(int p) {
    state_lock();
    float v = 0.0f;
    switch (p) {
    case 0xC000: v = g_doppler_factor; break;
    case 0xC001: v = g_doppler_velocity; break;
    case 0xC003: v = g_doppler_velocity; break;
    default: v = 0.0f; break;
    }
    state_unlock();
    return v;
}

double alGetDouble(int p) {
    return (double)alGetFloat(p);
}

void alGetBooleanv(int p, int *v) {
    (void)p;
    if (v) v[0] = AL_FALSE;
}

void alGetIntegerv(int p, int *v) {
    if (!v) return;
    if (p == 0x1002) { /* AL_DISTANCE_MODEL */
        state_lock();
        v[0] = g_distance_model;
        state_unlock();
    } else {
        v[0] = alGetInteger(p);
    }
}

void alGetFloatv(int p, float *v) {
    if (v) v[0] = alGetFloat(p);
}

void alGetDoublev(int p, double *v) {
    if (v) v[0] = alGetDouble(p);
}

const char *alGetString(int param) {
    switch (param) {
    case 0xB002: return "1.1"; /* AL_VERSION */
    case 0xB001: return "tessel"; /* AL_VENDOR */
    case 0xB003: return "tessel"; /* AL_RENDERER */
    case 0xB004: return "AL_EXT_source_distance_model AL_EXT_LINEAR_DISTANCE"; /* AL_EXTENSIONS */
    default: return "";
    }
}

void alDistanceModel(int m) {
    state_lock();
    if (m == AL_NONE || (m >= AL_INVERSE_DISTANCE && m <= AL_EXPONENT_DISTANCE_CLAMPED))
        g_distance_model = m;
    else
        al_error(AL_INVALID_VALUE);
    state_unlock();
}

void alDopplerFactor(float f) {
    if (!isfinite(f) || f < 0.0f) { state_lock(); al_error(AL_INVALID_VALUE); state_unlock(); return; }
    state_lock();
    g_doppler_factor = f;
    state_unlock();
}

void alDopplerVelocity(float f) {
    if (!isfinite(f) || f <= 0.0f) { state_lock(); al_error(AL_INVALID_VALUE); state_unlock(); return; }
    state_lock();
    g_doppler_velocity = f;
    state_unlock();
}

/* ---- listener ---- */
void alListenerf(int p, float v) {
    state_lock();
    if (p == AL_GAIN) {
        if (isfinite(v) && v >= 0.0f) g_listener_gain = v;
        else al_error(AL_INVALID_VALUE);
    } else {
        al_error(AL_INVALID_ENUM);
    }
    state_unlock();
}

void alListeneri(int p, int v) {
    (void)p; (void)v;
    state_lock();
    al_error(AL_INVALID_ENUM);
    state_unlock();
}

void alListener3f(int p, float x, float y, float z) {
    state_lock();
    if (p == AL_POSITION) {
        if (isfinite(x) && isfinite(y) && isfinite(z)) {
            g_listener_pos[0] = x; g_listener_pos[1] = y; g_listener_pos[2] = z;
        } else {
            al_error(AL_INVALID_VALUE);
        }
    } else if (p == AL_VELOCITY) {
        if (isfinite(x) && isfinite(y) && isfinite(z)) {
            g_listener_vel[0] = x; g_listener_vel[1] = y; g_listener_vel[2] = z;
        } else {
            al_error(AL_INVALID_VALUE);
        }
    } else {
        al_error(AL_INVALID_ENUM);
    }
    state_unlock();
}

void alListenerfv(int p, const float *v) {
    if (!v) { state_lock(); al_error(AL_INVALID_VALUE); state_unlock(); return; }
    state_lock();
    if (p == AL_POSITION) {
        if (isfinite(v[0]) && isfinite(v[1]) && isfinite(v[2])) {
            g_listener_pos[0] = v[0]; g_listener_pos[1] = v[1]; g_listener_pos[2] = v[2];
        } else {
            al_error(AL_INVALID_VALUE);
        }
    } else if (p == AL_VELOCITY) {
        if (isfinite(v[0]) && isfinite(v[1]) && isfinite(v[2])) {
            g_listener_vel[0] = v[0]; g_listener_vel[1] = v[1]; g_listener_vel[2] = v[2];
        } else {
            al_error(AL_INVALID_VALUE);
        }
    } else if (p == AL_ORIENTATION) {
        int finite = 1;
        for (int i = 0; i < 6; i++)
            if (!isfinite(v[i])) finite = 0;
        if (finite) {
            for (int i = 0; i < 6; i++) g_listener_orient[i] = v[i];
        } else {
            al_error(AL_INVALID_VALUE);
        }
    } else if (p == AL_GAIN) {
        if (isfinite(v[0]) && v[0] >= 0.0f) g_listener_gain = v[0];
        else al_error(AL_INVALID_VALUE);
    } else {
        al_error(AL_INVALID_ENUM);
    }
    state_unlock();
}

void alListener3i(int p, int x, int y, int z) {
    alListener3f(p, (float)x, (float)y, (float)z);
}

void alListeneriv(int p, const int *v) {
    if (!v) { state_lock(); al_error(AL_INVALID_VALUE); state_unlock(); return; }
    if (p == AL_POSITION || p == AL_VELOCITY)
        alListener3f(p, (float)v[0], (float)v[1], (float)v[2]);
    else { state_lock(); al_error(AL_INVALID_ENUM); state_unlock(); }
}

void alGetListenerf(int p, float *v) {
    if (!v) return;
    state_lock();
    if (p == AL_GAIN) v[0] = g_listener_gain;
    else { v[0] = 0.0f; al_error(AL_INVALID_ENUM); }
    state_unlock();
}

void alGetListeneri(int p, int *v) {
    (void)p;
    if (v) *v = 0;
}

void alGetListener3f(int p, float *x, float *y, float *z) {
    state_lock();
    if (p == AL_POSITION) {
        if (x) *x = g_listener_pos[0];
        if (y) *y = g_listener_pos[1];
        if (z) *z = g_listener_pos[2];
    } else if (p == AL_VELOCITY) {
        if (x) *x = g_listener_vel[0];
        if (y) *y = g_listener_vel[1];
        if (z) *z = g_listener_vel[2];
    } else {
        if (x) *x = 0.0f;
        if (y) *y = 0.0f;
        if (z) *z = 0.0f;
        al_error(AL_INVALID_ENUM);
    }
    state_unlock();
}

void alGetListener3i(int p, int *x, int *y, int *z) {
    float fx = 0.0f, fy = 0.0f, fz = 0.0f;
    alGetListener3f(p, &fx, &fy, &fz);
    if (x) *x = (int)fx;
    if (y) *y = (int)fy;
    if (z) *z = (int)fz;
}

void alGetListenerfv(int p, float *v) {
    if (!v) return;
    state_lock();
    if (p == AL_POSITION) {
        for (int i = 0; i < 3; i++) v[i] = g_listener_pos[i];
    } else if (p == AL_VELOCITY) {
        for (int i = 0; i < 3; i++) v[i] = g_listener_vel[i];
    } else if (p == AL_ORIENTATION) {
        for (int i = 0; i < 6; i++) v[i] = g_listener_orient[i];
    } else if (p == AL_GAIN) {
        v[0] = g_listener_gain;
    } else {
        al_error(AL_INVALID_ENUM);
    }
    state_unlock();
}

void alGetListeneriv(int p, int *v) {
    if (!v) return;
    float f[6] = {0};
    alGetListenerfv(p, f);
    int n = (p == AL_ORIENTATION) ? 6 : (p == AL_GAIN ? 1 : 3);
    for (int i = 0; i < n; i++) v[i] = (int)f[i];
}

/* ---- sources ---- */
static void source_init(Source *s) {
    memset(s, 0, sizeof *s);
    s->in_use = 1;
    s->state = AL_INITIAL;
    s->distance_model = -1;
    s->pitch = 1.0f;
    s->gain = 1.0f;
    s->cone_inner = 360.0f;
    s->cone_outer = 360.0f;
    s->cone_outer_gain = 0.0f;
    s->ref_dist = 1.0f;
    s->rolloff = 1.0f;
    s->max_dist = FLT_MAX;
}

/* Minecraft probes AL_SOURCE_STATE on a newly allocated or reused channel and
 * drops it if it already reports AL_STOPPED before the async sound buffer has
 * loaded. Setting up a stopped source for a new play marks it AL_INITIAL (as a
 * fresh OpenAL source is); the state only becomes AL_STOPPED once it has
 * actually played or been stopped. */
static void source_prepare(Source *s) {
    if (s->state == AL_STOPPED) s->state = AL_INITIAL;
}

static void source_release_buffers(Source *s) {
    if (s->static_buffer) {
        buffer_unref(s->static_buffer);
        s->static_buffer = 0;
    }
    for (int i = 0; i < s->q_total; i++) {
        int32_t idx = (s->q_head + i) % QUEUE_MAX;
        int32_t id = s->q_ids[idx];
        if (id) buffer_unref(id);
    }
    s->q_head = 0;
    s->q_total = 0;
    s->q_processed = 0;
}

static void source_play_id(int32_t id) {
    if (!source_valid(id)) { al_error(AL_INVALID_NAME); return; }
    Source *s = &g_sources[id - 1];
    if (s->state == AL_PLAYING) return;
    if (s->state == AL_PAUSED) { s->state = AL_PLAYING; return; }
    hrtf_state_reset(s);
    if (s->static_buffer) {
        Buffer *b = buffer_get(s->static_buffer);
        if (!b || !b->pcm || b->frames == 0) {
            al_error(AL_INVALID_OPERATION);
            return;
        }
        s->cursor = 0.0;
        s->state = AL_PLAYING;
        return;
    }
    if (s->q_total <= 0) {
        al_error(AL_INVALID_OPERATION);
        return;
    }
    s->q_processed = 0;
    s->cursor = 0.0;
    s->state = AL_PLAYING;
}

static void source_stop_id(int32_t id) {
    if (!source_valid(id)) { al_error(AL_INVALID_NAME); return; }
    Source *s = &g_sources[id - 1];
    s->state = AL_STOPPED;
    s->cursor = 0.0;
    if (!s->static_buffer) s->q_processed = s->q_total;
    hrtf_state_reset(s);
}

static void source_pause_id(int32_t id) {
    if (!source_valid(id)) { al_error(AL_INVALID_NAME); return; }
    Source *s = &g_sources[id - 1];
    if (s->state == AL_PLAYING) s->state = AL_PAUSED;
}

static void source_rewind_id(int32_t id) {
    if (!source_valid(id)) { al_error(AL_INVALID_NAME); return; }
    Source *s = &g_sources[id - 1];
    s->state = AL_INITIAL;
    s->cursor = 0.0;
    if (!s->static_buffer) s->q_processed = 0;
    hrtf_state_reset(s);
}

static void source_delete_id(int32_t id) {
    if (!source_valid(id)) { al_error(AL_INVALID_NAME); return; }
    Source *s = &g_sources[id - 1];
    source_release_buffers(s);
    memset(s, 0, sizeof *s);
}

void alGenSources(int n, int *ids) {
    if (n < 0) { state_lock(); al_error(AL_INVALID_VALUE); state_unlock(); return; }
    if (!ids) return;
    state_lock();
    for (int i = 0; i < n; i++) {
        int32_t id = 0;
        for (int j = 0; j < MAX_SOURCES; j++) {
            if (!g_sources[j].in_use) { source_init(&g_sources[j]); id = j + 1; break; }
        }
        if (!id) al_error(AL_OUT_OF_MEMORY);
        ids[i] = id;
    }
    state_unlock();
}

void alDeleteSources(int n, const int *ids) {
    if (n < 0) { state_lock(); al_error(AL_INVALID_VALUE); state_unlock(); return; }
    if (!ids) return;
    state_lock();
    for (int i = 0; i < n; i++) source_delete_id(ids[i]);
    state_unlock();
}

int alIsSource(int id) {
    state_lock();
    int r = source_valid(id) ? AL_TRUE : AL_FALSE;
    state_unlock();
    return r;
}

void alSourcef(int sid, int p, float v) {
    state_lock();
    if (!source_valid(sid)) { al_error(AL_INVALID_NAME); state_unlock(); return; }
    Source *s = &g_sources[sid - 1];
    source_prepare(s);
    switch (p) {
    case AL_PITCH: if (isfinite(v) && v > 0.0f) s->pitch = v; else al_error(AL_INVALID_VALUE); break;
    case AL_GAIN: if (isfinite(v) && v >= 0.0f) s->gain = v; else al_error(AL_INVALID_VALUE); break;
    case AL_CONE_INNER_ANGLE: if (isfinite(v)) s->cone_inner = v; else al_error(AL_INVALID_VALUE); break;
    case AL_CONE_OUTER_ANGLE: if (isfinite(v)) s->cone_outer = v; else al_error(AL_INVALID_VALUE); break;
    case AL_CONE_OUTER_GAIN: if (isfinite(v) && v >= 0.0f) s->cone_outer_gain = v; else al_error(AL_INVALID_VALUE); break;
    case AL_REFERENCE_DISTANCE: if (isfinite(v) && v >= 0.0f) s->ref_dist = v; else al_error(AL_INVALID_VALUE); break;
    case AL_ROLLOFF_FACTOR: if (isfinite(v) && v >= 0.0f) s->rolloff = v; else al_error(AL_INVALID_VALUE); break;
    case AL_MAX_DISTANCE: if (isfinite(v) && v >= 0.0f) s->max_dist = v; else al_error(AL_INVALID_VALUE); break;
    default: al_error(AL_INVALID_ENUM); break;
    }
    state_unlock();
}

void alSource3f(int sid, int p, float x, float y, float z) {
    state_lock();
    if (!source_valid(sid)) { al_error(AL_INVALID_NAME); state_unlock(); return; }
    Source *s = &g_sources[sid - 1];
    source_prepare(s);
    if (p == AL_POSITION) {
        if (isfinite(x) && isfinite(y) && isfinite(z)) {
            s->pos[0] = x; s->pos[1] = y; s->pos[2] = z;
        } else {
            al_error(AL_INVALID_VALUE);
        }
    } else if (p == AL_VELOCITY) {
        if (isfinite(x) && isfinite(y) && isfinite(z)) {
            s->vel[0] = x; s->vel[1] = y; s->vel[2] = z;
        } else {
            al_error(AL_INVALID_VALUE);
        }
    } else if (p == AL_DIRECTION) {
        if (isfinite(x) && isfinite(y) && isfinite(z)) {
            s->direction[0] = x; s->direction[1] = y; s->direction[2] = z;
        } else {
            al_error(AL_INVALID_VALUE);
        }
    } else {
        al_error(AL_INVALID_ENUM);
    }
    state_unlock();
}

void alSourcefv(int sid, int p, const float *v) {
    if (!v) { state_lock(); al_error(AL_INVALID_VALUE); state_unlock(); return; }
    state_lock();
    if (!source_valid(sid)) { al_error(AL_INVALID_NAME); state_unlock(); return; }
    Source *s = &g_sources[sid - 1];
    source_prepare(s);
    if (p == AL_POSITION) {
        if (isfinite(v[0]) && isfinite(v[1]) && isfinite(v[2])) {
            s->pos[0] = v[0]; s->pos[1] = v[1]; s->pos[2] = v[2];
        } else {
            al_error(AL_INVALID_VALUE);
        }
    } else if (p == AL_VELOCITY) {
        if (isfinite(v[0]) && isfinite(v[1]) && isfinite(v[2])) {
            s->vel[0] = v[0]; s->vel[1] = v[1]; s->vel[2] = v[2];
        } else {
            al_error(AL_INVALID_VALUE);
        }
    } else if (p == AL_DIRECTION) {
        if (isfinite(v[0]) && isfinite(v[1]) && isfinite(v[2])) {
            s->direction[0] = v[0]; s->direction[1] = v[1]; s->direction[2] = v[2];
        } else {
            al_error(AL_INVALID_VALUE);
        }
    } else if (p == AL_GAIN) {
        float g = v[0];
        if (isfinite(g) && g >= 0.0f) s->gain = g; else al_error(AL_INVALID_VALUE);
    } else if (p == AL_PITCH) {
        float g = v[0];
        if (isfinite(g) && g > 0.0f) s->pitch = g; else al_error(AL_INVALID_VALUE);
    } else if (p == AL_CONE_INNER_ANGLE) {
        if (isfinite(v[0])) s->cone_inner = v[0]; else al_error(AL_INVALID_VALUE);
    } else if (p == AL_CONE_OUTER_ANGLE) {
        if (isfinite(v[0])) s->cone_outer = v[0]; else al_error(AL_INVALID_VALUE);
    } else if (p == AL_CONE_OUTER_GAIN) {
        if (isfinite(v[0]) && v[0] >= 0.0f) s->cone_outer_gain = v[0]; else al_error(AL_INVALID_VALUE);
    } else if (p == AL_REFERENCE_DISTANCE) {
        if (isfinite(v[0]) && v[0] >= 0.0f) s->ref_dist = v[0]; else al_error(AL_INVALID_VALUE);
    } else if (p == AL_ROLLOFF_FACTOR) {
        if (isfinite(v[0]) && v[0] >= 0.0f) s->rolloff = v[0]; else al_error(AL_INVALID_VALUE);
    } else if (p == AL_MAX_DISTANCE) {
        if (isfinite(v[0]) && v[0] >= 0.0f) s->max_dist = v[0]; else al_error(AL_INVALID_VALUE);
    } else {
        al_error(AL_INVALID_ENUM);
    }
    state_unlock();
}

void alSourcei(int sid, int p, int v) {
    state_lock();
    if (!source_valid(sid)) { al_error(AL_INVALID_NAME); state_unlock(); return; }
    Source *s = &g_sources[sid - 1];
    switch (p) {
    case AL_BUFFER: {
        if (v == 0) {
            if (s->static_buffer) {
                buffer_unref(s->static_buffer);
                s->static_buffer = 0;
                s->cursor = 0.0;
                s->state = AL_STOPPED;
                hrtf_state_reset(s);
            }
        } else {
            Buffer *b = buffer_get_live(v);
            if (!b) { al_error(AL_INVALID_NAME); break; }
            if (s->q_total > 0) { al_error(AL_INVALID_OPERATION); break; }
            buffer_ref(v);
            if (s->static_buffer) buffer_unref(s->static_buffer);
            s->static_buffer = v;
            s->cursor = 0.0;
            s->state = AL_STOPPED;
            hrtf_state_reset(s);
        }
        break;
    }
    case AL_LOOPING:
        source_prepare(s);
        s->loop = v ? 1 : 0;
        break;
    case AL_SOURCE_RELATIVE:
        source_prepare(s);
        s->relative = v ? 1 : 0;
        break;
    case AL_DISTANCE_MODEL:
        source_prepare(s);
        if (v == AL_NONE || (v >= AL_INVERSE_DISTANCE && v <= AL_EXPONENT_DISTANCE_CLAMPED))
            s->distance_model = v;
        else
            al_error(AL_INVALID_VALUE);
        break;
    default:
        al_error(AL_INVALID_ENUM);
        break;
    }
    state_unlock();
}

void alSourceiv(int sid, int p, const int *v) {
    if (!v) { state_lock(); al_error(AL_INVALID_VALUE); state_unlock(); return; }
    alSourcei(sid, p, v[0]);
}

void alSource3i(int sid, int p, int x, int y, int z) {
    alSource3f(sid, p, (float)x, (float)y, (float)z);
}

void alSourcePlay(int s) { state_lock(); source_play_id(s); state_unlock(); }
void alSourcePause(int s) { state_lock(); source_pause_id(s); state_unlock(); }
void alSourceStop(int s) { state_lock(); source_stop_id(s); state_unlock(); }
void alSourceRewind(int s) { state_lock(); source_rewind_id(s); state_unlock(); }

void alSourcePlayv(int n, const int *ids) {
    if (n < 0 || !ids) return;
    state_lock();
    for (int i = 0; i < n; i++) source_play_id(ids[i]);
    state_unlock();
}

void alSourcePausev(int n, const int *ids) {
    if (n < 0 || !ids) return;
    state_lock();
    for (int i = 0; i < n; i++) source_pause_id(ids[i]);
    state_unlock();
}

void alSourceStopv(int n, const int *ids) {
    if (n < 0 || !ids) return;
    state_lock();
    for (int i = 0; i < n; i++) source_stop_id(ids[i]);
    state_unlock();
}

void alSourceRewindv(int n, const int *ids) {
    if (n < 0 || !ids) return;
    state_lock();
    for (int i = 0; i < n; i++) source_rewind_id(ids[i]);
    state_unlock();
}

void alGetSourcef(int sid, int p, float *v) {
    if (!v) return;
    state_lock();
    if (!source_valid(sid)) { al_error(AL_INVALID_NAME); state_unlock(); return; }
    Source *s = &g_sources[sid - 1];
    switch (p) {
    case AL_PITCH: v[0] = s->pitch; break;
    case AL_GAIN: v[0] = s->gain; break;
    case AL_CONE_INNER_ANGLE: v[0] = s->cone_inner; break;
    case AL_CONE_OUTER_ANGLE: v[0] = s->cone_outer; break;
    case AL_CONE_OUTER_GAIN: v[0] = s->cone_outer_gain; break;
    case AL_REFERENCE_DISTANCE: v[0] = s->ref_dist; break;
    case AL_ROLLOFF_FACTOR: v[0] = s->rolloff; break;
    case AL_MAX_DISTANCE: v[0] = s->max_dist; break;
    default: v[0] = 0.0f; al_error(AL_INVALID_ENUM); break;
    }
    state_unlock();
}

void alGetSource3f(int sid, int p, float *x, float *y, float *z) {
    state_lock();
    if (!source_valid(sid)) { al_error(AL_INVALID_NAME); state_unlock(); return; }
    Source *s = &g_sources[sid - 1];
    const float *src = NULL;
    if (p == AL_POSITION) src = s->pos;
    else if (p == AL_VELOCITY) src = s->vel;
    else if (p == AL_DIRECTION) src = s->direction;
    else al_error(AL_INVALID_ENUM);
    if (src) {
        if (x) *x = src[0];
        if (y) *y = src[1];
        if (z) *z = src[2];
    }
    state_unlock();
}

void alGetSource3i(int sid, int p, int *x, int *y, int *z) {
    state_lock();
    if (!source_valid(sid)) { al_error(AL_INVALID_NAME); state_unlock(); return; }
    Source *s = &g_sources[sid - 1];
    const float *src = NULL;
    if (p == AL_POSITION) src = s->pos;
    else if (p == AL_VELOCITY) src = s->vel;
    else if (p == AL_DIRECTION) src = s->direction;
    else al_error(AL_INVALID_ENUM);
    if (src) {
        if (x) *x = (int)src[0];
        if (y) *y = (int)src[1];
        if (z) *z = (int)src[2];
    }
    state_unlock();
}

void alGetSourcefv(int sid, int p, float *v) {
    if (!v) return;
    state_lock();
    if (!source_valid(sid)) { al_error(AL_INVALID_NAME); state_unlock(); return; }
    Source *s = &g_sources[sid - 1];
    switch (p) {
    case AL_POSITION:
        v[0] = s->pos[0]; v[1] = s->pos[1]; v[2] = s->pos[2]; break;
    case AL_VELOCITY:
        v[0] = s->vel[0]; v[1] = s->vel[1]; v[2] = s->vel[2]; break;
    case AL_DIRECTION:
        v[0] = s->direction[0]; v[1] = s->direction[1]; v[2] = s->direction[2]; break;
    default:
        al_error(AL_INVALID_ENUM); break;
    }
    state_unlock();
}

void alGetSourcei(int sid, int p, int *v) {
    if (!v) return;
    state_lock();
    if (!source_valid(sid)) { al_error(AL_INVALID_NAME); *v = 0; state_unlock(); return; }
    Source *s = &g_sources[sid - 1];
    switch (p) {
    case AL_SOURCE_STATE: *v = s->state; break;
    case AL_BUFFER: *v = s->static_buffer; break;
    case AL_LOOPING: *v = s->loop; break;
    case AL_SOURCE_RELATIVE: *v = s->relative; break;
    case AL_BUFFERS_QUEUED: *v = s->q_total; break;
    case AL_BUFFERS_PROCESSED: *v = s->q_processed; break;
    case AL_DISTANCE_MODEL:
        *v = (s->distance_model >= 0) ? s->distance_model : g_distance_model;
        break;
    default: *v = 0; al_error(AL_INVALID_ENUM); break;
    }
    state_unlock();
}

void alGetSourceiv(int sid, int p, int *v) {
    alGetSourcei(sid, p, v);
}

void alSourceQueueBuffers(int sid, int n, const int *ids) {
    if (n < 0 || !ids) return;
    state_lock();
    if (!source_valid(sid)) { al_error(AL_INVALID_NAME); state_unlock(); return; }
    Source *s = &g_sources[sid - 1];
    if (s->static_buffer) { al_error(AL_INVALID_OPERATION); state_unlock(); return; }
    if (n > QUEUE_MAX - s->q_total) { al_error(AL_INVALID_VALUE); state_unlock(); return; }
    for (int i = 0; i < n; i++) {
        if (!buffer_get_live(ids[i])) { al_error(AL_INVALID_NAME); state_unlock(); return; }
    }
    for (int i = 0; i < n; i++) {
        int32_t slots = (s->q_head + s->q_total) % QUEUE_MAX;
        s->q_ids[slots] = ids[i];
        s->q_total++;
        buffer_ref(ids[i]);
    }
    state_unlock();
}

void alSourceUnqueueBuffers(int sid, int n, int *ids) {
    if (n < 0) { state_lock(); al_error(AL_INVALID_VALUE); state_unlock(); return; }
    if (!ids && n > 0) { state_lock(); al_error(AL_INVALID_VALUE); state_unlock(); return; }
    state_lock();
    if (!source_valid(sid)) { al_error(AL_INVALID_NAME); state_unlock(); return; }
    Source *s = &g_sources[sid - 1];
    if (n > s->q_processed) {
        al_error(AL_INVALID_VALUE);
        state_unlock();
        return;
    }
    for (int i = 0; i < n; i++) {
        int32_t id = s->q_ids[s->q_head];
        s->q_ids[s->q_head] = 0;
        s->q_head = (s->q_head + 1) % QUEUE_MAX;
        s->q_total--;
        s->q_processed--;
        ids[i] = id;
        buffer_unref(id);
    }
    state_unlock();
}

/* ---- buffers ---- */
void alGenBuffers(int n, int *ids) {
    if (n < 0) { state_lock(); al_error(AL_INVALID_VALUE); state_unlock(); return; }
    if (!ids) return;
    state_lock();
    for (int i = 0; i < n; i++) {
        int32_t id = 0;
        for (int j = 0; j < MAX_BUFFERS; j++) {
            if (!g_buffers[j].in_use) {
                memset(&g_buffers[j], 0, sizeof g_buffers[j]);
                g_buffer_gen++;
                if (g_buffer_gen == 0) g_buffer_gen = 1;
                g_buffers[j].in_use = 1;
                g_buffers[j].gen = g_buffer_gen;
                id = j + 1;
                break;
            }
        }
        if (!id) al_error(AL_OUT_OF_MEMORY);
        ids[i] = id;
    }
    state_unlock();
}

void alDeleteBuffers(int n, const int *ids) {
    if (n < 0) { state_lock(); al_error(AL_INVALID_VALUE); state_unlock(); return; }
    if (!ids) return;
    state_lock();
    for (int i = 0; i < n; i++) {
        Buffer *b = buffer_get_live(ids[i]);
        if (!b) { al_error(AL_INVALID_NAME); continue; }
        b->deleted = 1;
        if (b->refs == 0) buffer_free(b);
    }
    state_unlock();
}

int alIsBuffer(int id) {
    state_lock();
    Buffer *b = buffer_get_live(id);
    state_unlock();
    return b ? AL_TRUE : AL_FALSE;
}

void alBufferData(int bid, int fmt, const void *data, int size, int rate) {
    int channels, bits;
    switch (fmt) {
    case AL_FORMAT_MONO8: channels = 1; bits = 8; break;
    case AL_FORMAT_MONO16: channels = 1; bits = 16; break;
    case AL_FORMAT_STEREO8: channels = 2; bits = 8; break;
    case AL_FORMAT_STEREO16: channels = 2; bits = 16; break;
    default:
        state_lock(); al_error(AL_INVALID_ENUM); state_unlock(); return;
    }
    state_lock();
    Buffer *b = buffer_get_live(bid);
    if (!b) { al_error(AL_INVALID_NAME); state_unlock(); return; }
    uint32_t gen = b->gen;
    state_unlock();
    if (size < 0 || rate <= 0 || (!data && size > 0)) {
        state_lock();
        al_error(AL_INVALID_VALUE);
        state_unlock();
        return;
    }
    int frame_bytes = (bits / 8) * channels;
    uint32_t frames = (uint32_t)(size / frame_bytes);
    int16_t *pcm = NULL;
    if (frames > 0) {
        size_t samples = (size_t)frames * (size_t)channels;
        pcm = (int16_t *)malloc(samples * sizeof(int16_t));
        if (!pcm) {
            state_lock();
            al_error(AL_OUT_OF_MEMORY);
            state_unlock();
            return;
        }
        if (bits == 16) {
            memcpy(pcm, data, samples * sizeof(int16_t));
        } else {
            const uint8_t *in = (const uint8_t *)data;
            for (size_t i = 0; i < samples; i++)
                pcm[i] = (int16_t)(((int32_t)in[i] - 128) * 256);
        }
    }
    state_lock();
    b = buffer_get_live(bid);
    if (!b || b->gen != gen) {
        free(pcm);
        al_error(AL_INVALID_NAME);
        state_unlock();
        return;
    }
    free(b->pcm);
    b->pcm = pcm;
    b->frames = frames;
    b->rate = rate;
    b->size_bytes = size;
    b->channels = channels;
    b->bits = bits;
    b->format = fmt;
    state_unlock();
}

void alGetBufferf(int bid, int p, float *v) {
    if (!v) return;
    state_lock();
    if (!buffer_get_live(bid)) { al_error(AL_INVALID_NAME); state_unlock(); return; }
    if (p == AL_FREQUENCY) {
        Buffer *b = &g_buffers[bid - 1];
        v[0] = (float)b->rate;
    } else {
        v[0] = 0.0f;
        al_error(AL_INVALID_ENUM);
    }
    state_unlock();
}

void alGetBufferi(int bid, int p, int *v) {
    if (!v) return;
    state_lock();
    Buffer *b = buffer_get_live(bid);
    if (!b) { al_error(AL_INVALID_NAME); *v = 0; state_unlock(); return; }
    switch (p) {
    case AL_FREQUENCY: *v = b->rate; break;
    case AL_BITS: *v = b->bits; break;
    case AL_CHANNELS: *v = b->channels; break;
    case AL_SIZE: *v = b->size_bytes; break;
    default: *v = 0; al_error(AL_INVALID_ENUM); break;
    }
    state_unlock();
}

void alGetBufferiv(int bid, int p, int *v) {
    alGetBufferi(bid, p, v);
}

void alGetBufferfv(int bid, int p, float *v) {
    alGetBufferf(bid, p, v);
}

/* ---- extensions/proc lookup ---- */
void *alGetProcAddress(const char *name) {
    return name ? find_sym(name) : NULL;
}

int alIsExtensionPresent(const char *name) {
    if (!name) return AL_FALSE;
    return strcmp(name, "AL_EXT_source_distance_model") == 0 ||
           strcmp(name, "AL_EXT_LINEAR_DISTANCE") == 0;
}

int alGetEnumValue(const char *name) {
    (void)name;
    return 0;
}

const char *alsoft_get_version(void) { return "1.0-tessel"; }

/* Remaining exported names resolve; they are silent no-ops. */
long alAuxiliaryEffectSlotf(void) { return 0; }
long alAuxiliaryEffectSlotfv(void) { return 0; }
long alAuxiliaryEffectSloti(void) { return 0; }
long alAuxiliaryEffectSlotiv(void) { return 0; }
long alAuxiliaryEffectSlotPlaySOFT(void) { return 0; }
long alAuxiliaryEffectSlotPlayvSOFT(void) { return 0; }
long alAuxiliaryEffectSlotStopSOFT(void) { return 0; }
long alAuxiliaryEffectSlotStopvSOFT(void) { return 0; }
long alBuffer3f(void) { return 0; }
long alBuffer3i(void) { return 0; }
long alBufferCallbackSOFT(void) { return 0; }
long alBufferDataStatic(void) { return 0; }
long alBufferf(void) { return 0; }
long alBufferfv(void) { return 0; }
long alBufferi(void) { return 0; }
long alBufferiv(void) { return 0; }
long alBufferSamplesSOFT(void) { return 0; }
long alBufferStorageSOFT(void) { return 0; }
long alBufferSubDataSOFT(void) { return 0; }
long alBufferSubSamplesSOFT(void) { return 0; }
long alcCaptureCloseDevice(void) { return 0; }
long alcCaptureOpenDevice(void) { return 0; }
long alcCaptureSamples(void) { return 0; }
long alcCaptureStart(void) { return 0; }
long alcCaptureStop(void) { return 0; }
long alcDevicePauseSOFT(void) { return 0; }
long alcDeviceResumeSOFT(void) { return 0; }
long alcGetInteger64vSOFT(void) { return 0; }
long alcGetThreadContext(void) { return 0; }
long alcIsRenderFormatSupportedSOFT(void) { return 0; }
long alcLoopbackOpenDeviceSOFT(void) { return 0; }
long alcRenderSamplesSOFT(void) { return 0; }
long alcSetThreadContext(void) { return 0; }
long alDebugMessageCallbackEXT(void) { return 0; }
long alDebugMessageControlEXT(void) { return 0; }
long alDebugMessageInsertEXT(void) { return 0; }
long alDeferUpdatesSOFT(void) { return 0; }
long alDeleteAuxiliaryEffectSlots(void) { return 0; }
long alDeleteEffects(void) { return 0; }
long alDeleteFilters(void) { return 0; }
long alEffectf(void) { return 0; }
long alEffectfv(void) { return 0; }
long alEffecti(void) { return 0; }
long alEffectiv(void) { return 0; }
long alEventCallbackSOFT(void) { return 0; }
long alEventControlSOFT(void) { return 0; }
long alFilterf(void) { return 0; }
long alFilterfv(void) { return 0; }
long alFilteri(void) { return 0; }
long alFilteriv(void) { return 0; }
long alFlushMappedBufferSOFT(void) { return 0; }
long alGenAuxiliaryEffectSlots(void) { return 0; }
long alGenEffects(void) { return 0; }
long alGenFilters(void) { return 0; }
long alGetAuxiliaryEffectSlotf(void) { return 0; }
long alGetAuxiliaryEffectSlotfv(void) { return 0; }
long alGetAuxiliaryEffectSloti(void) { return 0; }
long alGetAuxiliaryEffectSlotiv(void) { return 0; }
long alGetBuffer3f(void) { return 0; }
long alGetBuffer3i(void) { return 0; }
long alGetBuffer3PtrSOFT(void) { return 0; }
long alGetBufferPtrSOFT(void) { return 0; }
long alGetBufferPtrvSOFT(void) { return 0; }
long alGetBufferSamplesSOFT(void) { return 0; }
long alGetDebugMessageLogEXT(void) { return 0; }
long alGetEffectf(void) { return 0; }
long alGetEffectfv(void) { return 0; }
long alGetEffecti(void) { return 0; }
long alGetEffectiv(void) { return 0; }
long alGetFilterf(void) { return 0; }
long alGetFilterfv(void) { return 0; }
long alGetFilteri(void) { return 0; }
long alGetFilteriv(void) { return 0; }
long alGetInteger64SOFT(void) { return 0; }
long alGetInteger64vSOFT(void) { return 0; }
long alGetPointerSOFT(void) { return 0; }
long alGetPointerEXT(void) { return 0; }
long alGetPointervSOFT(void) { return 0; }
long alGetPointervEXT(void) { return 0; }
long alGetObjectLabelEXT(void) { return 0; }
long alGetSource3dSOFT(void) { return 0; }
long alGetSource3i64SOFT(void) { return 0; }
long alGetSourcedSOFT(void) { return 0; }
long alGetSourcedvSOFT(void) { return 0; }
long alGetSourcei64SOFT(void) { return 0; }
long alGetSourcei64vSOFT(void) { return 0; }
long alGetStringiSOFT(void) { return 0; }
long alIsAuxiliaryEffectSlot(void) { return 0; }
long alIsBufferFormatSupportedSOFT(void) { return 0; }
long alIsEffect(void) { return 0; }
long alIsFilter(void) { return 0; }
long alMapBufferSOFT(void) { return 0; }
long alObjectLabelEXT(void) { return 0; }
long alPopDebugGroupEXT(void) { return 0; }
long alProcessUpdatesSOFT(void) { return 0; }
long alPushDebugGroupEXT(void) { return 0; }
long alSource3i64SOFT(void) { return 0; }
long alSourcedSOFT(void) { return 0; }
long alSourcedvSOFT(void) { return 0; }
long alSourcei64vSOFT(void) { return 0; }
long alSourcePlayAtTimeSOFT(void) { return 0; }
long alSourcePlayAtTimevSOFT(void) { return 0; }
long alSourceQueueBufferLayersSOFT(void) { return 0; }
void alSpeedOfSound(float f) {
    if (!isfinite(f) || f <= 0.0f) { state_lock(); al_error(AL_INVALID_VALUE); state_unlock(); return; }
    state_lock();
    g_doppler_velocity = f;
    state_unlock();
}
long alUnmapBufferSOFT(void) { return 0; }

long alSource3dSOFT(void) { return 0; }
long alSourcei64SOFT(void) { return 0; }

static void *find_sym(const char *name) {
    static const struct { const char *n; void *p; } tab[] = {
        { "alAuxiliaryEffectSlotf", (void *)alAuxiliaryEffectSlotf },
        { "alAuxiliaryEffectSlotfv", (void *)alAuxiliaryEffectSlotfv },
        { "alAuxiliaryEffectSloti", (void *)alAuxiliaryEffectSloti },
        { "alAuxiliaryEffectSlotiv", (void *)alAuxiliaryEffectSlotiv },
        { "alAuxiliaryEffectSlotPlaySOFT", (void *)alAuxiliaryEffectSlotPlaySOFT },
        { "alAuxiliaryEffectSlotPlayvSOFT", (void *)alAuxiliaryEffectSlotPlayvSOFT },
        { "alAuxiliaryEffectSlotStopSOFT", (void *)alAuxiliaryEffectSlotStopSOFT },
        { "alAuxiliaryEffectSlotStopvSOFT", (void *)alAuxiliaryEffectSlotStopvSOFT },
        { "alBuffer3f", (void *)alBuffer3f },
        { "alBuffer3i", (void *)alBuffer3i },
        { "alBufferCallbackSOFT", (void *)alBufferCallbackSOFT },
        { "alBufferData", (void *)alBufferData },
        { "alBufferDataStatic", (void *)alBufferDataStatic },
        { "alBufferf", (void *)alBufferf },
        { "alBufferfv", (void *)alBufferfv },
        { "alBufferi", (void *)alBufferi },
        { "alBufferiv", (void *)alBufferiv },
        { "alBufferSamplesSOFT", (void *)alBufferSamplesSOFT },
        { "alBufferStorageSOFT", (void *)alBufferStorageSOFT },
        { "alBufferSubDataSOFT", (void *)alBufferSubDataSOFT },
        { "alBufferSubSamplesSOFT", (void *)alBufferSubSamplesSOFT },
        { "alcCaptureCloseDevice", (void *)alcCaptureCloseDevice },
        { "alcCaptureOpenDevice", (void *)alcCaptureOpenDevice },
        { "alcCaptureSamples", (void *)alcCaptureSamples },
        { "alcCaptureStart", (void *)alcCaptureStart },
        { "alcCaptureStop", (void *)alcCaptureStop },
        { "alcCloseDevice", (void *)alcCloseDevice },
        { "alcCreateContext", (void *)alcCreateContext },
        { "alcDestroyContext", (void *)alcDestroyContext },
        { "alcDevicePauseSOFT", (void *)alcDevicePauseSOFT },
        { "alcDeviceResumeSOFT", (void *)alcDeviceResumeSOFT },
        { "alcEventCallbackSOFT", (void *)alcEventCallbackSOFT },
        { "alcEventControlSOFT", (void *)alcEventControlSOFT },
        { "alcEventIsSupportedSOFT", (void *)alcEventIsSupportedSOFT },
        { "alcGetContextsDevice", (void *)alcGetContextsDevice },
        { "alcGetCurrentContext", (void *)alcGetCurrentContext },
        { "alcGetEnumValue", (void *)alcGetEnumValue },
        { "alcGetError", (void *)alcGetError },
        { "alcGetInteger64vSOFT", (void *)alcGetInteger64vSOFT },
        { "alcGetIntegerv", (void *)alcGetIntegerv },
        { "alcGetProcAddress", (void *)alcGetProcAddress },
        { "alcGetProcAddress2", (void *)alcGetProcAddress2 },
        { "alcGetString", (void *)alcGetString },
        { "alcGetStringiSOFT", (void *)alcGetStringiSOFT },
        { "alcGetThreadContext", (void *)alcGetThreadContext },
        { "alcIsExtensionPresent", (void *)alcIsExtensionPresent },
        { "alcIsRenderFormatSupportedSOFT", (void *)alcIsRenderFormatSupportedSOFT },
        { "alcLoopbackOpenDeviceSOFT", (void *)alcLoopbackOpenDeviceSOFT },
        { "alcMakeContextCurrent", (void *)alcMakeContextCurrent },
        { "alcOpenDevice", (void *)alcOpenDevice },
        { "alcProcessContext", (void *)alcProcessContext },
        { "alcReopenDeviceSOFT", (void *)alcReopenDeviceSOFT },
        { "alcResetDeviceSOFT", (void *)alcResetDeviceSOFT },
        { "alcSetThreadContext", (void *)alcSetThreadContext },
        { "alcSuspendContext", (void *)alcSuspendContext },
        { "alcRenderSamplesSOFT", (void *)alcRenderSamplesSOFT },
        { "alDebugMessageCallbackEXT", (void *)alDebugMessageCallbackEXT },
        { "alDebugMessageControlEXT", (void *)alDebugMessageControlEXT },
        { "alDebugMessageInsertEXT", (void *)alDebugMessageInsertEXT },
        { "alDeferUpdatesSOFT", (void *)alDeferUpdatesSOFT },
        { "alDeleteAuxiliaryEffectSlots", (void *)alDeleteAuxiliaryEffectSlots },
        { "alDeleteBuffers", (void *)alDeleteBuffers },
        { "alDeleteEffects", (void *)alDeleteEffects },
        { "alDeleteFilters", (void *)alDeleteFilters },
        { "alDeleteSources", (void *)alDeleteSources },
        { "alDisable", (void *)alDisable },
        { "alDistanceModel", (void *)alDistanceModel },
        { "alDopplerFactor", (void *)alDopplerFactor },
        { "alDopplerVelocity", (void *)alDopplerVelocity },
        { "alEffectf", (void *)alEffectf },
        { "alEffectfv", (void *)alEffectfv },
        { "alEffecti", (void *)alEffecti },
        { "alEffectiv", (void *)alEffectiv },
        { "alEnable", (void *)alEnable },
        { "alEventCallbackSOFT", (void *)alEventCallbackSOFT },
        { "alEventControlSOFT", (void *)alEventControlSOFT },
        { "alFilterf", (void *)alFilterf },
        { "alFilterfv", (void *)alFilterfv },
        { "alFilteri", (void *)alFilteri },
        { "alFilteriv", (void *)alFilteriv },
        { "alFlushMappedBufferSOFT", (void *)alFlushMappedBufferSOFT },
        { "alGenAuxiliaryEffectSlots", (void *)alGenAuxiliaryEffectSlots },
        { "alGenBuffers", (void *)alGenBuffers },
        { "alGenEffects", (void *)alGenEffects },
        { "alGenFilters", (void *)alGenFilters },
        { "alGenSources", (void *)alGenSources },
        { "alGetAuxiliaryEffectSlotf", (void *)alGetAuxiliaryEffectSlotf },
        { "alGetAuxiliaryEffectSlotfv", (void *)alGetAuxiliaryEffectSlotfv },
        { "alGetAuxiliaryEffectSloti", (void *)alGetAuxiliaryEffectSloti },
        { "alGetAuxiliaryEffectSlotiv", (void *)alGetAuxiliaryEffectSlotiv },
        { "alGetBoolean", (void *)alGetBoolean },
        { "alGetBooleanv", (void *)alGetBooleanv },
        { "alGetBuffer3f", (void *)alGetBuffer3f },
        { "alGetBuffer3i", (void *)alGetBuffer3i },
        { "alGetBuffer3PtrSOFT", (void *)alGetBuffer3PtrSOFT },
        { "alGetBufferf", (void *)alGetBufferf },
        { "alGetBufferfv", (void *)alGetBufferfv },
        { "alGetBufferi", (void *)alGetBufferi },
        { "alGetBufferiv", (void *)alGetBufferiv },
        { "alGetBufferPtrSOFT", (void *)alGetBufferPtrSOFT },
        { "alGetBufferPtrvSOFT", (void *)alGetBufferPtrvSOFT },
        { "alGetBufferSamplesSOFT", (void *)alGetBufferSamplesSOFT },
        { "alGetDouble", (void *)alGetDouble },
        { "alGetDoublev", (void *)alGetDoublev },
        { "alGetDebugMessageLogEXT", (void *)alGetDebugMessageLogEXT },
        { "alGetEffectf", (void *)alGetEffectf },
        { "alGetEffectfv", (void *)alGetEffectfv },
        { "alGetEffecti", (void *)alGetEffecti },
        { "alGetEffectiv", (void *)alGetEffectiv },
        { "alGetEnumValue", (void *)alGetEnumValue },
        { "alGetError", (void *)alGetError },
        { "alGetFilterf", (void *)alGetFilterf },
        { "alGetFilterfv", (void *)alGetFilterfv },
        { "alGetFilteri", (void *)alGetFilteri },
        { "alGetFilteriv", (void *)alGetFilteriv },
        { "alGetFloat", (void *)alGetFloat },
        { "alGetFloatv", (void *)alGetFloatv },
        { "alGetInteger", (void *)alGetInteger },
        { "alGetInteger64SOFT", (void *)alGetInteger64SOFT },
        { "alGetInteger64vSOFT", (void *)alGetInteger64vSOFT },
        { "alGetIntegerv", (void *)alGetIntegerv },
        { "alGetListener3f", (void *)alGetListener3f },
        { "alGetListener3i", (void *)alGetListener3i },
        { "alGetListenerf", (void *)alGetListenerf },
        { "alGetListenerfv", (void *)alGetListenerfv },
        { "alGetListeneri", (void *)alGetListeneri },
        { "alGetListeneriv", (void *)alGetListeneriv },
        { "alGetObjectLabelEXT", (void *)alGetObjectLabelEXT },
        { "alGetPointerEXT", (void *)alGetPointerEXT },
        { "alGetPointerSOFT", (void *)alGetPointerSOFT },
        { "alGetPointervEXT", (void *)alGetPointervEXT },
        { "alGetPointervSOFT", (void *)alGetPointervSOFT },
        { "alGetProcAddress", (void *)alGetProcAddress },
        { "alGetSource3dSOFT", (void *)alGetSource3dSOFT },
        { "alGetSource3f", (void *)alGetSource3f },
        { "alGetSource3i", (void *)alGetSource3i },
        { "alGetSource3i64SOFT", (void *)alGetSource3i64SOFT },
        { "alGetSourcedSOFT", (void *)alGetSourcedSOFT },
        { "alGetSourcedvSOFT", (void *)alGetSourcedvSOFT },
        { "alGetSourcef", (void *)alGetSourcef },
        { "alGetSourcefv", (void *)alGetSourcefv },
        { "alGetSourcei", (void *)alGetSourcei },
        { "alGetSourcei64SOFT", (void *)alGetSourcei64SOFT },
        { "alGetSourcei64vSOFT", (void *)alGetSourcei64vSOFT },
        { "alGetSourceiv", (void *)alGetSourceiv },
        { "alGetString", (void *)alGetString },
        { "alGetStringiSOFT", (void *)alGetStringiSOFT },
        { "alIsAuxiliaryEffectSlot", (void *)alIsAuxiliaryEffectSlot },
        { "alIsBuffer", (void *)alIsBuffer },
        { "alIsBufferFormatSupportedSOFT", (void *)alIsBufferFormatSupportedSOFT },
        { "alIsEffect", (void *)alIsEffect },
        { "alIsEnabled", (void *)alIsEnabled },
        { "alIsExtensionPresent", (void *)alIsExtensionPresent },
        { "alIsFilter", (void *)alIsFilter },
        { "alIsSource", (void *)alIsSource },
        { "alListener3f", (void *)alListener3f },
        { "alListener3i", (void *)alListener3i },
        { "alListenerf", (void *)alListenerf },
        { "alListenerfv", (void *)alListenerfv },
        { "alListeneri", (void *)alListeneri },
        { "alListeneriv", (void *)alListeneriv },
        { "alMapBufferSOFT", (void *)alMapBufferSOFT },
        { "alObjectLabelEXT", (void *)alObjectLabelEXT },
        { "alPopDebugGroupEXT", (void *)alPopDebugGroupEXT },
        { "alProcessUpdatesSOFT", (void *)alProcessUpdatesSOFT },
        { "alPushDebugGroupEXT", (void *)alPushDebugGroupEXT },
        { "alsoft_get_version", (void *)alsoft_get_version },
        { "alSource3dSOFT", (void *)alSource3dSOFT },
        { "alSource3f", (void *)alSource3f },
        { "alSource3i", (void *)alSource3i },
        { "alSource3i64SOFT", (void *)alSource3i64SOFT },
        { "alSourcedSOFT", (void *)alSourcedSOFT },
        { "alSourcedvSOFT", (void *)alSourcedvSOFT },
        { "alSourcef", (void *)alSourcef },
        { "alSourcefv", (void *)alSourcefv },
        { "alSourcei", (void *)alSourcei },
        { "alSourcei64SOFT", (void *)alSourcei64SOFT },
        { "alSourcei64vSOFT", (void *)alSourcei64vSOFT },
        { "alSourceiv", (void *)alSourceiv },
        { "alSourcePause", (void *)alSourcePause },
        { "alSourcePausev", (void *)alSourcePausev },
        { "alSourcePlay", (void *)alSourcePlay },
        { "alSourcePlayAtTimeSOFT", (void *)alSourcePlayAtTimeSOFT },
        { "alSourcePlayAtTimevSOFT", (void *)alSourcePlayAtTimevSOFT },
        { "alSourcePlayv", (void *)alSourcePlayv },
        { "alSourceQueueBufferLayersSOFT", (void *)alSourceQueueBufferLayersSOFT },
        { "alSourceQueueBuffers", (void *)alSourceQueueBuffers },
        { "alSourceRewind", (void *)alSourceRewind },
        { "alSourceRewindv", (void *)alSourceRewindv },
        { "alSourceStop", (void *)alSourceStop },
        { "alSourceStopv", (void *)alSourceStopv },
        { "alSourceUnqueueBuffers", (void *)alSourceUnqueueBuffers },
        { "alSpeedOfSound", (void *)alSpeedOfSound },
        { "alUnmapBufferSOFT", (void *)alUnmapBufferSOFT },
        { 0, 0 }
    };
    for (int i = 0; tab[i].n; i++) if (strcmp(tab[i].n, name) == 0) return tab[i].p;
    return 0;
}

#ifdef OPENAL_HOST_TEST
/* Host self-check: resampling, queue/processed/unqueue, deferred delete,
 * attenuation and error state. */
#include <assert.h>
#include <limits.h>

static int near_i(int a, int b, int tol) {
    return (a >= b - tol) && (a <= b + tol);
}

static int first_nonzero(const int16_t *buf, int frames, int ch) {
    for (int i = 0; i < frames; i++)
        if (buf[i * 2 + ch] != 0) return i;
    return -1;
}

static int max_abs_ch(const int16_t *buf, int frames, int ch) {
    int m = 0;
    for (int i = 0; i < frames; i++) {
        int v = buf[i * 2 + ch];
        if (v < 0) v = -v;
        if (v > m) m = v;
    }
    return m;
}

static int32_t make_buffer(int fmt, const void *data, int size, int rate) {
    int id = 0;
    alGenBuffers(1, &id);
    assert(id > 0);
    alBufferData(id, fmt, data, size, rate);
    assert(alGetError() == AL_NO_ERROR);
    return id;
}

int main(void) {
    void *dev = alcOpenDevice(NULL);
    assert(dev != NULL);
    assert(alcIsExtensionPresent(dev, "ALC_ENUMERATE_ALL_EXT") == AL_FALSE);
    assert(alcIsExtensionPresent(dev, "ALC_SOFT_system_events") == AL_TRUE);
    assert(alcIsExtensionPresent(dev, "ALC_SOFT_HRTF") == AL_TRUE);
    /* LWJGL 3.4.1 only resolves the system-events entry points when the
     * extension is advertised; 26.1 then calls alcEventIsSupportedSOFT and
     * must fall back to polling cleanly. */
    assert(strstr(alcGetString(dev, ALC_EXTENSIONS),
                  "ALC_SOFT_system_events") != NULL);
    assert(alcEventIsSupportedSOFT(6612, 6614) == 6618);
    assert(alcEventControlSOFT(0, NULL, AL_FALSE) == AL_FALSE);
    alcEventCallbackSOFT(NULL, NULL);
    assert(alcReopenDeviceSOFT(dev, NULL, NULL) == AL_TRUE);
    assert(alcGetProcAddress(dev, "alcEventIsSupportedSOFT") != NULL);
    assert(alcGetProcAddress(dev, "alcEventControlSOFT") != NULL);
    assert(alcGetProcAddress(dev, "alcEventCallbackSOFT") != NULL);
    assert(alcGetProcAddress(dev, "alcReopenDeviceSOFT") != NULL);
    assert(alGetProcAddress("alBufferDataStatic") != NULL);
    assert(alGetProcAddress("alSourcePlayAtTimeSOFT") != NULL);
    assert(alGetProcAddress("alDebugMessageCallbackEXT") != NULL);
    assert(strstr(alcGetString(dev, ALC_EXTENSIONS), "ALC_SOFT_HRTF") != NULL);
    assert(strcmp(alcGetString(dev, ALC_DEFAULT_DEVICE_SPECIFIER), "PS4 Audio") == 0);
    assert(strcmp(alcGetString(dev, ALC_DEVICE_SPECIFIER), "PS4 Audio") == 0);
    assert(strcmp(alcGetString(dev, 4114), "PS4 Audio") == 0);
    assert(strcmp(alcGetString(dev, ALC_ALL_DEVICES_SPECIFIER), "PS4 Audio") == 0);
    int v[8] = {0};
    alcGetIntegerv(dev, ALC_MAJOR_VERSION, 1, v);
    assert(v[0] == 1);
    alcGetIntegerv(dev, ALC_MINOR_VERSION, 1, v);
    assert(v[0] == 1);
    alcGetIntegerv(dev, ALC_ATTRIBUTES_SIZE, 1, v);
    assert(v[0] == 2);
    alcGetIntegerv(dev, ALC_ALL_ATTRIBUTES, 2, v);
    assert(v[0] == ALC_MONO_SOURCES && v[1] == 32);
    v[0] = -1;
    alcGetIntegerv(dev, ALC_NUM_HRTF_SPECIFIERS_SOFT, 1, v);
    assert(v[0] == HRTF_SPECIFIER_COUNT);
    const char *hrtf_name = alcGetStringiSOFT(dev, ALC_HRTF_SPECIFIER_SOFT, 0);
    assert(hrtf_name != NULL && strcmp(hrtf_name, HRTF_SPECIFIER_NAME) == 0);
    assert(alcGetStringiSOFT(dev, ALC_HRTF_SPECIFIER_SOFT, 1) == NULL);
    assert(alcGetError(dev) == AL_INVALID_VALUE);
    assert(alcGetStringiSOFT(dev, 0x1234, 0) == NULL);
    assert(alcGetError(dev) == AL_INVALID_ENUM);
    alcGetIntegerv(dev, ALC_HRTF_SOFT, 1, v);
    assert(v[0] == AL_FALSE);
    alcGetIntegerv(dev, ALC_HRTF_STATUS_SOFT, 1, v);
    assert(v[0] == ALC_HRTF_DISABLED_SOFT);
    assert(alcGetError(dev) == AL_NO_ERROR);

    void *ctx = alcCreateContext(dev, NULL);
    assert(ctx != NULL);
    assert(alcMakeContextCurrent(ctx) == AL_TRUE);
    assert(alcGetCurrentContext() == ctx);
    assert(alcGetError(dev) == AL_NO_ERROR);

    assert(strstr(alGetString(0xB004), "AL_EXT_source_distance_model") != NULL);
    assert(strstr(alGetString(0xB004), "AL_EXT_LINEAR_DISTANCE") != NULL);
    assert(alIsExtensionPresent("AL_EXT_source_distance_model") == AL_TRUE);
    assert(alIsExtensionPresent("AL_EXT_LINEAR_DISTANCE") == AL_TRUE);
    assert(alIsExtensionPresent("AL_EXT_OFFSET") == AL_FALSE);
    assert(alGetProcAddress("alSourcePlay") != NULL);
    assert(alcGetProcAddress(dev, "alSourcePlay") != NULL);
    alEnable(AL_SOURCE_DISTANCE_MODEL);
    assert(alIsEnabled(AL_SOURCE_DISTANCE_MODEL) == AL_TRUE);
    assert(alGetError() == AL_NO_ERROR);

    int bad = 99999;
    alDeleteSources(1, &bad);
    assert(alGetError() == AL_INVALID_NAME);
    assert(alGetError() == AL_NO_ERROR);
    {
        int bid = 0;
        alGenBuffers(1, &bid);
        int16_t one = 1234;
        alBufferData(bid, 0x9999, &one, 2, 48000);
        assert(alGetError() == AL_INVALID_ENUM);
        assert(alIsBuffer(bid) == AL_TRUE);
        alDeleteBuffers(1, &bid);
        assert(alIsBuffer(bid) == AL_FALSE);
    }

    int16_t out[512 * 2];

    /* Static mono16, listener/source gain, mono duplicated to stereo. */
    {
        int16_t pcm[64];
        for (int i = 0; i < 64; i++) pcm[i] = 1000;
        int buf = make_buffer(AL_FORMAT_MONO16, pcm, sizeof pcm, 48000);
        int src = 0;
        alGenSources(1, &src);
        assert(alIsSource(src) == AL_TRUE);
        alSourcei(src, AL_BUFFER, buf);
        alSourcei(src, 4103, 0);
        alSourcei(src, AL_DISTANCE_MODEL, AL_NONE);
        alSourcef(src, AL_GAIN, 0.5f);
        alListenerf(AL_GAIN, 1.0f);
        alSourcePlay(src);
        assert(alGetError() == AL_NO_ERROR);
        mix_block(out, 16);
        for (int i = 0; i < 16; i++) {
            assert(out[i * 2] == 500);
            assert(out[i * 2 + 1] == 500);
        }
        alSourcef(src, AL_GAIN, 1.0f);
        alListenerf(AL_GAIN, 0.5f);
        mix_block(out, 16);
        assert(out[0] == 500 && out[1] == 500);
        alListenerf(AL_GAIN, 1.0f);
        alSourceStop(src);
        alDeleteSources(1, &src);
        alDeleteBuffers(1, &buf);
        assert(alGetError() == AL_NO_ERROR);
    }

    /* Stereo16 channel separation. */
    {
        int16_t pcm[4] = { 1000, -1000, 1000, -1000 };
        int buf = make_buffer(AL_FORMAT_STEREO16, pcm, sizeof pcm, 48000);
        int src = 0;
        alGenSources(1, &src);
        alSourcei(src, AL_BUFFER, buf);
        alSourcei(src, AL_DISTANCE_MODEL, AL_NONE);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(out[0] == 1000 && out[1] == -1000);
        assert(out[2] == 1000 && out[3] == -1000);
        alSourceStop(src);
        alDeleteSources(1, &src);
        alDeleteBuffers(1, &buf);
        assert(alGetError() == AL_NO_ERROR);
    }

    /* MONO8 conversion and half-rate linear resampling. */
    {
        uint8_t pcm8[3] = { 128, 255, 0 };
        int buf8 = make_buffer(AL_FORMAT_MONO8, pcm8, 3, 48000);
        int bits = 0, ch = 0, freq = 0, size = 0;
        alGetBufferi(buf8, AL_BITS, &bits);
        alGetBufferi(buf8, AL_CHANNELS, &ch);
        alGetBufferi(buf8, AL_FREQUENCY, &freq);
        alGetBufferi(buf8, AL_SIZE, &size);
        assert(bits == 8 && ch == 1 && freq == 48000 && size == 3);
        int src = 0;
        alGenSources(1, &src);
        alSourcei(src, AL_BUFFER, buf8);
        alSourcei(src, AL_DISTANCE_MODEL, AL_NONE);
        alSourcePlay(src);
        mix_block(out, 3);
        assert(out[0] == 0 && out[2] == 32512 && out[4] == -32768);
        assert(alGetError() == AL_NO_ERROR);
        alDeleteSources(1, &src);
        alDeleteBuffers(1, &buf8);
    }
    {
        int16_t pcm[8] = { 0, 1000, 2000, 3000, 4000, 5000, 6000, 7000 };
        int buf = make_buffer(AL_FORMAT_MONO16, pcm, sizeof pcm, 24000);
        int src = 0;
        alGenSources(1, &src);
        alSourcei(src, AL_BUFFER, buf);
        alSourcei(src, AL_DISTANCE_MODEL, AL_NONE);
        alSourcePlay(src);
        mix_block(out, 6);
        assert(out[0] == 0);
        assert(near_i(out[2], 500, 1));
        assert(out[4] == 1000);
        assert(near_i(out[6], 1500, 1));
        alSourceStop(src);
        alDeleteSources(1, &src);
        alDeleteBuffers(1, &buf);
        assert(alGetError() == AL_NO_ERROR);
    }

    /* Pitch increases step. */
    {
        int16_t pcm[8] = { 0, 1000, 2000, 3000, 4000, 5000, 6000, 7000 };
        int buf = make_buffer(AL_FORMAT_MONO16, pcm, sizeof pcm, 48000);
        int src = 0;
        alGenSources(1, &src);
        alSourcei(src, AL_BUFFER, buf);
        alSourcei(src, AL_DISTANCE_MODEL, AL_NONE);
        alSourcef(src, AL_PITCH, 2.0f);
        alSourcePlay(src);
        mix_block(out, 4);
        assert(out[0] == 0);
        assert(out[2] == 2000);
        assert(out[4] == 4000);
        assert(out[6] == 6000);
        alSourceStop(src);
        alDeleteSources(1, &src);
        alDeleteBuffers(1, &buf);
    }

    /* MC linear attenuation: gain = 1 - d/max, relative and absolute listener. */
    {
        int16_t pcm[256];
        for (int i = 0; i < 256; i++) pcm[i] = 16384;
        int buf = make_buffer(AL_FORMAT_MONO16, pcm, sizeof pcm, 48000);
        int src = 0;
        alGenSources(1, &src);
        alSourcei(src, AL_BUFFER, buf);
        alSourcei(src, AL_SOURCE_RELATIVE, 1);
        alSourcei(src, AL_DISTANCE_MODEL, AL_LINEAR_DISTANCE);
        alSourcef(src, AL_MAX_DISTANCE, 10.0f);
        alSourcef(src, AL_ROLLOFF_FACTOR, 1.0f);
        alSourcef(src, AL_REFERENCE_DISTANCE, 0.0f);
        int model = 0;
        alGetSourcei(src, AL_DISTANCE_MODEL, &model);
        assert(model == AL_LINEAR_DISTANCE);
        alSource3f(src, AL_POSITION, 0.0f, 0.0f, -5.0f);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(near_i(out[0], 8192, 1));
        assert(out[0] == out[1]);
        alSourceStop(src);
        alSource3f(src, AL_POSITION, 0.0f, 0.0f, -20.0f);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(out[0] == 0);
        alSourceStop(src);
        alSourcei(src, AL_SOURCE_RELATIVE, 0);
        alListener3f(AL_POSITION, 0.0f, 0.0f, 3.0f);
        alSource3f(src, AL_POSITION, 0.0f, 0.0f, 5.0f);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(near_i(out[0], 13107, 2));
        float lx = 0, ly = 0, lz = 0;
        alGetListener3f(AL_POSITION, &lx, &ly, &lz);
        assert(lx == 0.0f && ly == 0.0f && lz == 3.0f);
        alSourceStop(src);
        alListener3f(AL_POSITION, 0.0f, 0.0f, 0.0f);
        alDeleteSources(1, &src);
        alDeleteBuffers(1, &buf);
        assert(alGetError() == AL_NO_ERROR);
    }

    /* Default inverse clamped model with explicit source properties. */
    {
        int16_t pcm[128];
        for (int i = 0; i < 128; i++) pcm[i] = 16384;
        int buf = make_buffer(AL_FORMAT_MONO16, pcm, sizeof pcm, 48000);
        int src = 0;
        alGenSources(1, &src);
        alSourcei(src, AL_BUFFER, buf);
        alSourcei(src, AL_SOURCE_RELATIVE, 1);
        alSourcei(src, AL_DISTANCE_MODEL, AL_INVERSE_DISTANCE_CLAMPED);
        alSourcef(src, AL_REFERENCE_DISTANCE, 1.0f);
        alSourcef(src, AL_ROLLOFF_FACTOR, 1.0f);
        alSourcef(src, AL_MAX_DISTANCE, 10.0f);
        alSource3f(src, AL_POSITION, 0.0f, 0.0f, -2.0f);
        alSourcePlay(src);
        mix_block(out, 4);
        assert(near_i(out[0], 8192, 2));
        alSourceStop(src);
        alSource3f(src, AL_POSITION, 0.0f, 0.0f, -20.0f);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(near_i(out[0], 1638, 2));
        alSourceStop(src);
        alDeleteSources(1, &src);
        alDeleteBuffers(1, &buf);
    }

    /* Queue two short buffers: processed count, natural stop, unqueue/delete. */
    {
        int16_t a[4] = { 1000, 1000, 1000, 1000 };
        int16_t b[4] = { 2000, 2000, 2000, 2000 };
        int ba = make_buffer(AL_FORMAT_MONO16, a, sizeof a, 48000);
        int bb = make_buffer(AL_FORMAT_MONO16, b, sizeof b, 48000);
        int src = 0;
        alGenSources(1, &src);
        alSourcei(src, AL_DISTANCE_MODEL, AL_NONE);
        int ids[2] = { ba, bb };
        alSourceQueueBuffers(src, 2, ids);
        int q = 0, p = 0;
        alGetSourcei(src, AL_BUFFERS_QUEUED, &q);
        alGetSourcei(src, AL_BUFFERS_PROCESSED, &p);
        assert(q == 2 && p == 0);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(out[0] == 1000 && out[2] == 1000);
        mix_block(out, 8);
        assert(out[0] == 1000 && out[2] == 1000);       /* remaining A */
        assert(out[4] == 2000 && out[6] == 2000);
        assert(out[8] == 2000 && out[10] == 2000);
        assert(out[12] == 0 && out[14] == 0);
        alGetSourcei(src, AL_BUFFERS_PROCESSED, &p);
        alGetSourcei(src, AL_SOURCE_STATE, &q);
        assert(p == 2 && q == AL_STOPPED);
        int unq[2] = { 0, 0 };
        alSourceUnqueueBuffers(src, 2, unq);
        assert(unq[0] == ba && unq[1] == bb);
        alGetSourcei(src, AL_BUFFERS_QUEUED, &q);
        assert(q == 0);
        alDeleteSources(1, &src);
        alDeleteBuffers(2, ids);
        assert(alGetError() == AL_NO_ERROR);
    }

    /* Stop marks queued buffers processed so MC destroy can unqueue+delete. */
    {
        int16_t a[100];
        for (int i = 0; i < 100; i++) a[i] = 300;
        int b1 = make_buffer(AL_FORMAT_MONO16, a, sizeof a, 48000);
        int b2 = make_buffer(AL_FORMAT_MONO16, a, sizeof a, 48000);
        int src = 0;
        alGenSources(1, &src);
        alSourcei(src, AL_DISTANCE_MODEL, AL_NONE);
        int ids[2] = { b1, b2 };
        alSourceQueueBuffers(src, 2, ids);
        alSourcePlay(src);
        mix_block(out, 4);
        assert(out[0] == 300);
        alSourceStop(src);
        int p = 0;
        alGetSourcei(src, AL_BUFFERS_PROCESSED, &p);
        assert(p == 2);
        int unq[2] = {0, 0};
        alSourceUnqueueBuffers(src, 2, unq);
        assert(unq[0] == b1 && unq[1] == b2);
        alDeleteBuffers(2, unq);
        alDeleteSources(1, &src);
        assert(alGetError() == AL_NO_ERROR);
    }

    /* Rewind makes queued buffers unprocessed again. */
    {
        int16_t a[100];
        for (int i = 0; i < 100; i++) a[i] = 400;
        int b1 = make_buffer(AL_FORMAT_MONO16, a, sizeof a, 48000);
        int src = 0;
        alGenSources(1, &src);
        alSourcei(src, AL_DISTANCE_MODEL, AL_NONE);
        int ids[1] = { b1 };
        alSourceQueueBuffers(src, 1, ids);
        alSourceStop(src);
        int p = 1, q = 0;
        alGetSourcei(src, AL_BUFFERS_PROCESSED, &p);
        alSourceRewind(src);
        alGetSourcei(src, AL_BUFFERS_PROCESSED, &p);
        alGetSourcei(src, AL_BUFFERS_QUEUED, &q);
        assert(p == 0 && q == 1);
        int unq[1] = { 0 };
        alSourceUnqueueBuffers(src, 1, unq);
        assert(alGetError() == AL_INVALID_VALUE);
        assert(alGetError() == AL_NO_ERROR);
        alSourceStop(src);
        alSourceUnqueueBuffers(src, 1, unq);
        assert(unq[0] == b1);
        alDeleteSources(1, &src);
        alDeleteBuffers(1, ids);
    }

    /* Deferred buffer delete while attached; playback continues. */
    {
        int16_t a[8];
        for (int i = 0; i < 8; i++) a[i] = 700;
        int buf = make_buffer(AL_FORMAT_MONO16, a, sizeof a, 48000);
        int src = 0;
        alGenSources(1, &src);
        alSourcei(src, AL_BUFFER, buf);
        alSourcei(src, AL_DISTANCE_MODEL, AL_NONE);
        alDeleteBuffers(1, &buf);
        assert(alIsBuffer(buf) == AL_FALSE);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(out[0] == 700);
        alSourceStop(src);
        alDeleteSources(1, &src);
        assert(alGetError() == AL_NO_ERROR);
    }

    /* Static loop wraps and stops when loop is cleared. */
    {
        int16_t a[2] = { 1000, 2000 };
        int buf = make_buffer(AL_FORMAT_MONO16, a, sizeof a, 48000);
        int src = 0;
        alGenSources(1, &src);
        alSourcei(src, AL_BUFFER, buf);
        alSourcei(src, AL_LOOPING, 1);
        alSourcei(src, AL_DISTANCE_MODEL, AL_NONE);
        alSourcePlay(src);
        mix_block(out, 4);
        assert(out[0] == 1000 && out[2] == 2000);
        assert(out[4] == 1000 && out[6] == 2000);
        int st = 0;
        alGetSourcei(src, AL_SOURCE_STATE, &st);
        assert(st == AL_PLAYING);
        alSourceStop(src);
        alSourcei(src, AL_LOOPING, 0);
        alSourcePlay(src);
        mix_block(out, 3);
        assert(out[0] == 1000 && out[2] == 2000 && out[4] == 0);
        alGetSourcei(src, AL_SOURCE_STATE, &st);
        assert(st == AL_STOPPED);
        alDeleteSources(1, &src);
        alDeleteBuffers(1, &buf);
        assert(alGetError() == AL_NO_ERROR);
    }

    /* Non-finite/invalid gains/positions/pitch rejected; large gain clips positive. */
    {
        alListenerf(AL_GAIN, 1.0f);
        assert(alGetError() == AL_NO_ERROR);
        alListenerf(AL_GAIN, -1.0f);
        assert(alGetError() == AL_INVALID_VALUE);
        alListenerf(AL_GAIN, NAN);
        assert(alGetError() == AL_INVALID_VALUE);
        alListenerf(AL_GAIN, INFINITY);
        assert(alGetError() == AL_INVALID_VALUE);
        float lg = 0.0f;
        alGetListenerf(AL_GAIN, &lg);
        assert(lg == 1.0f);
        alListener3f(AL_POSITION, 4.0f, 5.0f, 6.0f);
        alListener3f(AL_POSITION, NAN, 0.0f, 0.0f);
        assert(alGetError() == AL_INVALID_VALUE);
        float lx = 0.0f, ly = 0.0f, lz = 0.0f;
        alGetListener3f(AL_POSITION, &lx, &ly, &lz);
        assert(lx == 4.0f && ly == 5.0f && lz == 6.0f);
        alListener3f(AL_POSITION, 0.0f, 0.0f, 0.0f);
        float bad_o[6] = { 0.0f, 0.0f, -1.0f, 0.0f, 1.0f, NAN };
        alListenerfv(AL_ORIENTATION, bad_o);
        assert(alGetError() == AL_INVALID_VALUE);
        float good_o[6] = { 0.0f, 0.0f, -1.0f, 0.0f, 1.0f, 0.0f };
        alListenerfv(AL_ORIENTATION, good_o);
        assert(alGetError() == AL_NO_ERROR);

        int16_t pcm[4] = { 20000, -20000, 20000, -20000 };
        int buf = make_buffer(AL_FORMAT_MONO16, pcm, sizeof pcm, 48000);
        int src = 0;
        alGenSources(1, &src);
        alSourcei(src, AL_BUFFER, buf);
        alSourcei(src, AL_DISTANCE_MODEL, AL_NONE);
        alSourcef(src, AL_GAIN, -2.0f);
        assert(alGetError() == AL_INVALID_VALUE);
        alSourcef(src, AL_GAIN, NAN);
        assert(alGetError() == AL_INVALID_VALUE);
        alSourcef(src, AL_PITCH, NAN);
        assert(alGetError() == AL_INVALID_VALUE);
        alSourcef(src, AL_PITCH, INFINITY);
        assert(alGetError() == AL_INVALID_VALUE);
        alSourcef(src, AL_PITCH, -1.0f);
        assert(alGetError() == AL_INVALID_VALUE);
        alSource3f(src, AL_POSITION, 1.0f, 2.0f, 3.0f);
        alSource3f(src, AL_POSITION, NAN, 0.0f, 0.0f);
        assert(alGetError() == AL_INVALID_VALUE);
        float px = 0.0f, py = 0.0f, pz = 0.0f;
        alGetSource3f(src, AL_POSITION, &px, &py, &pz);
        assert(px == 1.0f && py == 2.0f && pz == 3.0f);
        alSource3f(src, AL_VELOCITY, INFINITY, 0.0f, 0.0f);
        assert(alGetError() == AL_INVALID_VALUE);
        alSourcef(src, AL_GAIN, 200000.0f);
        assert(alGetError() == AL_NO_ERROR);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(out[0] == 32767 && out[1] == 32767);
        assert(out[2] == -32768 && out[3] == -32768);
        alSourceStop(src);
        alDeleteSources(1, &src);
        alDeleteBuffers(1, &buf);
        assert(alGetError() == AL_NO_ERROR);
    }

    /* Queue capacity overflow and unqueue validation leave outputs untouched. */
    {
        int16_t pcm[64];
        for (int i = 0; i < 64; i++) pcm[i] = 100;
        int buf = make_buffer(AL_FORMAT_MONO16, pcm, sizeof pcm, 48000);
        int src = 0;
        alGenSources(1, &src);
        alSourcei(src, AL_DISTANCE_MODEL, AL_NONE);
        int one = buf;
        alSourceQueueBuffers(src, INT_MAX, &one);
        assert(alGetError() == AL_INVALID_VALUE);
        int q = 0;
        alGetSourcei(src, AL_BUFFERS_QUEUED, &q);
        assert(q == 0);
        int many[65];
        for (int i = 0; i < 65; i++) many[i] = buf;
        alSourceQueueBuffers(src, 65, many);
        assert(alGetError() == AL_INVALID_VALUE);
        alGetSourcei(src, AL_BUFFERS_QUEUED, &q);
        assert(q == 0);
        int ids[1] = { buf };
        alSourceQueueBuffers(src, 1, ids);
        assert(alGetError() == AL_NO_ERROR);
        alSourcePlay(src);
        mix_block(out, 2);
        alSourceStop(src);
        alSourceRewind(src);
        int sentinel = 12345;
        int chosen = sentinel;
        alSourceUnqueueBuffers(src, 1, &chosen);
        assert(alGetError() == AL_INVALID_VALUE);
        assert(chosen == sentinel);
        alSourceStop(src);
        alSourceUnqueueBuffers(src, 1, &chosen);
        assert(alGetError() == AL_NO_ERROR);
        assert(chosen == buf);
        alDeleteSources(1, &src);
        alDeleteBuffers(1, &buf);
    }

    /* 44.1 kHz queued-stream phase continuity and boundary interpolation. */
    {
        int16_t pa[4] = { 0, 1000, 2000, 3000 };
        int16_t pb[4] = { 10000, 11000, 12000, 13000 };
        int ba = make_buffer(AL_FORMAT_MONO16, pa, sizeof pa, 44100);
        int bb = make_buffer(AL_FORMAT_MONO16, pb, sizeof pb, 44100);
        int src = 0;
        alGenSources(1, &src);
        alSourcei(src, AL_DISTANCE_MODEL, AL_NONE);
        int ids[2] = { ba, bb };
        alSourceQueueBuffers(src, 2, ids);
        alSourcePlay(src);
        mix_block(out, 10);
        assert(out[0] == 0);
        assert(near_i(out[8], 7725, 2));
        assert(near_i(out[10], 10594, 2));
        assert(near_i(out[12], 11513, 2));
        assert(out[18] == 0);
        alSourceStop(src);
        alDeleteSources(1, &src);
        alDeleteBuffers(2, ids);
        assert(alGetError() == AL_NO_ERROR);
    }

    /* Queued-stream phase continuity under pitch > 1. */
    {
        int16_t pa[4] = { 0, 1000, 2000, 3000 };
        int16_t pb[4] = { 10000, 11000, 12000, 13000 };
        int ba = make_buffer(AL_FORMAT_MONO16, pa, sizeof pa, 48000);
        int bb = make_buffer(AL_FORMAT_MONO16, pb, sizeof pb, 48000);
        int src = 0;
        alGenSources(1, &src);
        alSourcei(src, AL_DISTANCE_MODEL, AL_NONE);
        alSourcef(src, AL_PITCH, 1.75f);
        int ids[2] = { ba, bb };
        alSourceQueueBuffers(src, 2, ids);
        alSourcePlay(src);
        mix_block(out, 4);
        assert(out[0] == 0);
        assert(near_i(out[2], 1750, 2));
        assert(near_i(out[4], 6500, 2));
        assert(near_i(out[6], 11250, 2));
        alSourceStop(src);
        alDeleteSources(1, &src);
        alDeleteBuffers(2, ids);
        assert(alGetError() == AL_NO_ERROR);
    }

    /* AL_BUFFER detach/replace stops the source; no playing-with-null-buffer. */
    {
        int16_t pa[4] = { 111, 111, 111, 111 };
        int16_t pb[4] = { 222, 222, 222, 222 };
        int ba = make_buffer(AL_FORMAT_MONO16, pa, sizeof pa, 48000);
        int bb = make_buffer(AL_FORMAT_MONO16, pb, sizeof pb, 48000);
        int src = 0;
        alGenSources(1, &src);
        alSourcei(src, AL_DISTANCE_MODEL, AL_NONE);
        alSourcei(src, AL_BUFFER, ba);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(out[0] == 111);
        int state = 0, attached = -1;
        alSourcei(src, AL_BUFFER, 0);
        alGetSourcei(src, AL_SOURCE_STATE, &state);
        alGetSourcei(src, AL_BUFFER, &attached);
        assert(state == AL_STOPPED && attached == 0);
        alSourcePlay(src);
        assert(alGetError() == AL_INVALID_OPERATION);
        assert(alGetError() == AL_NO_ERROR);
        alSourcei(src, AL_BUFFER, bb);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(out[0] == 222);
        alSourcei(src, AL_BUFFER, ba);
        alGetSourcei(src, AL_SOURCE_STATE, &state);
        assert(state == AL_STOPPED);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(out[0] == 111);
        alSourceStop(src);
        alDeleteSources(1, &src);
        int ids[2] = { ba, bb };
        alDeleteBuffers(2, ids);
        assert(alGetError() == AL_NO_ERROR);
    }

    /* Extreme finite pitch on a looping source stays bounded and alive. */
    {
        int16_t pcm[2] = { 1000, 2000 };
        int buf = make_buffer(AL_FORMAT_MONO16, pcm, sizeof pcm, 48000);
        int src = 0;
        alGenSources(1, &src);
        alSourcei(src, AL_BUFFER, buf);
        alSourcei(src, AL_LOOPING, 1);
        alSourcei(src, AL_DISTANCE_MODEL, AL_NONE);
        alSourcef(src, AL_PITCH, FLT_MAX);
        assert(alGetError() == AL_NO_ERROR);
        alSourcePlay(src);
        mix_block(out, 8);
        int state = 0;
        alGetSourcei(src, AL_SOURCE_STATE, &state);
        assert(state == AL_PLAYING);
        for (int i = 0; i < 8; i++)
            assert(out[i * 2] >= 1000 && out[i * 2] <= 2000);
        alSourceStop(src);
        alDeleteSources(1, &src);
        alDeleteBuffers(1, &buf);
        assert(alGetError() == AL_NO_ERROR);
    }

    /* 3D panning: right/left/center/behind, rotated listener, relative
     * vs absolute, zero/degenerate fallbacks and AL_NONE neutrality. */
    {
        int16_t pcm[256];
        for (int i = 0; i < 256; i++) pcm[i] = 16384;
        int buf = make_buffer(AL_FORMAT_MONO16, pcm, sizeof pcm, 48000);
        int src = 0;
        alGenSources(1, &src);
        alSourcei(src, AL_BUFFER, buf);
        alSourcei(src, AL_DISTANCE_MODEL, AL_LINEAR_DISTANCE);
        alSourcef(src, AL_REFERENCE_DISTANCE, 0.0f);
        alSourcef(src, AL_ROLLOFF_FACTOR, 1.0f);
        alSourcef(src, AL_MAX_DISTANCE, 10.0f);
        alListener3f(AL_POSITION, 0.0f, 0.0f, 0.0f);
        float orient[6] = { 0.0f, 0.0f, -1.0f, 0.0f, 1.0f, 0.0f };
        alListenerfv(AL_ORIENTATION, orient);
        assert(alGetError() == AL_NO_ERROR);

        /* Unpositioned default source: attenuation 1, exact center. */
        alSourcePlay(src);
        mix_block(out, 2);
        assert(out[0] == 16384 && out[1] == 16384);
        alSourceStop(src);

        /* +X is right with default listener orientation. */
        alSource3f(src, AL_POSITION, 2.0f, 0.0f, 0.0f);
        alSourcePlay(src);
        mix_block(out, 4);
        assert(near_i(out[0], 0, 1) && near_i(out[1], 13107, 2));
        assert(near_i(out[2], 0, 1) && near_i(out[3], 13107, 2));
        alSourceStop(src);
        alSource3f(src, AL_POSITION, -2.0f, 0.0f, 0.0f);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(near_i(out[0], 13107, 2) && near_i(out[1], 0, 1));
        alSourceStop(src);

        /* Ahead and behind are centered (not panned). */
        alSource3f(src, AL_POSITION, 0.0f, 0.0f, -2.0f);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(near_i(out[0], 13107, 2) && near_i(out[1], 13107, 2));
        alSourceStop(src);
        alSource3f(src, AL_POSITION, 0.0f, 0.0f, 2.0f);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(near_i(out[0], 13107, 2) && near_i(out[1], 13107, 2));
        alSourceStop(src);

        /* Listener facing +X: right vector becomes +Z. */
        float orient_px[6] = { 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f };
        alListenerfv(AL_ORIENTATION, orient_px);
        alListener3f(AL_POSITION, 10.0f, 0.0f, 0.0f);
        alSource3f(src, AL_POSITION, 10.0f, 0.0f, 2.0f);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(near_i(out[0], 0, 1) && near_i(out[1], 13107, 2));
        alSourceStop(src);
        alSource3f(src, AL_POSITION, 10.0f, 0.0f, -2.0f);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(near_i(out[0], 13107, 2) && near_i(out[1], 0, 1));
        alSourceStop(src);
        alSource3f(src, AL_POSITION, 12.0f, 0.0f, 0.0f);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(near_i(out[0], 13107, 2) && near_i(out[1], 13107, 2));
        alSourceStop(src);

        /* Relative sources use listener-local axes: +X right, -Z ahead. */
        alSourcei(src, AL_SOURCE_RELATIVE, 1);
        alSource3f(src, AL_POSITION, 2.0f, 0.0f, 0.0f);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(near_i(out[0], 0, 1) && near_i(out[1], 13107, 2));
        alSourceStop(src);
        alSource3f(src, AL_POSITION, -2.0f, 0.0f, 0.0f);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(near_i(out[0], 13107, 2) && near_i(out[1], 0, 1));
        alSourceStop(src);
        alSource3f(src, AL_POSITION, 0.0f, 0.0f, -2.0f);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(near_i(out[0], 13107, 2) && near_i(out[1], 13107, 2));
        alSourceStop(src);

        /* Coincident source/listener (zero vector): center, full gain. */
        alSource3f(src, AL_POSITION, 0.0f, 0.0f, 0.0f);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(out[0] == 16384 && out[1] == 16384);
        alSourceStop(src);

        /* Zero orientation vectors fall back safely (no NaN, default +X right). */
        alSourcei(src, AL_SOURCE_RELATIVE, 0);
        float zero_o[6] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
        alListenerfv(AL_ORIENTATION, zero_o);
        alSource3f(src, AL_POSITION, 12.0f, 0.0f, 0.0f);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(near_i(out[0], 0, 1) && near_i(out[1], 13107, 2));
        alSourceStop(src);

        alListenerfv(AL_ORIENTATION, orient);
        alListener3f(AL_POSITION, 0.0f, 0.0f, 0.0f);
        /* AL_NONE bypasses both panning and attenuation (exact center). */
        alSourcei(src, AL_DISTANCE_MODEL, AL_NONE);
        alSource3f(src, AL_POSITION, 2.0f, 0.0f, 0.0f);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(out[0] == 16384 && out[1] == 16384);
        alSourceStop(src);
        alDeleteSources(1, &src);
        alDeleteBuffers(1, &buf);
        assert(alGetError() == AL_NO_ERROR);
    }

    /* Stereo buffers stay un-panned (channel separation and attenuation). */
    {
        int16_t pcm[8] = { 1000, -1000, 1000, -1000, 1000, -1000, 1000, -1000 };
        int buf = make_buffer(AL_FORMAT_STEREO16, pcm, sizeof pcm, 48000);
        int src = 0;
        alGenSources(1, &src);
        alSourcei(src, AL_BUFFER, buf);
        alSourcei(src, AL_DISTANCE_MODEL, AL_LINEAR_DISTANCE);
        alSourcef(src, AL_REFERENCE_DISTANCE, 0.0f);
        alSourcef(src, AL_ROLLOFF_FACTOR, 1.0f);
        alSourcef(src, AL_MAX_DISTANCE, 10.0f);
        alSource3f(src, AL_POSITION, 2.0f, 0.0f, 0.0f);
        alSourcePlay(src);
        mix_block(out, 4);
        assert(near_i(out[0], 800, 1) && near_i(out[1], -800, 1));
        assert(near_i(out[2], 800, 1) && near_i(out[3], -800, 1));
        alSourceStop(src);
        alDeleteSources(1, &src);
        alDeleteBuffers(1, &buf);
        assert(alGetError() == AL_NO_ERROR);
    }

    /* AL_DIRECTION, cone attenuation, scalar alSourcefv, alGetSource3i,
     * alSpeedOfSound. */
    {
        int16_t pcm[256];
        for (int i = 0; i < 256; i++) pcm[i] = 10000;
        int buf = make_buffer(AL_FORMAT_MONO16, pcm, sizeof pcm, 48000);
        int src = 0;
        alGenSources(1, &src);
        alSourcei(src, AL_BUFFER, buf);
        alSourcei(src, AL_SOURCE_RELATIVE, 1);
        alSourcei(src, AL_DISTANCE_MODEL, AL_LINEAR_DISTANCE);
        alSourcef(src, AL_REFERENCE_DISTANCE, 0.0f);
        alSourcef(src, AL_ROLLOFF_FACTOR, 1.0f);
        alSourcef(src, AL_MAX_DISTANCE, 10.0f);
        alSourcef(src, AL_CONE_INNER_ANGLE, 90.0f);
        alSourcef(src, AL_CONE_OUTER_ANGLE, 180.0f);
        alSourcef(src, AL_CONE_OUTER_GAIN, 0.25f);
        alSource3f(src, AL_POSITION, 0.0f, 0.0f, -2.0f);
        float dir[3] = { 0.0f, 0.0f, 1.0f }; /* faces listener at origin */
        alSourcefv(src, AL_DIRECTION, dir);
        assert(alGetError() == AL_NO_ERROR);
        float gx = 0.0f, gy = 0.0f, gz = 0.0f;
        alGetSource3f(src, AL_DIRECTION, &gx, &gy, &gz);
        assert(gx == 0.0f && gy == 0.0f && gz == 1.0f);
        int ix = 0, iy = 0, iz = 0;
        alGetSource3i(src, AL_POSITION, &ix, &iy, &iz);
        assert(ix == 0 && iy == 0 && iz == -2);
        alGetSource3i(src, AL_DIRECTION, &ix, &iy, &iz);
        assert(ix == 0 && iy == 0 && iz == 1);
        alSource3f(src, AL_VELOCITY, 1.0f, 2.0f, 3.0f);
        alGetSource3i(src, AL_VELOCITY, &ix, &iy, &iz);
        assert(ix == 1 && iy == 2 && iz == 3);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(near_i(out[0], 8000, 2) && near_i(out[1], 8000, 2));
        alSourceStop(src);
        /* Facing away: 0.8 distance * 0.25 cone = 0.2 gain. */
        alSource3f(src, AL_DIRECTION, 0.0f, 0.0f, -1.0f);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(near_i(out[0], 2000, 2) && near_i(out[1], 2000, 2));
        alSourceStop(src);
        /* Zero direction disables the cone. */
        alSource3f(src, AL_DIRECTION, 0.0f, 0.0f, 0.0f);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(near_i(out[0], 8000, 2) && near_i(out[1], 8000, 2));
        alSourceStop(src);

        float sv = 0.5f;
        alSourcefv(src, AL_GAIN, &sv);
        float got = 0.0f;
        alGetSourcef(src, AL_GAIN, &got);
        assert(got == 0.5f);
        sv = 1.5f;
        alSourcefv(src, AL_PITCH, &sv);
        alGetSourcef(src, AL_PITCH, &got);
        assert(got == 1.5f);
        sv = 0.75f;
        alSourcefv(src, AL_ROLLOFF_FACTOR, &sv);
        alGetSourcef(src, AL_ROLLOFF_FACTOR, &got);
        assert(got == 0.75f);
        sv = NAN;
        alSourcefv(src, AL_GAIN, &sv);
        assert(alGetError() == AL_INVALID_VALUE);
        alSourcefv(src, 0x1234, &sv);
        assert(alGetError() == AL_INVALID_ENUM);
        int badid = 99999;
        alGetSource3i(badid, AL_POSITION, &ix, &iy, &iz);
        assert(alGetError() == AL_INVALID_NAME);
        alGetSource3i(src, 0x1234, &ix, &iy, &iz);
        assert(alGetError() == AL_INVALID_ENUM);

        alSpeedOfSound(100.0f);
        assert(alGetError() == AL_NO_ERROR);
        assert(alGetFloat(0xC003) == 100.0f);
        int iv = 0;
        alGetInteger(0xC003);
        alGetIntegerv(0xC003, &iv);
        assert(iv == 100);
        alSpeedOfSound(0.0f);
        assert(alGetError() == AL_INVALID_VALUE);
        alSpeedOfSound(NAN);
        assert(alGetError() == AL_INVALID_VALUE);
        alSpeedOfSound(-3.0f);
        assert(alGetError() == AL_INVALID_VALUE);
        assert(alGetFloat(0xC003) == 100.0f);
        alSpeedOfSound(343.3f);
        assert(alGetError() == AL_NO_ERROR);

        alDeleteSources(1, &src);
        alDeleteBuffers(1, &buf);
        assert(alGetError() == AL_NO_ERROR);
    }

    /* Error sticky-first and clear. */
    {
        int src = 0;
        alGenSources(1, &src);
        alSourcef(src, AL_GAIN, -1.0f);
        alSourcef(src, AL_PITCH, 0.0f);
        assert(alGetError() == AL_INVALID_VALUE);
        assert(alGetError() == AL_NO_ERROR);
        alDeleteSources(1, &src);
    }

    /* HRTF extension context attributes, specifier query and binaural
     * rendering (ITD/ILD/head shadow/front-back), across mix blocks. */
    {
        int hv[8] = {0};
        alcDestroyContext(ctx);
        assert(alcGetCurrentContext() == NULL);
        int attrs_on[] = {
            ALC_HRTF_SOFT, AL_TRUE,
            ALC_HRTF_ID_SOFT, 0,
            ALC_OUTPUT_LIMITER_SOFT, 1,
            0
        };
        void *hctx = alcCreateContext(dev, attrs_on);
        assert(hctx != NULL);
        assert(alcMakeContextCurrent(hctx) == AL_TRUE);
        assert(alcGetError(dev) == AL_NO_ERROR);
        alcGetIntegerv(dev, ALC_HRTF_SOFT, 1, hv);
        assert(hv[0] == AL_TRUE);
        alcGetIntegerv(dev, ALC_HRTF_STATUS_SOFT, 1, hv);
        assert(hv[0] == ALC_HRTF_ENABLED_SOFT);
        alcGetIntegerv(dev, ALC_OUTPUT_LIMITER_SOFT, 1, hv);
        assert(hv[0] == AL_TRUE);

        int16_t pcm[1024];
        memset(pcm, 0, sizeof pcm);
        pcm[0] = 16384;
        int buf = make_buffer(AL_FORMAT_MONO16, pcm, sizeof pcm, 48000);
        int src = 0;
        alGenSources(1, &src);
        alSourcei(src, AL_BUFFER, buf);
        alSourcei(src, AL_DISTANCE_MODEL, AL_INVERSE_DISTANCE_CLAMPED);
        alSourcef(src, AL_REFERENCE_DISTANCE, 2.0f);
        alSourcef(src, AL_ROLLOFF_FACTOR, 1.0f);
        alSourcef(src, AL_MAX_DISTANCE, 100.0f);
        alSourcef(src, AL_GAIN, 1.0f);
        alListenerf(AL_GAIN, 1.0f);
        alListener3f(AL_POSITION, 0.0f, 0.0f, 0.0f);
        float orient[6] = { 0.0f, 0.0f, -1.0f, 0.0f, 1.0f, 0.0f };
        alListenerfv(AL_ORIENTATION, orient);
        assert(alGetError() == AL_NO_ERROR);

        /* Right source: right ear immediate and loud; left ear delayed and
         * shadowed. */
        alSource3f(src, AL_POSITION, 2.0f, 0.0f, 0.0f);
        alSourcePlay(src);
        mix_block(out, 128);
        int right_first = first_nonzero(out, 128, 1);
        int left_first = first_nonzero(out, 128, 0);
        assert(right_first == 0);
        assert(near_i(left_first, 32, 1));
        assert(out[1] == 16384);
        assert(max_abs_ch(out, 128, 1) > max_abs_ch(out, 128, 0) * 4);
        alSourceStop(src);

        /* Left source mirrors the cues. */
        alSource3f(src, AL_POSITION, -2.0f, 0.0f, 0.0f);
        alSourcePlay(src);
        mix_block(out, 128);
        left_first = first_nonzero(out, 128, 0);
        right_first = first_nonzero(out, 128, 1);
        assert(left_first == 0);
        assert(near_i(right_first, 32, 1));
        assert(out[0] == 16384);
        assert(max_abs_ch(out, 128, 0) > max_abs_ch(out, 128, 1) * 4);
        alSourceStop(src);

        /* Front and center stay centered/neutral; behind is darker. */
        alSource3f(src, AL_POSITION, 0.0f, 0.0f, -2.0f);
        alSourcePlay(src);
        mix_block(out, 128);
        assert(out[0] == 16384 && out[1] == 16384);
        assert(first_nonzero(out, 128, 0) == 0);
        assert(first_nonzero(out, 128, 1) == 0);
        assert(out[2] == 0 && out[3] == 0);
        int front_peak = max_abs_ch(out, 128, 0);
        alSourceStop(src);

        alSource3f(src, AL_POSITION, 0.0f, 0.0f, 2.0f);
        alSourcePlay(src);
        mix_block(out, 128);
        int behind_l = max_abs_ch(out, 128, 0);
        int behind_r = max_abs_ch(out, 128, 1);
        assert(first_nonzero(out, 128, 0) == 0);
        assert(first_nonzero(out, 128, 1) == 0);
        assert(behind_l > 8000 && behind_l < front_peak * 3 / 4);
        assert(near_i(behind_l, behind_r, 2));
        alSourceStop(src);

        /* Delay/filter state persists across a 512-frame block boundary. */
        memset(pcm, 0, sizeof pcm);
        pcm[500] = 16384;
        int buf2 = make_buffer(AL_FORMAT_MONO16, pcm, sizeof pcm, 48000);
        alSourcei(src, AL_BUFFER, buf2);
        alSource3f(src, AL_POSITION, 2.0f, 0.0f, 0.0f);
        alSourcePlay(src);
        mix_block(out, 512);
        assert(first_nonzero(out, 512, 1) == 500);
        assert(first_nonzero(out, 512, 0) == -1);
        int16_t next_out[64 * 2];
        mix_block(next_out, 64);
        assert(near_i(first_nonzero(next_out, 64, 0), 20, 1));
        assert(first_nonzero(next_out, 64, 1) == -1);
        alSourceStop(src);

        /* Stop/play resets delay/filter state (no stale impulse tail). */
        alSourcei(src, AL_BUFFER, buf);
        alSource3f(src, AL_POSITION, 2.0f, 0.0f, 0.0f);
        alSourcePlay(src);
        int16_t run_a[16 * 2];
        mix_block(run_a, 16);
        assert(first_nonzero(run_a, 16, 1) == 0);
        assert(first_nonzero(run_a, 16, 0) == -1);
        alSourceStop(src);
        alSourcePlay(src);
        int16_t run_b[16 * 2];
        mix_block(run_b, 16);
        assert(first_nonzero(run_b, 16, 1) == 0);
        assert(run_b[1] == 16384);
        assert(first_nonzero(run_b, 16, 0) == -1);
        alSourceStop(src);

        /* Stereo buffers are unchanged by HRTF. */
        int16_t stereo_pcm[8] = { 1000, -1000, 1000, -1000, 1000, -1000, 1000, -1000 };
        int sbuf = make_buffer(AL_FORMAT_STEREO16, stereo_pcm, sizeof stereo_pcm, 48000);
        alSourcei(src, AL_BUFFER, sbuf);
        alSource3f(src, AL_POSITION, 2.0f, 0.0f, 0.0f);
        alSourcePlay(src);
        mix_block(out, 4);
        assert(near_i(out[0], 1000, 1) && near_i(out[1], -1000, 1));
        assert(near_i(out[2], 1000, 1) && near_i(out[3], -1000, 1));
        alSourceStop(src);

        /* AL_NONE bypasses HRTF like the panning path. */
        alSourcei(src, AL_BUFFER, buf);
        alSourcei(src, AL_DISTANCE_MODEL, AL_NONE);
        alSource3f(src, AL_POSITION, 2.0f, 0.0f, 0.0f);
        alSourcePlay(src);
        mix_block(out, 2);
        assert(out[0] == 16384 && out[1] == 16384);
        alSourceStop(src);

        /* Looped alternating signal stays bounded/stable across blocks. */
        int16_t alt[64];
        for (int i = 0; i < 64; i++) alt[i] = (i & 1) ? -8000 : 8000;
        int abuf = make_buffer(AL_FORMAT_MONO16, alt, sizeof alt, 48000);
        alSourcei(src, AL_BUFFER, abuf);
        alSourcei(src, AL_LOOPING, 1);
        alSourcei(src, AL_DISTANCE_MODEL, AL_INVERSE_DISTANCE_CLAMPED);
        alSource3f(src, AL_POSITION, 2.0f, 0.0f, 0.0f);
        alSourcePlay(src);
        int16_t blk1[512 * 2];
        int16_t blk2[512 * 2];
        int16_t blk3[512 * 2];
        mix_block(blk1, 512);
        mix_block(blk2, 512);
        mix_block(blk3, 512);
        int b1r = max_abs_ch(blk1, 512, 1);
        int b1l = max_abs_ch(blk1, 512, 0);
        int b2r = max_abs_ch(blk2, 512, 1);
        int b2l = max_abs_ch(blk2, 512, 0);
        int b3r = max_abs_ch(blk3, 512, 1);
        int b3l = max_abs_ch(blk3, 512, 0);
        assert(b1r > 7000 && b2r > 7000 && b3r > 7000);
        assert(b1l > 0 && b1l < b1r / 4);
        assert(b2l > 0 && b2l < b2r / 4);
        assert(b3l > 0 && b3l < b3r / 4);
        assert(near_i(b1r, b2r, 16) && near_i(b2r, b3r, 16));
        assert(near_i(b2l, b3l, 16));
        alSourceStop(src);
        alSourcei(src, AL_LOOPING, 0);

        alDeleteSources(1, &src);
        int bufs[3] = { buf, buf2, sbuf };
        alDeleteBuffers(3, bufs);
        alDeleteBuffers(1, &abuf);
        assert(alGetError() == AL_NO_ERROR);

        int attrs_off[] = { ALC_HRTF_SOFT, AL_FALSE, 0 };
        assert(alcResetDeviceSOFT(dev, attrs_off) == AL_TRUE);
        alcGetIntegerv(dev, ALC_HRTF_SOFT, 1, hv);
        assert(hv[0] == AL_FALSE);
        alcGetIntegerv(dev, ALC_HRTF_STATUS_SOFT, 1, hv);
        assert(hv[0] == ALC_HRTF_DISABLED_SOFT);
        assert(alcGetError(dev) == AL_NO_ERROR);
    }

    /* sceAudioOutOutput returns the accepted sample count (e.g. 512) on
     * success; only negative values are errors. */
    assert(!audio_output_error(0x200));
    assert(!audio_output_error(0));
    assert(audio_output_error(-1));

    /* Fresh sources start AL_INITIAL, and setup on a stopped source resets
     * it to AL_INITIAL so Minecraft does not drop async-loaded first sounds. */
    {
        int src = 0;
        alGenSources(1, &src);
        int st = 0;
        alGetSourcei(src, AL_SOURCE_STATE, &st);
        assert(st == AL_INITIAL);
        alSourcef(src, AL_GAIN, 0.5f);
        alGetSourcei(src, AL_SOURCE_STATE, &st);
        assert(st == AL_INITIAL);
        alSourceStop(src);
        alGetSourcei(src, AL_SOURCE_STATE, &st);
        assert(st == AL_STOPPED);
        alSourcef(src, AL_GAIN, 0.75f);
        alGetSourcei(src, AL_SOURCE_STATE, &st);
        assert(st == AL_INITIAL);
        alDeleteSources(1, &src);
        assert(alGetError() == AL_NO_ERROR);
    }

    printf("openal host self-check passed\n");
    return 0;
}
#endif
