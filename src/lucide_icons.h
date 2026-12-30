#pragma once

// Home-screen menu icons converted from Lucide v1.97.0
// (https://github.com/lucide-icons/lucide/releases/tag/1.97.0).
// Only the five icons used by the Home menu are included:
//   play, layers, circle-user-round, library, settings
// Coordinates are Lucide's 24x24 viewBox stroke centerlines; the renderer
// strokes them with the dark-green launcher theme, so no SVG/parser library
// is needed at runtime. License: ISC + Feather MIT (see THIRD_PARTY_NOTICES.md).

#include <stddef.h>

enum LucideIcon {
    LUCIDE_ICON_NONE = -1,
    LUCIDE_PLAY = 0,
    LUCIDE_LAYERS,
    LUCIDE_CIRCLE_USER_ROUND,
    LUCIDE_LIBRARY,
    LUCIDE_SETTINGS,
    LUCIDE_ICON_COUNT
};

struct LucidePoint {
    float x;
    float y;
};

struct LucideStroke {
    const LucidePoint *pts;
    int count;
    bool closed;
};

struct LucideCircle {
    float cx;
    float cy;
    float r;
};

struct LucideIconData {
    const LucideStroke *strokes;
    int stroke_count;
    const LucideCircle *circles;
    int circle_count;
};

static const LucidePoint LUCIDE_PLAY_S0[] = {
    {5.00f, 5.00f}, {5.04f, 4.58f}, {5.17f, 4.18f}, {5.38f, 3.82f}, {5.66f, 3.51f},
    {6.00f, 3.27f}, {6.39f, 3.10f}, {6.80f, 3.01f}, {7.22f, 3.01f}, {7.63f, 3.10f},
    {8.01f, 3.27f}, {20.00f, 10.27f}, {20.34f, 10.52f}, {20.62f, 10.83f}, {20.83f, 11.19f},
    {20.96f, 11.58f}, {21.00f, 12.00f}, {20.96f, 12.41f}, {20.83f, 12.81f}, {20.62f, 13.17f},
    {20.34f, 13.48f}, {20.01f, 13.73f}, {8.01f, 20.73f}, {7.63f, 20.90f}, {7.22f, 20.99f},
    {6.80f, 20.99f}, {6.39f, 20.90f}, {6.00f, 20.73f}, {5.66f, 20.49f}, {5.38f, 20.18f},
    {5.17f, 19.82f}, {5.04f, 19.42f}, {5.00f, 19.00f},
};

static const LucidePoint LUCIDE_LAYERS_S0[] = {
    {12.83f, 2.18f}, {12.42f, 2.05f}, {12.00f, 2.00f}, {11.58f, 2.05f}, {11.17f, 2.18f},
    {2.60f, 6.08f}, {2.42f, 6.18f}, {2.26f, 6.32f}, {2.14f, 6.49f}, {2.05f, 6.69f},
    {2.01f, 6.89f}, {2.01f, 7.10f}, {2.05f, 7.30f}, {2.14f, 7.50f}, {2.26f, 7.67f},
    {2.42f, 7.81f}, {2.60f, 7.91f}, {11.18f, 11.82f}, {11.59f, 11.95f}, {12.01f, 12.00f},
    {12.43f, 11.95f}, {12.84f, 11.82f}, {21.42f, 7.92f}, {21.60f, 7.82f}, {21.76f, 7.68f},
    {21.88f, 7.51f}, {21.97f, 7.31f}, {22.01f, 7.11f}, {22.01f, 6.90f}, {21.97f, 6.70f},
    {21.88f, 6.50f}, {21.76f, 6.33f}, {21.60f, 6.19f}, {21.42f, 6.09f},
};
static const LucidePoint LUCIDE_LAYERS_S1[] = {
    {2.00f, 12.00f}, {2.02f, 12.19f}, {2.07f, 12.37f}, {2.16f, 12.54f}, {2.27f, 12.69f},
    {2.42f, 12.81f}, {2.58f, 12.91f}, {11.18f, 16.82f}, {11.58f, 16.95f}, {12.00f, 17.00f},
    {12.43f, 16.95f}, {12.83f, 16.82f}, {21.41f, 12.92f}, {21.58f, 12.82f}, {21.72f, 12.70f},
    {21.84f, 12.55f}, {21.93f, 12.38f}, {21.98f, 12.19f}, {22.00f, 12.00f},
};
static const LucidePoint LUCIDE_LAYERS_S2[] = {
    {2.00f, 17.00f}, {2.02f, 17.19f}, {2.07f, 17.37f}, {2.16f, 17.54f}, {2.27f, 17.69f},
    {2.42f, 17.81f}, {2.58f, 17.91f}, {11.18f, 21.82f}, {11.58f, 21.95f}, {12.00f, 22.00f},
    {12.43f, 21.95f}, {12.83f, 21.82f}, {21.41f, 17.92f}, {21.58f, 17.82f}, {21.72f, 17.70f},
    {21.84f, 17.55f}, {21.93f, 17.38f}, {21.98f, 17.19f}, {22.00f, 17.00f},
};

static const LucidePoint LUCIDE_CIRCLE_USER_ROUND_S0[] = {
    {17.93f, 20.06f}, {17.58f, 18.80f}, {16.98f, 17.65f}, {16.14f, 16.65f}, {15.10f, 15.86f},
    {13.92f, 15.32f}, {12.65f, 15.03f}, {11.35f, 15.03f}, {10.08f, 15.32f}, {8.90f, 15.86f},
    {7.86f, 16.65f}, {7.02f, 17.65f}, {6.42f, 18.80f}, {6.07f, 20.06f},
};
static const LucideCircle LUCIDE_CIRCLE_USER_ROUND_C[] = {
    {12.00f, 11.00f, 4.00f},
    {12.00f, 12.00f, 10.00f},
};

static const LucidePoint LUCIDE_LIBRARY_S0[] = {
    {16.00f, 6.00f}, {20.00f, 20.00f},
};
static const LucidePoint LUCIDE_LIBRARY_S1[] = {
    {12.00f, 6.00f}, {12.00f, 20.00f},
};
static const LucidePoint LUCIDE_LIBRARY_S2[] = {
    {8.00f, 8.00f}, {8.00f, 20.00f},
};
static const LucidePoint LUCIDE_LIBRARY_S3[] = {
    {4.00f, 4.00f}, {4.00f, 20.00f},
};

static const LucidePoint LUCIDE_SETTINGS_S0[] = {
    {9.67f, 4.14f}, {9.77f, 3.65f}, {9.97f, 3.20f}, {10.25f, 2.80f}, {10.62f, 2.47f},
    {11.04f, 2.22f}, {11.51f, 2.07f}, {12.00f, 2.02f}, {12.49f, 2.07f}, {12.96f, 2.22f},
    {13.38f, 2.47f}, {13.75f, 2.80f}, {14.04f, 3.20f}, {14.23f, 3.65f}, {14.33f, 4.14f},
    {14.43f, 4.62f}, {14.62f, 5.08f}, {14.91f, 5.49f}, {15.28f, 5.82f}, {15.71f, 6.07f},
    {16.19f, 6.22f}, {16.68f, 6.27f}, {17.18f, 6.21f}, {17.65f, 6.05f}, {18.12f, 5.90f},
    {18.60f, 5.84f}, {19.09f, 5.89f}, {19.56f, 6.04f}, {19.99f, 6.29f}, {20.35f, 6.61f},
    {20.64f, 7.01f}, {20.84f, 7.46f}, {20.94f, 7.94f}, {20.94f, 8.43f}, {20.84f, 8.91f},
    {20.64f, 9.36f}, {20.35f, 9.76f}, {19.98f, 10.08f}, {19.60f, 10.41f}, {19.31f, 10.81f},
    {19.10f, 11.26f}, {19.00f, 11.75f}, {19.00f, 12.25f}, {19.10f, 12.73f}, {19.31f, 13.19f},
    {19.60f, 13.59f}, {19.98f, 13.91f}, {20.35f, 14.24f}, {20.64f, 14.64f}, {20.84f, 15.09f},
    {20.94f, 15.57f}, {20.94f, 16.06f}, {20.84f, 16.54f}, {20.64f, 16.99f}, {20.35f, 17.39f},
    {19.99f, 17.71f}, {19.56f, 17.96f}, {19.09f, 18.11f}, {18.60f, 18.16f}, {18.12f, 18.10f},
    {17.65f, 17.95f}, {17.18f, 17.79f}, {16.68f, 17.73f}, {16.19f, 17.78f}, {15.71f, 17.93f},
    {15.28f, 18.18f}, {14.91f, 18.51f}, {14.62f, 18.92f}, {14.43f, 19.37f}, {14.33f, 19.86f},
    {14.23f, 20.35f}, {14.04f, 20.80f}, {13.75f, 21.20f}, {13.38f, 21.53f}, {12.96f, 21.78f},
    {12.49f, 21.93f}, {12.00f, 21.98f}, {11.51f, 21.93f}, {11.04f, 21.78f}, {10.62f, 21.53f},
    {10.25f, 21.20f}, {9.97f, 20.80f}, {9.77f, 20.35f}, {9.67f, 19.86f}, {9.57f, 19.37f},
    {9.38f, 18.92f}, {9.09f, 18.51f}, {8.72f, 18.18f}, {8.29f, 17.93f}, {7.81f, 17.78f},
    {7.32f, 17.73f}, {6.82f, 17.79f}, {6.35f, 17.95f}, {5.88f, 18.10f}, {5.40f, 18.16f},
    {4.91f, 18.11f}, {4.44f, 17.96f}, {4.01f, 17.71f}, {3.65f, 17.39f}, {3.36f, 16.99f},
    {3.16f, 16.54f}, {3.06f, 16.06f}, {3.06f, 15.57f}, {3.16f, 15.09f}, {3.36f, 14.64f},
    {3.65f, 14.24f}, {4.02f, 13.91f}, {4.40f, 13.59f}, {4.69f, 13.19f}, {4.90f, 12.73f},
    {5.00f, 12.25f}, {5.00f, 11.75f}, {4.90f, 11.26f}, {4.69f, 10.81f}, {4.40f, 10.41f},
    {4.02f, 10.08f}, {3.65f, 9.76f}, {3.36f, 9.36f}, {3.16f, 8.91f}, {3.06f, 8.43f},
    {3.06f, 7.94f}, {3.16f, 7.46f}, {3.36f, 7.01f}, {3.65f, 6.62f}, {4.01f, 6.29f},
    {4.44f, 6.04f}, {4.91f, 5.89f}, {5.40f, 5.84f}, {5.88f, 5.90f}, {6.35f, 6.05f},
    {6.82f, 6.21f}, {7.32f, 6.27f}, {7.81f, 6.22f}, {8.29f, 6.07f}, {8.72f, 5.82f},
    {9.09f, 5.49f}, {9.38f, 5.08f}, {9.57f, 4.62f}, {9.67f, 4.14f},
};
static const LucideCircle LUCIDE_SETTINGS_C[] = {
    {12.00f, 12.00f, 3.00f},
};

static const LucideStroke LUCIDE_PLAY_STROKES[] = {
    {LUCIDE_PLAY_S0, 33, true},
};

static const LucideStroke LUCIDE_LAYERS_STROKES[] = {
    {LUCIDE_LAYERS_S0, 34, true},
    {LUCIDE_LAYERS_S1, 19, false},
    {LUCIDE_LAYERS_S2, 19, false},
};

static const LucideStroke LUCIDE_CIRCLE_USER_ROUND_STROKES[] = {
    {LUCIDE_CIRCLE_USER_ROUND_S0, 14, false},
};

static const LucideStroke LUCIDE_LIBRARY_STROKES[] = {
    {LUCIDE_LIBRARY_S0, 2, false},
    {LUCIDE_LIBRARY_S1, 2, false},
    {LUCIDE_LIBRARY_S2, 2, false},
    {LUCIDE_LIBRARY_S3, 2, false},
};

static const LucideStroke LUCIDE_SETTINGS_STROKES[] = {
    {LUCIDE_SETTINGS_S0, 139, false},
};

static const LucideIconData LUCIDE_ICON_DATA[LUCIDE_ICON_COUNT] = {
    {LUCIDE_PLAY_STROKES, 1, nullptr, 0}, // play
    {LUCIDE_LAYERS_STROKES, 3, nullptr, 0}, // layers
    {LUCIDE_CIRCLE_USER_ROUND_STROKES, 1, LUCIDE_CIRCLE_USER_ROUND_C, 2}, // circle-user-round
    {LUCIDE_LIBRARY_STROKES, 4, nullptr, 0}, // library
    {LUCIDE_SETTINGS_STROKES, 1, LUCIDE_SETTINGS_C, 1}, // settings
};
