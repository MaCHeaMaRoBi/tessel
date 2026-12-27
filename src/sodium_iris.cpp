#include "sodium_iris.h"
#include "mc_version.h"

#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstring>

static const SodiumIrisPinned PINS[] = {
    {
        "26.1",
        "eWibLX0f", "0.155.5+26.1.2", "0.155.5+26.1.2",
        "uGvVQBnw", "mc26.1.1-0.8.9-fabric", "0.8.9+mc26.1.1",
        "MwcLS51S", "1.10.9+26.1-fabric", "1.10.9+mc26.1.1",
    },
    {
        "26.1.1",
        "eWibLX0f", "0.155.5+26.1.2", "0.155.5+26.1.2",
        "uGvVQBnw", "mc26.1.1-0.8.9-fabric", "0.8.9+mc26.1.1",
        "MwcLS51S", "1.10.9+26.1-fabric", "1.10.9+mc26.1.1",
    },
    {
        "26.1.2",
        "eWibLX0f", "0.155.5+26.1.2", "0.155.5+26.1.2",
        "tZQ3jqnf", "mc26.1.2-0.9.2-fabric", "0.9.2+mc26.1.2",
        "sZbVsl2Q", "1.11.4+26.1-fabric", "1.11.4+mc26.1.2",
    },
    {
        "1.21.11",
        "aBAd8A8F", "0.141.7+1.21.11", "0.141.7+1.21.11",
        "rkdTcxoT", "mc1.21.11-0.8.14-fabric", "0.8.14+mc1.21.11",
        "ka9PDlsN", "1.10.8+1.21.11-fabric", "1.10.8+mc1.21.11",
    },
    {
        "1.20.4",
        "BPX6fK06", "0.97.3+1.20.4", "0.97.3+1.20.4",
        "4GyXKCLd", "mc1.20.4-0.5.8", "0.5.8+mc1.20.4",
        "hq98tuSS", "1.7.2+1.20.4", "1.7.2+mc1.20.4",
    },
    {
        "1.20.1",
        "yrEIcolH", "0.92.13+1.20.1", "0.92.13+1.20.1",
        "OihdIimA", "mc1.20.1-0.5.13-fabric", "0.5.13+mc1.20.1",
        "s5eFLITc", "1.7.6+1.20.1", "1.7.6+mc1.20.1",
    },
    {
        "26.4.1",
        "PBs6hru1", "0.170.1+26.4.1", "0.170.1+26.4.1",
        "Q5eO2uNw", "mc26.4-0.9.4-fabric", "0.9.4+mc26.4",
        "nBF8yX1c", "1.12.5+26.4.1-fabric", "1.12.5+mc26.4.1",
    },
    {
        "1.21.10",
        "tV4Gc0Zo", "0.138.4+1.21.10", "0.138.4+1.21.10",
        "sFfidWgd", "mc1.21.10-0.7.3-fabric", "0.7.3+mc1.21.10",
        "a98UkgML", "1.9.7+1.21.10-fabric", "1.9.7+mc1.21.10",
    },
    {
        "1.21.9",
        "vczmWJBj", "0.134.1+1.21.9", "0.134.1+1.21.9",
        "sFfidWgd", "mc1.21.10-0.7.3-fabric", "0.7.3+mc1.21.10",
        "a98UkgML", "1.9.7+1.21.10-fabric", "1.9.7+mc1.21.10",
    },
    {
        "1.21.8",
        "g58ofrov", "0.136.1+1.21.8", "0.136.1+1.21.8",
        "pJRT8Zxt", "mc1.21.8-0.7.2-fabric", "0.7.2+mc1.21.8",
        "Rhzf61g1", "1.9.6+1.21.8-fabric", "1.9.6+mc1.21.8",
    },
    {
        "1.21.7",
        "JntuF9Ul", "0.129.0+1.21.7", "0.129.0+1.21.7",
        "pJRT8Zxt", "mc1.21.8-0.7.2-fabric", "0.7.2+mc1.21.8",
        "Rhzf61g1", "1.9.6+1.21.8-fabric", "1.9.6+mc1.21.8",
    },
    {
        "1.21.6",
        "F5TVHWcE", "0.128.2+1.21.6", "0.128.2+1.21.6",
        "pJRT8Zxt", "mc1.21.8-0.7.2-fabric", "0.7.2+mc1.21.8",
        "Rhzf61g1", "1.9.6+1.21.8-fabric", "1.9.6+mc1.21.8",
    },
    {
        "1.21.4",
        "p96k10UR", "0.119.4+1.21.4", "0.119.4+1.21.4",
        "c3YkZvne", "mc1.21.4-0.6.13-fabric", "0.6.13+mc1.21.4",
        "Ca054sTe", "1.8.8+1.21.4-fabric", "1.8.8+mc1.21.4",
    },
    {
        "1.21.3",
        "wLq4rGsB", "0.114.1+1.21.3", "0.114.1+1.21.3",
        "gXZfuKxx", "mc1.21.3-0.6.1-fabric", "0.6.1+mc1.21.3",
        "xQYJAYTI", "1.8.1+1.21.3-fabric", "1.8.1+mc1.21.3",
    },
    {
        "1.21.2",
        "UEjZZNue", "0.106.1+1.21.2", "0.106.1+1.21.2",
        "SzAjFUSx", "mc1.21.3-0.6.0-fabric", "0.6.0+mc1.21.3",
        "qyGMuaY6", "1.8.0+1.21.3-fabric", "1.8.0+mc1.21.3",
    },
    {
        "1.21.1",
        "xAFIszFy", "0.116.19+1.21.1", "0.116.19+1.21.1",
        "u1OEbNKx", "mc1.21.1-0.6.13-fabric", "0.6.13+mc1.21.1",
        "zsoi0dso", "1.8.8+1.21.1-fabric", "1.8.8+mc1.21.1",
    },
    {
        "1.21",
        "oGwyXeEI", "0.102.0+1.21", "0.102.0+1.21",
        "u1OEbNKx", "mc1.21.1-0.6.13-fabric", "0.6.13+mc1.21.1",
        "zsoi0dso", "1.8.8+1.21.1-fabric", "1.8.8+mc1.21.1",
    },
    {
        "1.20.6",
        "ocg4hG3t", "0.100.8+1.20.6", "0.100.8+1.20.6",
        "OwLQelEI", "mc1.20.6-0.5.11", "0.5.11+mc1.20.6",
        "1bvcmYOc", "1.7.2+1.20.6", "1.7.2+mc1.20.6",
    },
    {
        "1.20.5",
        "GCdY4I8I", "0.97.8+1.20.5", "0.97.8+1.20.5",
        "IZskON6d", "mc1.20.6-0.5.8", "0.5.8+mc1.20.6",
        "JjUWi3Lj", "1.7.0+1.20.5", "1.7.0+mc1.20.5",
    },
    {
        "1.19.4",
        "nyAmoHlr", "0.87.2+1.19.4", "0.87.2+1.19.4",
        "b4hTi3mo", "mc1.19.4-0.4.10", "0.4.10+mc1.19.4",
        "wN6PuLPa", "1.6.11+1.19.4", "1.6.11+mc1.19.4",
    },
    {
        "1.18.2",
        "qk28POfr", "0.77.0+1.18.2", "0.77.0+1.18.2",
        "74Y5Z8fo", "mc1.18.2-0.4.1", "0.4.1+mc1.18.2",
        "ogIRhnAJ", "1.6.11+1.18.2", "1.6.11+mc1.18.2",
    },
    {
        "1.16.5",
        "IQ3UGSc2", "0.42.0+1.16", "0.42.0+1.16",
        "YAGZ1cCS", "mc1.16.5-0.2.0", "0.2.0+mc1.16.5",
        "1turazSM", "1.4.5+1.16.5", "1.4.5+mc1.16.5",
    },
};

static const int PIN_COUNT = (int)(sizeof(PINS) / sizeof(PINS[0]));

static void set_reason(char *reason, size_t reason_sz, const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));
static void set_reason(char *reason, size_t reason_sz, const char *fmt, ...) {
    if (!reason || reason_sz == 0) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(reason, reason_sz, fmt, ap);
    va_end(ap);
}

static bool version_family_prefix(const char *id, const char *prefix) {
    if (!id || !prefix) return false;
    size_t n = strlen(prefix);
    if (strncmp(id, prefix, n) != 0) return false;
    char c = id[n];
    return c == '\0' || c == '-' || c == '.';
}

int sodium_iris_pin_count(void) { return PIN_COUNT; }

const SodiumIrisPinned *sodium_iris_pin_at(int index) {
    if (index < 0 || index >= PIN_COUNT) return NULL;
    return &PINS[index];
}

const SodiumIrisPinned *sodium_iris_pin(const char *mc_version) {
    if (!mc_version || !mc_version[0]) return NULL;
    for (int i = 0; i < PIN_COUNT; i++) {
        if (strcmp(PINS[i].mc_version, mc_version) == 0) return &PINS[i];
    }
    return NULL;
}

bool sodium_iris_is_supported_version(const char *mc_version) {
    return sodium_iris_pin(mc_version) != NULL;
}

bool sodium_iris_is_vulkan_version(const char *mc_version) {
    if (!mc_version || !mc_version[0]) return false;
    if (version_family_prefix(mc_version, "26.2") ||
        version_family_prefix(mc_version, "26.3"))
        return true;
    if (version_family_prefix(mc_version, "26.4")) {
        // 26.4.1 can opt into the Experimental OpenGL backend; 26.4/26.4.x
        // without that gate remain Vulkan-only in Tessel.
        return !mc_version_id_opengl_backend_viable(mc_version);
    }
    McNativePlan plan = mc_version_id_plan_estimate(mc_version, NULL);
    if (plan == MC_NATIVE_MODERN_SDL)
        return !mc_version_id_opengl_backend_viable(mc_version);
    if (plan == MC_NATIVE_GLFW_341 &&
        version_family_prefix(mc_version, "26.2"))
        return true;
    return false;
}

bool sodium_iris_requires_opengl_backend(const char *mc_version) {
    return mc_version_id_opengl_backend_viable(mc_version);
}

SodiumIrisSupport sodium_iris_support(const char *mc_version, bool is_fabric,
                                      char *reason, size_t reason_sz) {
    if (reason && reason_sz) reason[0] = '\0';
    if (!mc_version || !mc_version[0]) {
        set_reason(reason, reason_sz, "Invalid Minecraft version.");
        return SODIUM_IRIS_UNSUPPORTED_INVALID;
    }
    const SodiumIrisPinned *pin = sodium_iris_pin(mc_version);
    if (pin) {
        if (!is_fabric) {
            set_reason(reason, reason_sz,
                       "Sodium + Iris requires a Fabric profile.");
            return SODIUM_IRIS_NEEDS_FABRIC;
        }
        if (sodium_iris_requires_opengl_backend(mc_version))
            set_reason(reason, reason_sz,
                       "Supported on the Experimental OpenGL backend: Fabric API %s, Sodium %s, Iris %s for Minecraft %s.",
                       pin->fabric_api_display, pin->sodium_display,
                       pin->iris_display, pin->mc_version);
        else
            set_reason(reason, reason_sz,
                       "Supported: Fabric API %s, Sodium %s, Iris %s for Minecraft %s.",
                       pin->fabric_api_display, pin->sodium_display,
                       pin->iris_display, pin->mc_version);
        return SODIUM_IRIS_SUPPORTED;
    }
    if (sodium_iris_is_vulkan_version(mc_version)) {
        set_reason(reason, reason_sz,
                   "Not supported for shaders: Minecraft %s uses the Vulkan backend in Tessel.",
                   mc_version);
        return SODIUM_IRIS_UNSUPPORTED_VULKAN;
    }
    set_reason(reason, reason_sz,
               "Not supported: no pinned Sodium + Iris build is enabled for Minecraft %s.",
               mc_version);
    return SODIUM_IRIS_UNSUPPORTED_NO_BUILD;
}

SodiumIrisRamAdvice sodium_iris_ram_advice(int ram_mb) {
    if (ram_mb < SODIUM_IRIS_RAM_MINIMUM) return SODIUM_IRIS_RAM_TOO_LOW;
    if (ram_mb > SODIUM_IRIS_RAM_RECOMMENDED) return SODIUM_IRIS_RAM_TOO_HIGH;
    return SODIUM_IRIS_RAM_OK;
}

bool sodium_iris_should_offer_ram_raise(int ram_mb) {
    // Profile RAM is always valid (512..1536), but guard 0/negative so the
    // helper is safe for unvalidated input too.
    return ram_mb > 0 && ram_mb < SODIUM_IRIS_RAM_MINIMUM;
}

static bool starts_ci(const char *s, const char *prefix) {
    if (!s || !prefix) return false;
    while (*prefix) {
        unsigned char a = (unsigned char)*s;
        unsigned char b = (unsigned char)*prefix;
        if (a == 0) return false;
        if (a >= 'A' && a <= 'Z') a = (unsigned char)(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = (unsigned char)(b - 'A' + 'a');
        if (a != b) return false;
        s++;
        prefix++;
    }
    return true;
}

static bool ends_ci(const char *s, const char *suffix) {
    if (!s || !suffix) return false;
    size_t sl = strlen(s), xl = strlen(suffix);
    if (sl < xl) return false;
    return starts_ci(s + sl - xl, suffix);
}

static bool eq_ci(const char *a, const char *b) {
    if (!a || !b) return false;
    while (*a && *b) {
        unsigned char x = (unsigned char)*a++;
        unsigned char y = (unsigned char)*b++;
        if (x >= 'A' && x <= 'Z') x = (unsigned char)(x - 'A' + 'a');
        if (y >= 'A' && y <= 'Z') y = (unsigned char)(y - 'A' + 'a');
        if (x != y) return false;
    }
    return *a == '\0' && *b == '\0';
}

SodiumIrisJarKind sodium_iris_jar_kind(const char *filename) {
    if (!filename || !filename[0]) return SODIUM_IRIS_JAR_NONE;
    size_t n = strlen(filename);
    if (n <= 4 || !ends_ci(filename, ".jar")) return SODIUM_IRIS_JAR_NONE;
    for (size_t i = 0; i < n; i++) {
        if (filename[i] == '/' || filename[i] == '\\') return SODIUM_IRIS_JAR_NONE;
    }
    if (starts_ci(filename, "fabric-api-"))
        return SODIUM_IRIS_JAR_FABRIC_API;
    if (starts_ci(filename, "sodium-fabric-"))
        return SODIUM_IRIS_JAR_SODIUM;
    if (starts_ci(filename, "iris-fabric-") ||
        starts_ci(filename, "iris-mc") ||
        (starts_ci(filename, "iris-") &&
         std::isdigit((unsigned char)filename[5])))
        return SODIUM_IRIS_JAR_IRIS;
    return SODIUM_IRIS_JAR_NONE;
}

const char *sodium_iris_jar_kind_label(SodiumIrisJarKind kind) {
    switch (kind) {
    case SODIUM_IRIS_JAR_FABRIC_API: return "Fabric API";
    case SODIUM_IRIS_JAR_SODIUM: return "Sodium";
    case SODIUM_IRIS_JAR_IRIS: return "Iris";
    default: return "managed";
    }
}

bool sodium_iris_jar_conflicts(const char *filename,
                               const char *planned_filename) {
    if (sodium_iris_jar_kind(filename) == SODIUM_IRIS_JAR_NONE) return false;
    if (planned_filename && planned_filename[0] &&
        eq_ci(filename, planned_filename))
        return false;
    return true;
}
