#pragma once

// Launcher menu icons converted from Lucide v1.97.0
// (https://github.com/lucide-icons/lucide/releases/tag/1.97.0).
// Only the icons used by the launcher are included. Coordinates are Lucide's
// 24x24 viewBox stroke centerlines; the renderer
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
    LUCIDE_ARROW_LEFT,
    LUCIDE_GAMEPAD_2,
    LUCIDE_USER_ROUND,
    LUCIDE_SLIDERS_HORIZONTAL,
    LUCIDE_LOG_IN,
    LUCIDE_BUG,
    LUCIDE_WIFI,
    LUCIDE_REFRESH_CW,
    LUCIDE_BELL,
    LUCIDE_PENCIL,
    LUCIDE_CPU,
    LUCIDE_TERMINAL,
    LUCIDE_ACTIVITY,
    LUCIDE_TRASH,
    LUCIDE_PACKAGE_PLUS,
    LUCIDE_SPARKLES,
    LUCIDE_STORE,
    LUCIDE_IMAGE,
    LUCIDE_PALETTE,
    LUCIDE_GLOBE,
    LUCIDE_ARCHIVE,
    LUCIDE_ROTATE_CCW,
    LUCIDE_DOWNLOAD,
    LUCIDE_UPLOAD,
    LUCIDE_TRIANGLE_EXCLAMATION_POINT,
    LUCIDE_MONITOR,
    LUCIDE_GAUGE,
    LUCIDE_FUNNEL,
    LUCIDE_SEARCH,
    LUCIDE_PACKAGE,
    LUCIDE_WRENCH,
    LUCIDE_CHECK,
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

static const LucidePoint LUCIDE_ARROW_LEFT_S0[] = {
    {12.00f, 19.00f}, {5.00f, 12.00f}, {12.00f, 5.00f},
};
static const LucidePoint LUCIDE_ARROW_LEFT_S1[] = {
    {19.00f, 12.00f}, {5.00f, 12.00f},
};

static const LucidePoint LUCIDE_GAMEPAD_2_S0[] = {
    {17.32f, 5.00f}, {6.68f, 5.00f}, {5.85f, 5.09f}, {5.05f, 5.35f}, {4.33f, 5.77f},
    {3.70f, 6.33f}, {3.21f, 7.01f}, {2.87f, 7.77f}, {2.70f, 8.59f}, {2.68f, 8.74f},
    {2.66f, 8.92f}, {2.63f, 9.18f}, {2.59f, 9.53f}, {2.54f, 9.94f}, {2.49f, 10.41f},
    {2.43f, 10.93f}, {2.37f, 11.48f}, {2.31f, 12.04f}, {2.25f, 12.62f}, {2.20f, 13.20f},
    {2.14f, 13.77f}, {2.10f, 14.31f}, {2.06f, 14.81f}, {2.03f, 15.27f}, {2.01f, 15.67f},
    {2.00f, 16.00f}, {2.08f, 16.67f}, {2.30f, 17.30f}, {2.65f, 17.87f}, {3.13f, 18.35f},
    {3.70f, 18.70f}, {4.33f, 18.92f}, {5.00f, 19.00f}, {5.18f, 18.99f}, {5.35f, 18.98f},
    {5.51f, 18.95f}, {5.66f, 18.91f}, {5.81f, 18.87f}, {5.94f, 18.82f}, {6.07f, 18.75f},
    {6.19f, 18.69f}, {6.30f, 18.61f}, {6.41f, 18.54f}, {6.52f, 18.45f}, {6.62f, 18.37f},
    {6.72f, 18.28f}, {6.81f, 18.19f}, {6.91f, 18.09f}, {7.00f, 18.00f}, {8.41f, 16.59f},
    {8.72f, 16.34f}, {9.06f, 16.15f}, {9.44f, 16.04f}, {9.83f, 16.00f}, {14.17f, 16.00f},
    {14.56f, 16.04f}, {14.94f, 16.15f}, {15.28f, 16.34f}, {15.59f, 16.59f}, {17.00f, 18.00f},
    {17.09f, 18.09f}, {17.19f, 18.19f}, {17.28f, 18.28f}, {17.38f, 18.37f}, {17.48f, 18.45f},
    {17.59f, 18.54f}, {17.70f, 18.61f}, {17.81f, 18.69f}, {17.93f, 18.75f}, {18.06f, 18.82f},
    {18.19f, 18.87f}, {18.34f, 18.91f}, {18.49f, 18.95f}, {18.65f, 18.98f}, {18.82f, 18.99f},
    {19.00f, 19.00f}, {19.67f, 18.92f}, {20.30f, 18.70f}, {20.87f, 18.35f}, {21.35f, 17.87f},
    {21.70f, 17.30f}, {21.92f, 16.67f}, {22.00f, 16.00f}, {21.99f, 15.67f}, {21.97f, 15.27f},
    {21.94f, 14.81f}, {21.90f, 14.31f}, {21.86f, 13.77f}, {21.80f, 13.20f}, {21.75f, 12.62f},
    {21.69f, 12.04f}, {21.63f, 11.47f}, {21.57f, 10.93f}, {21.51f, 10.41f}, {21.46f, 9.94f},
    {21.41f, 9.53f}, {21.37f, 9.18f}, {21.34f, 8.92f}, {21.32f, 8.74f}, {21.31f, 8.73f},
    {21.31f, 8.72f}, {21.31f, 8.70f}, {21.31f, 8.69f}, {21.31f, 8.68f}, {21.31f, 8.67f},
    {21.30f, 8.65f}, {21.30f, 8.64f}, {21.30f, 8.63f}, {21.30f, 8.62f}, {21.30f, 8.60f},
    {21.30f, 8.59f}, {21.13f, 7.77f}, {20.79f, 7.01f}, {20.30f, 6.33f}, {19.67f, 5.77f},
    {18.95f, 5.35f}, {18.15f, 5.09f}, {17.32f, 5.00f},
};
static const LucidePoint LUCIDE_GAMEPAD_2_S1[] = {
    {6.00f, 11.00f}, {10.00f, 11.00f},
};
static const LucidePoint LUCIDE_GAMEPAD_2_S2[] = {
    {8.00f, 9.00f}, {8.00f, 13.00f},
};
static const LucidePoint LUCIDE_GAMEPAD_2_S3[] = {
    {15.00f, 12.00f}, {15.01f, 12.00f},
};
static const LucidePoint LUCIDE_GAMEPAD_2_S4[] = {
    {18.00f, 10.00f}, {18.01f, 10.00f},
};

static const LucidePoint LUCIDE_USER_ROUND_S0[] = {
    {20.00f, 21.00f}, {19.80f, 19.22f}, {19.21f, 17.53f}, {18.25f, 16.01f}, {16.99f, 14.75f},
    {15.47f, 13.79f}, {13.78f, 13.20f}, {12.00f, 13.00f}, {10.22f, 13.20f}, {8.53f, 13.79f},
    {7.01f, 14.75f}, {5.75f, 16.01f}, {4.79f, 17.53f}, {4.20f, 19.22f}, {4.00f, 21.00f},
};
static const LucideCircle LUCIDE_USER_ROUND_C[] = {
    {12.00f, 8.00f, 5.00f},
};

static const LucidePoint LUCIDE_SLIDERS_HORIZONTAL_S0[] = {
    {10.00f, 5.00f}, {3.00f, 5.00f},
};
static const LucidePoint LUCIDE_SLIDERS_HORIZONTAL_S1[] = {
    {12.00f, 19.00f}, {3.00f, 19.00f},
};
static const LucidePoint LUCIDE_SLIDERS_HORIZONTAL_S2[] = {
    {14.00f, 3.00f}, {14.00f, 7.00f},
};
static const LucidePoint LUCIDE_SLIDERS_HORIZONTAL_S3[] = {
    {16.00f, 17.00f}, {16.00f, 21.00f},
};
static const LucidePoint LUCIDE_SLIDERS_HORIZONTAL_S4[] = {
    {21.00f, 12.00f}, {12.00f, 12.00f},
};
static const LucidePoint LUCIDE_SLIDERS_HORIZONTAL_S5[] = {
    {21.00f, 19.00f}, {16.00f, 19.00f},
};
static const LucidePoint LUCIDE_SLIDERS_HORIZONTAL_S6[] = {
    {21.00f, 5.00f}, {14.00f, 5.00f},
};
static const LucidePoint LUCIDE_SLIDERS_HORIZONTAL_S7[] = {
    {8.00f, 10.00f}, {8.00f, 14.00f},
};
static const LucidePoint LUCIDE_SLIDERS_HORIZONTAL_S8[] = {
    {8.00f, 12.00f}, {3.00f, 12.00f},
};

static const LucidePoint LUCIDE_LOG_IN_S0[] = {
    {10.00f, 17.00f}, {15.00f, 12.00f}, {10.00f, 7.00f},
};
static const LucidePoint LUCIDE_LOG_IN_S1[] = {
    {15.00f, 12.00f}, {3.00f, 12.00f},
};
static const LucidePoint LUCIDE_LOG_IN_S2[] = {
    {15.00f, 3.00f}, {19.00f, 3.00f}, {19.45f, 3.05f}, {19.87f, 3.20f}, {20.25f, 3.44f},
    {20.56f, 3.75f}, {20.80f, 4.13f}, {20.95f, 4.55f}, {21.00f, 5.00f}, {21.00f, 19.00f},
    {20.95f, 19.45f}, {20.80f, 19.87f}, {20.56f, 20.25f}, {20.25f, 20.56f}, {19.87f, 20.80f},
    {19.45f, 20.95f}, {19.00f, 21.00f}, {15.00f, 21.00f},
};

static const LucidePoint LUCIDE_BUG_S0[] = {
    {12.00f, 20.00f}, {12.00f, 11.00f},
};
static const LucidePoint LUCIDE_BUG_S1[] = {
    {14.00f, 7.00f}, {14.89f, 7.10f}, {15.74f, 7.40f}, {16.49f, 7.87f}, {17.13f, 8.51f},
    {17.60f, 9.26f}, {17.90f, 10.11f}, {18.00f, 11.00f}, {18.00f, 14.00f}, {17.85f, 15.34f},
    {17.41f, 16.60f}, {16.69f, 17.74f}, {15.74f, 18.69f}, {14.60f, 19.41f}, {13.34f, 19.85f},
    {12.00f, 20.00f}, {10.66f, 19.85f}, {9.40f, 19.41f}, {8.26f, 18.69f}, {7.31f, 17.74f},
    {6.59f, 16.60f}, {6.15f, 15.34f}, {6.00f, 14.00f}, {6.00f, 11.00f}, {6.10f, 10.11f},
    {6.40f, 9.26f}, {6.87f, 8.51f}, {7.51f, 7.87f}, {8.26f, 7.40f}, {9.11f, 7.10f},
    {10.00f, 7.00f},
};
static const LucidePoint LUCIDE_BUG_S2[] = {
    {14.12f, 3.88f}, {16.00f, 2.00f},
};
static const LucidePoint LUCIDE_BUG_S3[] = {
    {21.00f, 21.00f}, {20.91f, 20.14f}, {20.63f, 19.31f}, {20.18f, 18.57f}, {19.58f, 17.94f},
    {18.86f, 17.45f}, {18.05f, 17.14f}, {17.19f, 17.00f},
};
static const LucidePoint LUCIDE_BUG_S4[] = {
    {21.00f, 5.00f}, {20.91f, 5.83f}, {20.66f, 6.62f}, {20.24f, 7.34f}, {19.69f, 7.96f},
    {19.02f, 8.45f}, {18.26f, 8.79f}, {17.45f, 8.97f},
};
static const LucidePoint LUCIDE_BUG_S5[] = {
    {22.00f, 13.00f}, {18.00f, 13.00f},
};
static const LucidePoint LUCIDE_BUG_S6[] = {
    {3.00f, 21.00f}, {3.09f, 20.14f}, {3.37f, 19.31f}, {3.82f, 18.57f}, {4.42f, 17.94f},
    {5.14f, 17.45f}, {5.95f, 17.14f}, {6.81f, 17.00f},
};
static const LucidePoint LUCIDE_BUG_S7[] = {
    {3.00f, 5.00f}, {3.09f, 5.83f}, {3.34f, 6.62f}, {3.76f, 7.34f}, {4.31f, 7.96f},
    {4.98f, 8.45f}, {5.74f, 8.79f}, {6.55f, 8.97f},
};
static const LucidePoint LUCIDE_BUG_S8[] = {
    {6.00f, 13.00f}, {2.00f, 13.00f},
};
static const LucidePoint LUCIDE_BUG_S9[] = {
    {8.00f, 2.00f}, {9.88f, 3.88f},
};
static const LucidePoint LUCIDE_BUG_S10[] = {
    {9.00f, 7.13f}, {9.00f, 6.00f}, {9.08f, 5.33f}, {9.30f, 4.70f}, {9.65f, 4.13f},
    {10.13f, 3.65f}, {10.70f, 3.30f}, {11.33f, 3.08f}, {12.00f, 3.00f}, {12.67f, 3.08f},
    {13.30f, 3.30f}, {13.87f, 3.65f}, {14.35f, 4.13f}, {14.70f, 4.70f}, {14.92f, 5.33f},
    {15.00f, 6.00f}, {15.00f, 7.13f},
};

static const LucidePoint LUCIDE_WIFI_S0[] = {
    {12.00f, 20.00f}, {12.01f, 20.00f},
};
static const LucidePoint LUCIDE_WIFI_S1[] = {
    {2.00f, 8.82f}, {4.53f, 6.99f}, {7.38f, 5.73f}, {10.44f, 5.08f}, {13.56f, 5.08f},
    {16.62f, 5.73f}, {19.47f, 6.99f}, {22.00f, 8.82f},
};
static const LucidePoint LUCIDE_WIFI_S2[] = {
    {5.00f, 12.86f}, {6.74f, 11.50f}, {8.74f, 10.55f}, {10.89f, 10.06f}, {13.11f, 10.06f},
    {15.26f, 10.55f}, {17.26f, 11.50f}, {19.00f, 12.86f},
};
static const LucidePoint LUCIDE_WIFI_S3[] = {
    {8.50f, 16.43f}, {9.37f, 15.75f}, {10.37f, 15.27f}, {11.45f, 15.03f}, {12.55f, 15.03f},
    {13.63f, 15.27f}, {14.63f, 15.75f}, {15.50f, 16.43f},
};

static const LucidePoint LUCIDE_REFRESH_CW_S0[] = {
    {3.00f, 12.00f}, {3.23f, 10.00f}, {3.89f, 8.10f}, {4.96f, 6.39f}, {6.39f, 4.96f},
    {8.10f, 3.89f}, {10.00f, 3.23f}, {12.00f, 3.00f}, {13.85f, 3.18f}, {15.64f, 3.72f},
    {17.28f, 4.58f}, {18.74f, 5.74f}, {21.00f, 8.00f},
};
static const LucidePoint LUCIDE_REFRESH_CW_S1[] = {
    {21.00f, 3.00f}, {21.00f, 8.00f}, {16.00f, 8.00f},
};
static const LucidePoint LUCIDE_REFRESH_CW_S2[] = {
    {21.00f, 12.00f}, {20.77f, 14.00f}, {20.11f, 15.90f}, {19.04f, 17.61f}, {17.61f, 19.04f},
    {15.90f, 20.11f}, {14.00f, 20.77f}, {12.00f, 21.00f}, {10.15f, 20.82f}, {8.36f, 20.28f},
    {6.72f, 19.42f}, {5.26f, 18.26f}, {3.00f, 16.00f},
};
static const LucidePoint LUCIDE_REFRESH_CW_S3[] = {
    {8.00f, 16.00f}, {3.00f, 16.00f}, {3.00f, 21.00f},
};

static const LucidePoint LUCIDE_BELL_S0[] = {
    {10.27f, 21.00f}, {10.51f, 21.34f}, {10.82f, 21.62f}, {11.19f, 21.83f}, {11.58f, 21.96f},
    {12.00f, 22.00f}, {12.42f, 21.96f}, {12.81f, 21.83f}, {13.18f, 21.62f}, {13.49f, 21.34f},
    {13.73f, 21.00f},
};
static const LucidePoint LUCIDE_BELL_S1[] = {
    {3.26f, 15.33f}, {3.14f, 15.49f}, {3.05f, 15.69f}, {3.01f, 15.89f}, {3.01f, 16.10f},
    {3.05f, 16.31f}, {3.13f, 16.50f}, {3.26f, 16.67f}, {3.41f, 16.81f}, {3.59f, 16.91f},
    {3.79f, 16.98f}, {4.00f, 17.00f}, {20.00f, 17.00f}, {20.21f, 16.98f}, {20.41f, 16.91f},
    {20.59f, 16.81f}, {20.74f, 16.67f}, {20.87f, 16.50f}, {20.95f, 16.31f}, {21.00f, 16.10f},
    {20.99f, 15.89f}, {20.95f, 15.69f}, {20.86f, 15.50f}, {20.74f, 15.33f}, {20.49f, 15.07f},
    {20.24f, 14.80f}, {19.99f, 14.53f}, {19.75f, 14.24f}, {19.52f, 13.93f}, {19.29f, 13.59f},
    {19.07f, 13.23f}, {18.87f, 12.84f}, {18.68f, 12.41f}, {18.52f, 11.93f}, {18.37f, 11.42f},
    {18.24f, 10.85f}, {18.14f, 10.23f}, {18.06f, 9.55f}, {18.02f, 8.81f}, {18.00f, 8.00f},
    {17.85f, 6.66f}, {17.41f, 5.40f}, {16.69f, 4.26f}, {15.74f, 3.31f}, {14.60f, 2.59f},
    {13.34f, 2.15f}, {12.00f, 2.00f}, {10.66f, 2.15f}, {9.40f, 2.59f}, {8.26f, 3.31f},
    {7.31f, 4.26f}, {6.59f, 5.40f}, {6.15f, 6.66f}, {6.00f, 8.00f}, {5.98f, 8.81f},
    {5.94f, 9.55f}, {5.86f, 10.23f}, {5.76f, 10.85f}, {5.63f, 11.42f}, {5.48f, 11.93f},
    {5.31f, 12.41f}, {5.13f, 12.84f}, {4.93f, 13.23f}, {4.71f, 13.59f}, {4.49f, 13.93f},
    {4.25f, 14.24f}, {4.01f, 14.53f}, {3.76f, 14.80f}, {3.51f, 15.07f}, {3.26f, 15.33f},
};

static const LucidePoint LUCIDE_PENCIL_S0[] = {
    {21.17f, 6.81f}, {21.57f, 6.32f}, {21.84f, 5.75f}, {21.98f, 5.13f}, {21.98f, 4.50f},
    {21.84f, 3.89f}, {21.57f, 3.32f}, {21.17f, 2.83f}, {20.68f, 2.43f}, {20.11f, 2.16f},
    {19.50f, 2.02f}, {18.87f, 2.02f}, {18.25f, 2.16f}, {17.68f, 2.43f}, {17.19f, 2.83f},
    {3.84f, 16.17f}, {3.68f, 16.36f}, {3.54f, 16.56f}, {3.43f, 16.78f}, {3.34f, 17.00f},
    {2.02f, 21.36f}, {2.00f, 21.46f}, {2.00f, 21.57f}, {2.03f, 21.67f}, {2.08f, 21.77f},
    {2.15f, 21.85f}, {2.23f, 21.92f}, {2.33f, 21.97f}, {2.43f, 21.99f}, {2.54f, 22.00f},
    {2.64f, 21.98f}, {7.00f, 20.66f}, {7.23f, 20.57f}, {7.44f, 20.46f}, {7.64f, 20.32f},
    {7.83f, 20.16f},
};
static const LucidePoint LUCIDE_PENCIL_S1[] = {
    {15.00f, 5.00f}, {19.00f, 9.00f},
};

static const LucidePoint LUCIDE_CPU_S0[] = {
    {12.00f, 20.00f}, {12.00f, 22.00f},
};
static const LucidePoint LUCIDE_CPU_S1[] = {
    {12.00f, 2.00f}, {12.00f, 4.00f},
};
static const LucidePoint LUCIDE_CPU_S2[] = {
    {17.00f, 20.00f}, {17.00f, 22.00f},
};
static const LucidePoint LUCIDE_CPU_S3[] = {
    {17.00f, 2.00f}, {17.00f, 4.00f},
};
static const LucidePoint LUCIDE_CPU_S4[] = {
    {2.00f, 12.00f}, {4.00f, 12.00f},
};
static const LucidePoint LUCIDE_CPU_S5[] = {
    {2.00f, 17.00f}, {4.00f, 17.00f},
};
static const LucidePoint LUCIDE_CPU_S6[] = {
    {2.00f, 7.00f}, {4.00f, 7.00f},
};
static const LucidePoint LUCIDE_CPU_S7[] = {
    {20.00f, 12.00f}, {22.00f, 12.00f},
};
static const LucidePoint LUCIDE_CPU_S8[] = {
    {20.00f, 17.00f}, {22.00f, 17.00f},
};
static const LucidePoint LUCIDE_CPU_S9[] = {
    {20.00f, 7.00f}, {22.00f, 7.00f},
};
static const LucidePoint LUCIDE_CPU_S10[] = {
    {7.00f, 20.00f}, {7.00f, 22.00f},
};
static const LucidePoint LUCIDE_CPU_S11[] = {
    {7.00f, 2.00f}, {7.00f, 4.00f},
};
static const LucidePoint LUCIDE_CPU_S12[] = {
    {6.00f, 4.00f}, {18.00f, 4.00f}, {18.77f, 4.15f}, {19.41f, 4.59f}, {19.85f, 5.23f},
    {20.00f, 6.00f}, {19.85f, 18.77f}, {19.41f, 19.41f}, {18.77f, 19.85f}, {18.00f, 20.00f},
    {5.23f, 19.85f}, {4.59f, 19.41f}, {4.15f, 18.77f}, {4.00f, 18.00f}, {4.15f, 5.23f},
    {4.59f, 4.59f}, {5.23f, 4.15f}, {6.00f, 4.00f}, {6.00f, 4.00f},
};
static const LucidePoint LUCIDE_CPU_S13[] = {
    {9.00f, 8.00f}, {15.00f, 8.00f}, {15.38f, 8.08f}, {15.71f, 8.29f}, {15.92f, 8.62f},
    {16.00f, 9.00f}, {15.92f, 15.38f}, {15.71f, 15.71f}, {15.38f, 15.92f}, {15.00f, 16.00f},
    {8.62f, 15.92f}, {8.29f, 15.71f}, {8.08f, 15.38f}, {8.00f, 15.00f}, {8.08f, 8.62f},
    {8.29f, 8.29f}, {8.62f, 8.08f}, {9.00f, 8.00f}, {9.00f, 8.00f},
};

static const LucidePoint LUCIDE_TERMINAL_S0[] = {
    {12.00f, 19.00f}, {20.00f, 19.00f},
};
static const LucidePoint LUCIDE_TERMINAL_S1[] = {
    {4.00f, 17.00f}, {10.00f, 11.00f}, {4.00f, 5.00f},
};

static const LucidePoint LUCIDE_ACTIVITY_S0[] = {
    {22.00f, 12.00f}, {19.52f, 12.00f}, {19.09f, 12.05f}, {18.68f, 12.18f}, {18.31f, 12.40f},
    {17.99f, 12.70f}, {17.75f, 13.06f}, {17.59f, 13.46f}, {15.24f, 21.82f}, {15.22f, 21.87f},
    {15.19f, 21.91f}, {15.15f, 21.95f}, {15.10f, 21.98f}, {15.05f, 21.99f}, {15.00f, 22.00f},
    {14.95f, 21.99f}, {14.90f, 21.98f}, {14.85f, 21.95f}, {14.81f, 21.91f}, {14.78f, 21.87f},
    {14.76f, 21.82f}, {9.24f, 2.18f}, {9.22f, 2.13f}, {9.19f, 2.09f}, {9.15f, 2.05f},
    {9.10f, 2.02f}, {9.05f, 2.01f}, {9.00f, 2.00f}, {8.95f, 2.01f}, {8.90f, 2.02f},
    {8.85f, 2.05f}, {8.81f, 2.09f}, {8.78f, 2.13f}, {8.76f, 2.18f}, {6.41f, 10.54f},
    {6.25f, 10.94f}, {6.01f, 11.30f}, {5.69f, 11.59f}, {5.33f, 11.81f}, {4.92f, 11.95f},
    {4.49f, 12.00f}, {2.00f, 12.00f},
};

static const LucidePoint LUCIDE_TRASH_S0[] = {
    {10.00f, 11.00f}, {10.00f, 17.00f},
};
static const LucidePoint LUCIDE_TRASH_S1[] = {
    {14.00f, 11.00f}, {14.00f, 17.00f},
};
static const LucidePoint LUCIDE_TRASH_S2[] = {
    {19.00f, 6.00f}, {19.00f, 20.00f}, {18.95f, 20.45f}, {18.80f, 20.87f}, {18.56f, 21.25f},
    {18.25f, 21.56f}, {17.87f, 21.80f}, {17.45f, 21.95f}, {17.00f, 22.00f}, {7.00f, 22.00f},
    {6.55f, 21.95f}, {6.13f, 21.80f}, {5.75f, 21.56f}, {5.44f, 21.25f}, {5.20f, 20.87f},
    {5.05f, 20.45f}, {5.00f, 20.00f}, {5.00f, 6.00f},
};
static const LucidePoint LUCIDE_TRASH_S3[] = {
    {3.00f, 6.00f}, {21.00f, 6.00f},
};
static const LucidePoint LUCIDE_TRASH_S4[] = {
    {8.00f, 6.00f}, {8.00f, 4.00f}, {8.05f, 3.55f}, {8.20f, 3.13f}, {8.44f, 2.75f},
    {8.75f, 2.44f}, {9.13f, 2.20f}, {9.55f, 2.05f}, {10.00f, 2.00f}, {14.00f, 2.00f},
    {14.45f, 2.05f}, {14.87f, 2.20f}, {15.25f, 2.44f}, {15.56f, 2.75f}, {15.80f, 3.13f},
    {15.95f, 3.55f}, {16.00f, 4.00f}, {16.00f, 6.00f},
};

static const LucidePoint LUCIDE_PACKAGE_PLUS_S0[] = {
    {12.00f, 22.00f}, {12.00f, 12.00f},
};
static const LucidePoint LUCIDE_PACKAGE_PLUS_S1[] = {
    {16.00f, 17.00f}, {22.00f, 17.00f},
};
static const LucidePoint LUCIDE_PACKAGE_PLUS_S2[] = {
    {19.00f, 14.00f}, {19.00f, 20.00f},
};
static const LucidePoint LUCIDE_PACKAGE_PLUS_S3[] = {
    {21.00f, 10.54f}, {21.00f, 8.00f}, {20.96f, 7.58f}, {20.83f, 7.19f}, {20.62f, 6.83f},
    {20.34f, 6.52f}, {20.00f, 6.27f}, {13.00f, 2.27f}, {12.62f, 2.10f}, {12.21f, 2.01f},
    {11.79f, 2.01f}, {11.38f, 2.10f}, {11.00f, 2.27f}, {4.00f, 6.27f}, {3.66f, 6.52f},
    {3.38f, 6.83f}, {3.17f, 7.19f}, {3.04f, 7.58f}, {3.00f, 8.00f}, {3.00f, 16.00f},
    {3.04f, 16.42f}, {3.17f, 16.81f}, {3.38f, 17.17f}, {3.66f, 17.48f}, {4.00f, 17.73f},
    {11.00f, 21.73f}, {11.38f, 21.90f}, {11.79f, 21.99f}, {12.21f, 21.99f}, {12.62f, 21.90f},
    {13.00f, 21.73f}, {14.68f, 20.78f},
};
static const LucidePoint LUCIDE_PACKAGE_PLUS_S4[] = {
    {3.29f, 7.00f}, {12.00f, 12.00f}, {20.71f, 7.00f},
};
static const LucidePoint LUCIDE_PACKAGE_PLUS_S5[] = {
    {7.50f, 4.27f}, {16.50f, 9.42f},
};

static const LucidePoint LUCIDE_SPARKLES_S0[] = {
    {11.02f, 2.81f}, {11.08f, 2.61f}, {11.18f, 2.42f}, {11.32f, 2.26f}, {11.49f, 2.14f},
    {11.69f, 2.05f}, {11.89f, 2.00f}, {12.11f, 2.00f}, {12.31f, 2.05f}, {12.51f, 2.14f},
    {12.68f, 2.26f}, {12.82f, 2.42f}, {12.92f, 2.61f}, {12.98f, 2.81f}, {14.03f, 8.37f},
    {14.15f, 8.75f}, {14.33f, 9.11f}, {14.59f, 9.41f}, {14.89f, 9.67f}, {15.25f, 9.85f},
    {15.63f, 9.97f}, {21.19f, 11.02f}, {21.39f, 11.08f}, {21.58f, 11.18f}, {21.74f, 11.32f},
    {21.86f, 11.49f}, {21.95f, 11.69f}, {22.00f, 11.89f}, {22.00f, 12.11f}, {21.95f, 12.31f},
    {21.86f, 12.51f}, {21.74f, 12.68f}, {21.58f, 12.82f}, {21.39f, 12.92f}, {21.19f, 12.98f},
    {15.63f, 14.03f}, {15.25f, 14.15f}, {14.89f, 14.33f}, {14.59f, 14.59f}, {14.33f, 14.89f},
    {14.15f, 15.25f}, {14.03f, 15.63f}, {12.98f, 21.19f}, {12.92f, 21.39f}, {12.82f, 21.58f},
    {12.68f, 21.74f}, {12.51f, 21.86f}, {12.31f, 21.95f}, {12.11f, 22.00f}, {11.89f, 22.00f},
    {11.69f, 21.95f}, {11.49f, 21.86f}, {11.32f, 21.74f}, {11.18f, 21.58f}, {11.08f, 21.39f},
    {11.02f, 21.19f}, {9.97f, 15.63f}, {9.85f, 15.25f}, {9.67f, 14.89f}, {9.41f, 14.59f},
    {9.11f, 14.33f}, {8.75f, 14.15f}, {8.37f, 14.03f}, {2.81f, 12.98f}, {2.61f, 12.92f},
    {2.42f, 12.82f}, {2.26f, 12.68f}, {2.14f, 12.51f}, {2.05f, 12.31f}, {2.00f, 12.11f},
    {2.00f, 11.89f}, {2.05f, 11.69f}, {2.14f, 11.49f}, {2.26f, 11.32f}, {2.42f, 11.18f},
    {2.61f, 11.08f}, {2.81f, 11.02f}, {8.37f, 9.97f}, {8.75f, 9.85f}, {9.11f, 9.67f},
    {9.41f, 9.41f}, {9.67f, 9.11f}, {9.85f, 8.75f}, {9.97f, 8.37f},
};
static const LucidePoint LUCIDE_SPARKLES_S1[] = {
    {20.00f, 2.00f}, {20.00f, 6.00f},
};
static const LucidePoint LUCIDE_SPARKLES_S2[] = {
    {22.00f, 4.00f}, {18.00f, 4.00f},
};
static const LucideCircle LUCIDE_SPARKLES_C[] = {
    {4.00f, 20.00f, 2.00f},
};

static const LucidePoint LUCIDE_STORE_S0[] = {
    {15.00f, 21.00f}, {15.00f, 16.00f}, {14.97f, 15.78f}, {14.90f, 15.57f}, {14.78f, 15.38f},
    {14.62f, 15.22f}, {14.43f, 15.10f}, {14.22f, 15.03f}, {14.00f, 15.00f}, {10.00f, 15.00f},
    {9.78f, 15.03f}, {9.57f, 15.10f}, {9.38f, 15.22f}, {9.22f, 15.38f}, {9.10f, 15.57f},
    {9.03f, 15.78f}, {9.00f, 16.00f}, {9.00f, 21.00f},
};
static const LucidePoint LUCIDE_STORE_S1[] = {
    {17.77f, 10.31f}, {17.58f, 10.16f}, {17.36f, 10.06f}, {17.12f, 10.01f}, {16.88f, 10.01f},
    {16.64f, 10.06f}, {16.42f, 10.16f}, {16.23f, 10.31f}, {15.79f, 10.64f}, {15.30f, 10.87f},
    {14.77f, 10.99f}, {14.23f, 10.99f}, {13.70f, 10.87f}, {13.21f, 10.64f}, {12.77f, 10.31f},
    {12.58f, 10.16f}, {12.36f, 10.06f}, {12.12f, 10.01f}, {11.88f, 10.01f}, {11.64f, 10.06f},
    {11.42f, 10.16f}, {11.23f, 10.31f}, {10.79f, 10.64f}, {10.30f, 10.87f}, {9.77f, 10.99f},
    {9.23f, 10.99f}, {8.70f, 10.87f}, {8.21f, 10.64f}, {7.77f, 10.31f}, {7.58f, 10.16f},
    {7.36f, 10.06f}, {7.12f, 10.01f}, {6.88f, 10.01f}, {6.64f, 10.06f}, {6.42f, 10.16f},
    {6.23f, 10.31f}, {5.81f, 10.63f}, {5.34f, 10.86f}, {4.82f, 10.98f}, {4.30f, 10.99f},
    {3.78f, 10.90f}, {3.30f, 10.69f}, {2.87f, 10.40f}, {2.51f, 10.01f}, {2.24f, 9.56f},
    {2.06f, 9.07f}, {2.00f, 8.55f}, {2.05f, 8.02f}, {2.20f, 7.52f}, {2.46f, 7.06f},
    {5.34f, 2.88f}, {5.59f, 2.58f}, {5.90f, 2.33f}, {6.24f, 2.15f}, {6.61f, 2.04f},
    {7.00f, 2.00f}, {17.00f, 2.00f}, {17.39f, 2.04f}, {17.76f, 2.15f}, {18.10f, 2.33f},
    {18.40f, 2.57f}, {18.65f, 2.87f}, {21.55f, 7.07f}, {21.80f, 7.52f}, {21.96f, 8.03f},
    {22.00f, 8.55f}, {21.94f, 9.07f}, {21.77f, 9.57f}, {21.49f, 10.02f}, {21.13f, 10.40f},
    {20.70f, 10.70f}, {20.22f, 10.90f}, {19.70f, 11.00f}, {19.17f, 10.98f}, {18.66f, 10.86f},
    {18.19f, 10.63f}, {17.77f, 10.31f},
};
static const LucidePoint LUCIDE_STORE_S2[] = {
    {4.00f, 10.95f}, {4.00f, 19.00f}, {4.05f, 19.45f}, {4.20f, 19.87f}, {4.44f, 20.25f},
    {4.75f, 20.56f}, {5.13f, 20.80f}, {5.55f, 20.95f}, {6.00f, 21.00f}, {18.00f, 21.00f},
    {18.45f, 20.95f}, {18.87f, 20.80f}, {19.25f, 20.56f}, {19.56f, 20.25f}, {19.80f, 19.87f},
    {19.95f, 19.45f}, {20.00f, 19.00f}, {20.00f, 10.95f},
};

static const LucidePoint LUCIDE_IMAGE_S0[] = {
    {21.00f, 15.00f}, {17.91f, 11.91f}, {17.56f, 11.63f}, {17.16f, 11.44f}, {16.72f, 11.34f},
    {16.28f, 11.34f}, {15.84f, 11.44f}, {15.44f, 11.63f}, {15.09f, 11.91f}, {6.00f, 21.00f},
};
static const LucidePoint LUCIDE_IMAGE_S1[] = {
    {5.00f, 3.00f}, {19.00f, 3.00f}, {19.77f, 3.15f}, {20.41f, 3.59f}, {20.85f, 4.23f},
    {21.00f, 5.00f}, {20.85f, 19.77f}, {20.41f, 20.41f}, {19.77f, 20.85f}, {19.00f, 21.00f},
    {4.23f, 20.85f}, {3.59f, 20.41f}, {3.15f, 19.77f}, {3.00f, 19.00f}, {3.15f, 4.23f},
    {3.59f, 3.59f}, {4.23f, 3.15f}, {5.00f, 3.00f}, {5.00f, 3.00f},
};
static const LucideCircle LUCIDE_IMAGE_C[] = {
    {9.00f, 9.00f, 2.00f},
};

static const LucidePoint LUCIDE_PALETTE_S0[] = {
    {12.00f, 22.00f}, {9.77f, 21.75f}, {7.66f, 21.01f}, {5.77f, 19.82f}, {4.18f, 18.23f},
    {2.99f, 16.34f}, {2.25f, 14.23f}, {2.00f, 12.00f}, {2.25f, 9.77f}, {2.99f, 7.66f},
    {4.18f, 5.77f}, {5.77f, 4.18f}, {7.66f, 2.99f}, {9.77f, 2.25f}, {12.00f, 2.00f},
    {14.23f, 2.23f}, {16.34f, 2.89f}, {18.23f, 3.96f}, {19.82f, 5.39f}, {21.01f, 7.10f},
    {21.75f, 9.00f}, {22.00f, 11.00f}, {21.87f, 12.11f}, {21.50f, 13.17f}, {20.91f, 14.12f},
    {20.12f, 14.91f}, {19.17f, 15.50f}, {18.11f, 15.87f}, {17.00f, 16.00f}, {14.75f, 16.00f},
    {14.37f, 16.04f}, {14.00f, 16.17f}, {13.67f, 16.37f}, {13.39f, 16.64f}, {13.18f, 16.97f},
    {13.05f, 17.33f}, {13.00f, 17.71f}, {13.04f, 18.10f}, {13.15f, 18.47f}, {13.35f, 18.80f},
    {13.65f, 19.20f}, {13.85f, 19.53f}, {13.96f, 19.90f}, {14.00f, 20.29f}, {13.95f, 20.67f},
    {13.82f, 21.03f}, {13.61f, 21.36f}, {13.33f, 21.63f}, {13.00f, 21.83f}, {12.63f, 21.96f},
    {12.25f, 22.00f},
};
static const LucideCircle LUCIDE_PALETTE_C[] = {
    {13.50f, 6.50f, 0.50f},
    {17.50f, 10.50f, 0.50f},
    {6.50f, 12.50f, 0.50f},
    {8.50f, 7.50f, 0.50f},
};

static const LucidePoint LUCIDE_GLOBE_S0[] = {
    {12.00f, 2.00f}, {10.09f, 4.50f}, {8.76f, 7.35f}, {8.09f, 10.43f}, {8.09f, 13.57f},
    {8.76f, 16.65f}, {10.09f, 19.50f}, {12.00f, 22.00f}, {13.91f, 19.50f}, {15.24f, 16.65f},
    {15.91f, 13.57f}, {15.91f, 10.43f}, {15.24f, 7.35f}, {13.91f, 4.50f}, {12.00f, 2.00f},
};
static const LucidePoint LUCIDE_GLOBE_S1[] = {
    {2.00f, 12.00f}, {22.00f, 12.00f},
};
static const LucideCircle LUCIDE_GLOBE_C[] = {
    {12.00f, 12.00f, 10.00f},
};

static const LucidePoint LUCIDE_ARCHIVE_S0[] = {
    {4.00f, 8.00f}, {4.00f, 19.00f}, {4.05f, 19.45f}, {4.20f, 19.87f}, {4.44f, 20.25f},
    {4.75f, 20.56f}, {5.13f, 20.80f}, {5.55f, 20.95f}, {6.00f, 21.00f}, {18.00f, 21.00f},
    {18.45f, 20.95f}, {18.87f, 20.80f}, {19.25f, 20.56f}, {19.56f, 20.25f}, {19.80f, 19.87f},
    {19.95f, 19.45f}, {20.00f, 19.00f}, {20.00f, 8.00f},
};
static const LucidePoint LUCIDE_ARCHIVE_S1[] = {
    {10.00f, 12.00f}, {14.00f, 12.00f},
};
static const LucidePoint LUCIDE_ARCHIVE_S2[] = {
    {3.00f, 3.00f}, {21.00f, 3.00f}, {21.38f, 3.08f}, {21.71f, 3.29f}, {21.92f, 3.62f},
    {22.00f, 4.00f}, {21.92f, 7.38f}, {21.71f, 7.71f}, {21.38f, 7.92f}, {21.00f, 8.00f},
    {2.62f, 7.92f}, {2.29f, 7.71f}, {2.08f, 7.38f}, {2.00f, 7.00f}, {2.08f, 3.62f},
    {2.29f, 3.29f}, {2.62f, 3.08f}, {3.00f, 3.00f}, {3.00f, 3.00f},
};

static const LucidePoint LUCIDE_ROTATE_CCW_S0[] = {
    {3.00f, 12.00f}, {3.23f, 14.00f}, {3.89f, 15.90f}, {4.96f, 17.61f}, {6.39f, 19.04f},
    {8.10f, 20.11f}, {10.00f, 20.77f}, {12.00f, 21.00f}, {14.00f, 20.77f}, {15.90f, 20.11f},
    {17.61f, 19.04f}, {19.04f, 17.61f}, {20.11f, 15.90f}, {20.77f, 14.00f}, {21.00f, 12.00f},
    {20.77f, 10.00f}, {20.11f, 8.10f}, {19.04f, 6.39f}, {17.61f, 4.96f}, {15.90f, 3.89f},
    {14.00f, 3.23f}, {12.00f, 3.00f}, {10.15f, 3.18f}, {8.36f, 3.72f}, {6.72f, 4.58f},
    {5.26f, 5.74f}, {3.00f, 8.00f},
};
static const LucidePoint LUCIDE_ROTATE_CCW_S1[] = {
    {3.00f, 3.00f}, {3.00f, 8.00f}, {8.00f, 8.00f},
};

static const LucidePoint LUCIDE_DOWNLOAD_S0[] = {
    {12.00f, 15.00f}, {12.00f, 3.00f},
};
static const LucidePoint LUCIDE_DOWNLOAD_S1[] = {
    {21.00f, 15.00f}, {21.00f, 19.00f}, {20.95f, 19.45f}, {20.80f, 19.87f}, {20.56f, 20.25f},
    {20.25f, 20.56f}, {19.87f, 20.80f}, {19.45f, 20.95f}, {19.00f, 21.00f}, {5.00f, 21.00f},
    {4.55f, 20.95f}, {4.13f, 20.80f}, {3.75f, 20.56f}, {3.44f, 20.25f}, {3.20f, 19.87f},
    {3.05f, 19.45f}, {3.00f, 19.00f}, {3.00f, 15.00f},
};
static const LucidePoint LUCIDE_DOWNLOAD_S2[] = {
    {7.00f, 10.00f}, {12.00f, 15.00f}, {17.00f, 10.00f},
};

static const LucidePoint LUCIDE_UPLOAD_S0[] = {
    {12.00f, 3.00f}, {12.00f, 15.00f},
};
static const LucidePoint LUCIDE_UPLOAD_S1[] = {
    {17.00f, 8.00f}, {12.00f, 3.00f}, {7.00f, 8.00f},
};
static const LucidePoint LUCIDE_UPLOAD_S2[] = {
    {21.00f, 15.00f}, {21.00f, 19.00f}, {20.95f, 19.45f}, {20.80f, 19.87f}, {20.56f, 20.25f},
    {20.25f, 20.56f}, {19.87f, 20.80f}, {19.45f, 20.95f}, {19.00f, 21.00f}, {5.00f, 21.00f},
    {4.55f, 20.95f}, {4.13f, 20.80f}, {3.75f, 20.56f}, {3.44f, 20.25f}, {3.20f, 19.87f},
    {3.05f, 19.45f}, {3.00f, 19.00f}, {3.00f, 15.00f},
};

static const LucidePoint LUCIDE_TRIANGLE_EXCLAMATION_POINT_S0[] = {
    {21.73f, 18.00f}, {13.73f, 4.00f}, {13.48f, 3.66f}, {13.17f, 3.37f}, {12.81f, 3.16f},
    {12.41f, 3.03f}, {11.99f, 2.99f}, {11.57f, 3.03f}, {11.17f, 3.16f}, {10.81f, 3.37f},
    {10.50f, 3.66f}, {10.25f, 4.00f}, {2.25f, 18.00f}, {2.08f, 18.38f}, {1.99f, 18.79f},
    {1.99f, 19.21f}, {2.08f, 19.62f}, {2.25f, 20.01f}, {2.50f, 20.35f}, {2.82f, 20.63f},
    {3.18f, 20.83f}, {3.58f, 20.96f}, {4.00f, 21.00f}, {20.00f, 21.00f}, {20.42f, 20.96f},
    {20.81f, 20.83f}, {21.17f, 20.62f}, {21.49f, 20.34f}, {21.73f, 20.00f}, {21.90f, 19.62f},
    {21.99f, 19.21f}, {21.99f, 18.79f}, {21.90f, 18.38f}, {21.73f, 18.00f},
};
static const LucidePoint LUCIDE_TRIANGLE_EXCLAMATION_POINT_S1[] = {
    {12.00f, 9.00f}, {12.00f, 13.00f},
};
static const LucidePoint LUCIDE_TRIANGLE_EXCLAMATION_POINT_S2[] = {
    {12.00f, 17.00f}, {12.01f, 17.00f},
};

static const LucidePoint LUCIDE_MONITOR_S0[] = {
    {8.00f, 21.00f}, {16.00f, 21.00f},
};
static const LucidePoint LUCIDE_MONITOR_S1[] = {
    {12.00f, 17.00f}, {12.00f, 21.00f},
};
static const LucidePoint LUCIDE_MONITOR_S2[] = {
    {4.00f, 3.00f}, {20.00f, 3.00f}, {20.77f, 3.15f}, {21.41f, 3.59f}, {21.85f, 4.23f},
    {22.00f, 5.00f}, {21.85f, 15.77f}, {21.41f, 16.41f}, {20.77f, 16.85f}, {20.00f, 17.00f},
    {3.23f, 16.85f}, {2.59f, 16.41f}, {2.15f, 15.77f}, {2.00f, 15.00f}, {2.15f, 4.23f},
    {2.59f, 3.59f}, {3.23f, 3.15f}, {4.00f, 3.00f}, {4.00f, 3.00f},
};

static const LucidePoint LUCIDE_GAUGE_S0[] = {
    {12.00f, 14.00f}, {16.00f, 10.00f},
};
static const LucidePoint LUCIDE_GAUGE_S1[] = {
    {3.34f, 19.00f}, {2.46f, 16.99f}, {2.03f, 14.83f}, {2.09f, 12.63f}, {2.63f, 10.49f},
    {3.63f, 8.53f}, {5.03f, 6.83f}, {6.76f, 5.48f}, {8.75f, 4.54f}, {10.90f, 4.06f},
    {13.10f, 4.06f}, {15.25f, 4.54f}, {17.24f, 5.48f}, {18.97f, 6.83f}, {20.37f, 8.53f},
    {21.37f, 10.49f}, {21.91f, 12.63f}, {21.97f, 14.83f}, {21.54f, 16.99f}, {20.66f, 19.00f},
};

static const LucidePoint LUCIDE_FUNNEL_S0[] = {
    {10.00f, 20.00f}, {10.02f, 20.22f}, {10.10f, 20.43f}, {10.21f, 20.62f}, {10.37f, 20.77f},
    {10.55f, 20.89f}, {12.55f, 21.89f}, {12.74f, 21.97f}, {12.94f, 22.00f}, {13.15f, 21.99f},
    {13.34f, 21.94f}, {13.53f, 21.85f}, {13.69f, 21.73f}, {13.82f, 21.57f}, {13.92f, 21.40f},
    {13.98f, 21.20f}, {14.00f, 21.00f}, {14.00f, 14.00f}, {14.03f, 13.63f}, {14.13f, 13.28f},
    {14.30f, 12.95f}, {14.52f, 12.66f}, {21.74f, 4.67f}, {21.86f, 4.50f}, {21.95f, 4.31f},
    {21.99f, 4.11f}, {21.99f, 3.90f}, {21.95f, 3.69f}, {21.86f, 3.50f}, {21.74f, 3.33f},
    {21.59f, 3.19f}, {21.41f, 3.09f}, {21.21f, 3.02f}, {21.00f, 3.00f}, {3.00f, 3.00f},
    {2.79f, 3.02f}, {2.59f, 3.09f}, {2.41f, 3.19f}, {2.26f, 3.33f}, {2.13f, 3.50f},
    {2.05f, 3.69f}, {2.01f, 3.90f}, {2.01f, 4.11f}, {2.05f, 4.31f}, {2.13f, 4.50f},
    {2.26f, 4.67f}, {9.48f, 12.66f}, {9.70f, 12.95f}, {9.87f, 13.28f}, {9.97f, 13.63f},
    {10.00f, 14.00f},
};

static const LucidePoint LUCIDE_SEARCH_S0[] = {
    {21.00f, 21.00f}, {16.66f, 16.66f},
};
static const LucideCircle LUCIDE_SEARCH_C[] = {
    {11.00f, 11.00f, 8.00f},
};

static const LucidePoint LUCIDE_PACKAGE_S0[] = {
    {11.00f, 21.73f}, {11.38f, 21.90f}, {11.79f, 21.99f}, {12.21f, 21.99f}, {12.62f, 21.90f},
    {13.00f, 21.73f}, {20.00f, 17.73f}, {20.34f, 17.48f}, {20.62f, 17.17f}, {20.83f, 16.81f},
    {20.96f, 16.42f}, {21.00f, 16.00f}, {21.00f, 8.00f}, {20.96f, 7.58f}, {20.83f, 7.19f},
    {20.62f, 6.83f}, {20.34f, 6.52f}, {20.00f, 6.27f}, {13.00f, 2.27f}, {12.62f, 2.10f},
    {12.21f, 2.01f}, {11.79f, 2.01f}, {11.38f, 2.10f}, {11.00f, 2.27f}, {4.00f, 6.27f},
    {3.66f, 6.52f}, {3.38f, 6.83f}, {3.17f, 7.19f}, {3.04f, 7.58f}, {3.00f, 8.00f},
    {3.00f, 16.00f}, {3.04f, 16.42f}, {3.17f, 16.81f}, {3.38f, 17.17f}, {3.66f, 17.48f},
    {4.00f, 17.73f},
};
static const LucidePoint LUCIDE_PACKAGE_S1[] = {
    {12.00f, 22.00f}, {12.00f, 12.00f},
};
static const LucidePoint LUCIDE_PACKAGE_S2[] = {
    {7.50f, 4.27f}, {16.50f, 9.42f},
};
static const LucidePoint LUCIDE_PACKAGE_S3[] = {
    {3.29f, 7.00f}, {12.00f, 12.00f}, {20.71f, 7.00f},
};

static const LucidePoint LUCIDE_WRENCH_S0[] = {
    {14.70f, 6.30f}, {14.56f, 6.47f}, {14.47f, 6.67f}, {14.42f, 6.89f}, {14.42f, 7.11f},
    {14.47f, 7.33f}, {14.56f, 7.53f}, {14.70f, 7.70f}, {16.30f, 9.30f}, {16.47f, 9.44f},
    {16.67f, 9.53f}, {16.89f, 9.58f}, {17.11f, 9.58f}, {17.33f, 9.53f}, {17.53f, 9.44f},
    {17.70f, 9.30f}, {20.81f, 6.19f}, {20.87f, 6.14f}, {20.94f, 6.09f}, {21.01f, 6.06f},
    {21.08f, 6.03f}, {21.15f, 6.01f}, {21.23f, 6.01f}, {21.30f, 6.01f}, {21.37f, 6.02f},
    {21.44f, 6.04f}, {21.51f, 6.07f}, {21.57f, 6.10f}, {21.63f, 6.15f}, {21.68f, 6.20f},
    {21.73f, 6.26f}, {21.76f, 6.33f}, {21.79f, 6.41f}, {21.99f, 7.63f}, {21.94f, 8.86f},
    {21.64f, 10.06f}, {21.10f, 11.17f}, {20.35f, 12.14f}, {19.41f, 12.94f}, {18.33f, 13.53f},
    {17.15f, 13.89f}, {15.92f, 14.00f}, {14.70f, 13.86f}, {13.53f, 13.47f}, {5.62f, 21.38f},
    {5.25f, 21.68f}, {4.82f, 21.88f}, {4.36f, 21.99f}, {3.88f, 21.99f}, {3.42f, 21.88f},
    {2.99f, 21.68f}, {2.62f, 21.38f}, {2.32f, 21.01f}, {2.12f, 20.58f}, {2.01f, 20.12f},
    {2.01f, 19.64f}, {2.12f, 19.18f}, {2.32f, 18.75f}, {2.62f, 18.38f}, {10.53f, 10.47f},
    {10.14f, 9.30f}, {10.00f, 8.08f}, {10.11f, 6.85f}, {10.47f, 5.67f}, {11.06f, 4.59f},
    {11.86f, 3.65f}, {12.84f, 2.90f}, {13.94f, 2.36f}, {15.14f, 2.06f}, {16.37f, 2.01f},
    {17.59f, 2.21f}, {17.67f, 2.24f}, {17.74f, 2.27f}, {17.80f, 2.32f}, {17.85f, 2.37f},
    {17.90f, 2.43f}, {17.93f, 2.49f}, {17.96f, 2.56f}, {17.98f, 2.63f}, {17.99f, 2.70f},
    {17.99f, 2.77f}, {17.99f, 2.85f}, {17.97f, 2.92f}, {17.94f, 2.99f}, {17.91f, 3.07f},
    {17.86f, 3.13f}, {17.81f, 3.19f},
};

static const LucidePoint LUCIDE_CHECK_S0[] = {
    {20.00f, 6.00f}, {9.00f, 17.00f}, {4.00f, 12.00f},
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

static const LucideStroke LUCIDE_ARROW_LEFT_STROKES[] = {
    {LUCIDE_ARROW_LEFT_S0, 3, false},
    {LUCIDE_ARROW_LEFT_S1, 2, false},
};

static const LucideStroke LUCIDE_GAMEPAD_2_STROKES[] = {
    {LUCIDE_GAMEPAD_2_S0, 118, false},
    {LUCIDE_GAMEPAD_2_S1, 2, false},
    {LUCIDE_GAMEPAD_2_S2, 2, false},
    {LUCIDE_GAMEPAD_2_S3, 2, false},
    {LUCIDE_GAMEPAD_2_S4, 2, false},
};

static const LucideStroke LUCIDE_USER_ROUND_STROKES[] = {
    {LUCIDE_USER_ROUND_S0, 15, false},
};

static const LucideStroke LUCIDE_SLIDERS_HORIZONTAL_STROKES[] = {
    {LUCIDE_SLIDERS_HORIZONTAL_S0, 2, false},
    {LUCIDE_SLIDERS_HORIZONTAL_S1, 2, false},
    {LUCIDE_SLIDERS_HORIZONTAL_S2, 2, false},
    {LUCIDE_SLIDERS_HORIZONTAL_S3, 2, false},
    {LUCIDE_SLIDERS_HORIZONTAL_S4, 2, false},
    {LUCIDE_SLIDERS_HORIZONTAL_S5, 2, false},
    {LUCIDE_SLIDERS_HORIZONTAL_S6, 2, false},
    {LUCIDE_SLIDERS_HORIZONTAL_S7, 2, false},
    {LUCIDE_SLIDERS_HORIZONTAL_S8, 2, false},
};

static const LucideStroke LUCIDE_LOG_IN_STROKES[] = {
    {LUCIDE_LOG_IN_S0, 3, false},
    {LUCIDE_LOG_IN_S1, 2, false},
    {LUCIDE_LOG_IN_S2, 18, false},
};

static const LucideStroke LUCIDE_BUG_STROKES[] = {
    {LUCIDE_BUG_S0, 2, false},
    {LUCIDE_BUG_S1, 31, true},
    {LUCIDE_BUG_S2, 2, false},
    {LUCIDE_BUG_S3, 8, false},
    {LUCIDE_BUG_S4, 8, false},
    {LUCIDE_BUG_S5, 2, false},
    {LUCIDE_BUG_S6, 8, false},
    {LUCIDE_BUG_S7, 8, false},
    {LUCIDE_BUG_S8, 2, false},
    {LUCIDE_BUG_S9, 2, false},
    {LUCIDE_BUG_S10, 17, false},
};

static const LucideStroke LUCIDE_WIFI_STROKES[] = {
    {LUCIDE_WIFI_S0, 2, false},
    {LUCIDE_WIFI_S1, 8, false},
    {LUCIDE_WIFI_S2, 8, false},
    {LUCIDE_WIFI_S3, 8, false},
};

static const LucideStroke LUCIDE_REFRESH_CW_STROKES[] = {
    {LUCIDE_REFRESH_CW_S0, 13, false},
    {LUCIDE_REFRESH_CW_S1, 3, false},
    {LUCIDE_REFRESH_CW_S2, 13, false},
    {LUCIDE_REFRESH_CW_S3, 3, false},
};

static const LucideStroke LUCIDE_BELL_STROKES[] = {
    {LUCIDE_BELL_S0, 11, false},
    {LUCIDE_BELL_S1, 70, false},
};

static const LucideStroke LUCIDE_PENCIL_STROKES[] = {
    {LUCIDE_PENCIL_S0, 36, true},
    {LUCIDE_PENCIL_S1, 2, false},
};

static const LucideStroke LUCIDE_CPU_STROKES[] = {
    {LUCIDE_CPU_S0, 2, false},
    {LUCIDE_CPU_S1, 2, false},
    {LUCIDE_CPU_S2, 2, false},
    {LUCIDE_CPU_S3, 2, false},
    {LUCIDE_CPU_S4, 2, false},
    {LUCIDE_CPU_S5, 2, false},
    {LUCIDE_CPU_S6, 2, false},
    {LUCIDE_CPU_S7, 2, false},
    {LUCIDE_CPU_S8, 2, false},
    {LUCIDE_CPU_S9, 2, false},
    {LUCIDE_CPU_S10, 2, false},
    {LUCIDE_CPU_S11, 2, false},
    {LUCIDE_CPU_S12, 19, true},
    {LUCIDE_CPU_S13, 19, true},
};

static const LucideStroke LUCIDE_TERMINAL_STROKES[] = {
    {LUCIDE_TERMINAL_S0, 2, false},
    {LUCIDE_TERMINAL_S1, 3, false},
};

static const LucideStroke LUCIDE_ACTIVITY_STROKES[] = {
    {LUCIDE_ACTIVITY_S0, 42, false},
};

static const LucideStroke LUCIDE_TRASH_STROKES[] = {
    {LUCIDE_TRASH_S0, 2, false},
    {LUCIDE_TRASH_S1, 2, false},
    {LUCIDE_TRASH_S2, 18, false},
    {LUCIDE_TRASH_S3, 2, false},
    {LUCIDE_TRASH_S4, 18, false},
};

static const LucideStroke LUCIDE_PACKAGE_PLUS_STROKES[] = {
    {LUCIDE_PACKAGE_PLUS_S0, 2, false},
    {LUCIDE_PACKAGE_PLUS_S1, 2, false},
    {LUCIDE_PACKAGE_PLUS_S2, 2, false},
    {LUCIDE_PACKAGE_PLUS_S3, 32, false},
    {LUCIDE_PACKAGE_PLUS_S4, 3, false},
    {LUCIDE_PACKAGE_PLUS_S5, 2, false},
};

static const LucideStroke LUCIDE_SPARKLES_STROKES[] = {
    {LUCIDE_SPARKLES_S0, 84, true},
    {LUCIDE_SPARKLES_S1, 2, false},
    {LUCIDE_SPARKLES_S2, 2, false},
};

static const LucideStroke LUCIDE_STORE_STROKES[] = {
    {LUCIDE_STORE_S0, 18, false},
    {LUCIDE_STORE_S1, 77, false},
    {LUCIDE_STORE_S2, 18, false},
};

static const LucideStroke LUCIDE_IMAGE_STROKES[] = {
    {LUCIDE_IMAGE_S0, 10, false},
    {LUCIDE_IMAGE_S1, 19, true},
};

static const LucideStroke LUCIDE_PALETTE_STROKES[] = {
    {LUCIDE_PALETTE_S0, 51, true},
};

static const LucideStroke LUCIDE_GLOBE_STROKES[] = {
    {LUCIDE_GLOBE_S0, 15, false},
    {LUCIDE_GLOBE_S1, 2, false},
};

static const LucideStroke LUCIDE_ARCHIVE_STROKES[] = {
    {LUCIDE_ARCHIVE_S0, 18, false},
    {LUCIDE_ARCHIVE_S1, 2, false},
    {LUCIDE_ARCHIVE_S2, 19, true},
};

static const LucideStroke LUCIDE_ROTATE_CCW_STROKES[] = {
    {LUCIDE_ROTATE_CCW_S0, 27, false},
    {LUCIDE_ROTATE_CCW_S1, 3, false},
};

static const LucideStroke LUCIDE_DOWNLOAD_STROKES[] = {
    {LUCIDE_DOWNLOAD_S0, 2, false},
    {LUCIDE_DOWNLOAD_S1, 18, false},
    {LUCIDE_DOWNLOAD_S2, 3, false},
};

static const LucideStroke LUCIDE_UPLOAD_STROKES[] = {
    {LUCIDE_UPLOAD_S0, 2, false},
    {LUCIDE_UPLOAD_S1, 3, false},
    {LUCIDE_UPLOAD_S2, 18, false},
};

static const LucideStroke LUCIDE_TRIANGLE_EXCLAMATION_POINT_STROKES[] = {
    {LUCIDE_TRIANGLE_EXCLAMATION_POINT_S0, 34, false},
    {LUCIDE_TRIANGLE_EXCLAMATION_POINT_S1, 2, false},
    {LUCIDE_TRIANGLE_EXCLAMATION_POINT_S2, 2, false},
};

static const LucideStroke LUCIDE_MONITOR_STROKES[] = {
    {LUCIDE_MONITOR_S0, 2, false},
    {LUCIDE_MONITOR_S1, 2, false},
    {LUCIDE_MONITOR_S2, 19, true},
};

static const LucideStroke LUCIDE_GAUGE_STROKES[] = {
    {LUCIDE_GAUGE_S0, 2, false},
    {LUCIDE_GAUGE_S1, 20, false},
};

static const LucideStroke LUCIDE_FUNNEL_STROKES[] = {
    {LUCIDE_FUNNEL_S0, 51, true},
};

static const LucideStroke LUCIDE_SEARCH_STROKES[] = {
    {LUCIDE_SEARCH_S0, 2, false},
};

static const LucideStroke LUCIDE_PACKAGE_STROKES[] = {
    {LUCIDE_PACKAGE_S0, 36, true},
    {LUCIDE_PACKAGE_S1, 2, false},
    {LUCIDE_PACKAGE_S2, 2, false},
    {LUCIDE_PACKAGE_S3, 3, false},
};

static const LucideStroke LUCIDE_WRENCH_STROKES[] = {
    {LUCIDE_WRENCH_S0, 87, true},
};

static const LucideStroke LUCIDE_CHECK_STROKES[] = {
    {LUCIDE_CHECK_S0, 3, false},
};

static const LucideIconData LUCIDE_ICON_DATA[LUCIDE_ICON_COUNT] = {
    {LUCIDE_PLAY_STROKES, 1, nullptr, 0}, // play
    {LUCIDE_LAYERS_STROKES, 3, nullptr, 0}, // layers
    {LUCIDE_CIRCLE_USER_ROUND_STROKES, 1, LUCIDE_CIRCLE_USER_ROUND_C, 2}, // circle-user-round
    {LUCIDE_LIBRARY_STROKES, 4, nullptr, 0}, // library
    {LUCIDE_SETTINGS_STROKES, 1, LUCIDE_SETTINGS_C, 1}, // settings
    {LUCIDE_ARROW_LEFT_STROKES, 2, nullptr, 0}, // arrow-left
    {LUCIDE_GAMEPAD_2_STROKES, 5, nullptr, 0}, // gamepad-2
    {LUCIDE_USER_ROUND_STROKES, 1, LUCIDE_USER_ROUND_C, 1}, // user-round
    {LUCIDE_SLIDERS_HORIZONTAL_STROKES, 9, nullptr, 0}, // sliders-horizontal
    {LUCIDE_LOG_IN_STROKES, 3, nullptr, 0}, // log-in
    {LUCIDE_BUG_STROKES, 11, nullptr, 0}, // bug
    {LUCIDE_WIFI_STROKES, 4, nullptr, 0}, // wifi
    {LUCIDE_REFRESH_CW_STROKES, 4, nullptr, 0}, // refresh-cw
    {LUCIDE_BELL_STROKES, 2, nullptr, 0}, // bell
    {LUCIDE_PENCIL_STROKES, 2, nullptr, 0}, // pencil
    {LUCIDE_CPU_STROKES, 14, nullptr, 0}, // cpu
    {LUCIDE_TERMINAL_STROKES, 2, nullptr, 0}, // terminal
    {LUCIDE_ACTIVITY_STROKES, 1, nullptr, 0}, // activity
    {LUCIDE_TRASH_STROKES, 5, nullptr, 0}, // trash
    {LUCIDE_PACKAGE_PLUS_STROKES, 6, nullptr, 0}, // package-plus
    {LUCIDE_SPARKLES_STROKES, 3, LUCIDE_SPARKLES_C, 1}, // sparkles
    {LUCIDE_STORE_STROKES, 3, nullptr, 0}, // store
    {LUCIDE_IMAGE_STROKES, 2, LUCIDE_IMAGE_C, 1}, // image
    {LUCIDE_PALETTE_STROKES, 1, LUCIDE_PALETTE_C, 4}, // palette
    {LUCIDE_GLOBE_STROKES, 2, LUCIDE_GLOBE_C, 1}, // globe
    {LUCIDE_ARCHIVE_STROKES, 3, nullptr, 0}, // archive
    {LUCIDE_ROTATE_CCW_STROKES, 2, nullptr, 0}, // rotate-ccw
    {LUCIDE_DOWNLOAD_STROKES, 3, nullptr, 0}, // download
    {LUCIDE_UPLOAD_STROKES, 3, nullptr, 0}, // upload
    {LUCIDE_TRIANGLE_EXCLAMATION_POINT_STROKES, 3, nullptr, 0}, // triangle-exclamation-point
    {LUCIDE_MONITOR_STROKES, 3, nullptr, 0}, // monitor
    {LUCIDE_GAUGE_STROKES, 2, nullptr, 0}, // gauge
    {LUCIDE_FUNNEL_STROKES, 1, nullptr, 0}, // funnel
    {LUCIDE_SEARCH_STROKES, 1, LUCIDE_SEARCH_C, 1}, // search
    {LUCIDE_PACKAGE_STROKES, 4, nullptr, 0}, // package
    {LUCIDE_WRENCH_STROKES, 1, nullptr, 0}, // wrench
    {LUCIDE_CHECK_STROKES, 1, nullptr, 0}, // check
};
