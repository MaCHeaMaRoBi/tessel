#include "sodium_iris.h"
#include "profiles.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>

static const char *const SUPPORTED[] = {
    "26.1", "26.1.1", "26.1.2",
    "1.21.11", "1.21.10", "1.21.9", "1.21.8", "1.21.7", "1.21.6",
    "1.21.4", "1.21.3", "1.21.2", "1.21.1", "1.21",
    "1.20.6", "1.20.5", "1.20.4", "1.20.1",
    "1.19.4", "1.18.2", "1.16.5",
};

static const char *const OPENGL_REQUIRED[] = {
    "26.4.1",
};

static const char *const VULKAN[] = {
    "26.2", "26.2.1", "26.2-snapshot-1", "26.3", "26.3-snapshot-4",
    "26.3-snapshot-1", "26.3-snapshot-2", "26.3-snapshot-3",
    "26.4", "26.4.2",
};

static const char *const NO_BUILD[] = {
    "1.13.2", "1.14.2", "1.14 Pre-Release 3", "1.14.3-pre1",
    "1.21.5", "24w03a", "26.1-snapshot-7", "26w14a", "1.12.2",
};

static void test_pin_table(void) {
    assert(sodium_iris_pin_count() == 22);
    assert(sodium_iris_pin_at(-1) == NULL);
    assert(sodium_iris_pin_at(22) == NULL);
    const SodiumIrisPinned *p = sodium_iris_pin("26.1");
    assert(p);
    assert(strcmp(p->fabric_api_version_id, "eWibLX0f") == 0);
    assert(strcmp(p->fabric_api_version_number, "0.155.5+26.1.2") == 0);
    assert(strcmp(p->sodium_version_id, "uGvVQBnw") == 0);
    assert(strcmp(p->sodium_version_number, "mc26.1.1-0.8.9-fabric") == 0);
    assert(strcmp(p->sodium_display, "0.8.9+mc26.1.1") == 0);
    assert(strcmp(p->iris_version_id, "MwcLS51S") == 0);
    assert(strcmp(p->iris_version_number, "1.10.9+26.1-fabric") == 0);
    assert(strcmp(p->iris_display, "1.10.9+mc26.1.1") == 0);

    p = sodium_iris_pin("26.1.1");
    assert(p);
    assert(strcmp(p->fabric_api_version_id, "eWibLX0f") == 0);
    assert(strcmp(p->sodium_version_id, "uGvVQBnw") == 0);
    assert(strcmp(p->iris_version_id, "MwcLS51S") == 0);

    p = sodium_iris_pin("26.1.2");
    assert(p);
    assert(strcmp(p->fabric_api_version_id, "eWibLX0f") == 0);
    assert(strcmp(p->sodium_version_id, "tZQ3jqnf") == 0);
    assert(strcmp(p->sodium_version_number, "mc26.1.2-0.9.2-fabric") == 0);
    assert(strcmp(p->iris_version_id, "sZbVsl2Q") == 0);
    assert(strcmp(p->iris_version_number, "1.11.4+26.1-fabric") == 0);

    p = sodium_iris_pin("1.21.11");
    assert(p);
    assert(strcmp(p->fabric_api_version_id, "aBAd8A8F") == 0);
    assert(strcmp(p->sodium_version_id, "rkdTcxoT") == 0);
    assert(strcmp(p->iris_version_id, "ka9PDlsN") == 0);

    p = sodium_iris_pin("1.20.4");
    assert(p);
    assert(strcmp(p->fabric_api_version_id, "BPX6fK06") == 0);
    assert(strcmp(p->sodium_version_id, "4GyXKCLd") == 0);
    assert(strcmp(p->iris_version_id, "hq98tuSS") == 0);

    p = sodium_iris_pin("1.20.1");
    assert(p);
    assert(strcmp(p->fabric_api_version_id, "yrEIcolH") == 0);
    assert(strcmp(p->sodium_version_id, "OihdIimA") == 0);
    assert(strcmp(p->iris_version_id, "s5eFLITc") == 0);

    p = sodium_iris_pin("1.16.5");
    assert(p);
    assert(strcmp(p->fabric_api_version_id, "IQ3UGSc2") == 0);
    assert(strcmp(p->sodium_version_id, "YAGZ1cCS") == 0);
    assert(strcmp(p->iris_version_id, "1turazSM") == 0);

    p = sodium_iris_pin("1.18.2");
    assert(p);
    assert(strcmp(p->fabric_api_version_id, "qk28POfr") == 0);
    assert(strcmp(p->sodium_version_id, "74Y5Z8fo") == 0);
    assert(strcmp(p->iris_version_id, "ogIRhnAJ") == 0);

    p = sodium_iris_pin("1.19.4");
    assert(p);
    assert(strcmp(p->fabric_api_version_id, "nyAmoHlr") == 0);
    assert(strcmp(p->sodium_version_id, "b4hTi3mo") == 0);
    assert(strcmp(p->iris_version_id, "wN6PuLPa") == 0);

    p = sodium_iris_pin("1.20.5");
    assert(p);
    assert(strcmp(p->fabric_api_version_id, "GCdY4I8I") == 0);
    assert(strcmp(p->sodium_version_id, "IZskON6d") == 0);
    assert(strcmp(p->iris_version_id, "JjUWi3Lj") == 0);
    assert(strcmp(p->iris_version_number, "1.7.0+1.20.5") == 0);

    p = sodium_iris_pin("1.20.6");
    assert(p);
    assert(strcmp(p->fabric_api_version_id, "ocg4hG3t") == 0);
    assert(strcmp(p->sodium_version_id, "OwLQelEI") == 0);
    assert(strcmp(p->iris_version_id, "1bvcmYOc") == 0);

    p = sodium_iris_pin("1.21");
    assert(p);
    assert(strcmp(p->fabric_api_version_id, "oGwyXeEI") == 0);
    assert(strcmp(p->sodium_version_id, "u1OEbNKx") == 0);
    assert(strcmp(p->iris_version_id, "zsoi0dso") == 0);

    p = sodium_iris_pin("1.21.1");
    assert(p);
    assert(strcmp(p->fabric_api_version_id, "xAFIszFy") == 0);
    assert(strcmp(p->sodium_version_id, "u1OEbNKx") == 0);
    assert(strcmp(p->iris_version_id, "zsoi0dso") == 0);

    p = sodium_iris_pin("1.21.2");
    assert(p);
    assert(strcmp(p->fabric_api_version_id, "UEjZZNue") == 0);
    assert(strcmp(p->sodium_version_id, "SzAjFUSx") == 0);
    assert(strcmp(p->iris_version_id, "qyGMuaY6") == 0);

    p = sodium_iris_pin("1.21.3");
    assert(p);
    assert(strcmp(p->fabric_api_version_id, "wLq4rGsB") == 0);
    assert(strcmp(p->sodium_version_id, "gXZfuKxx") == 0);
    assert(strcmp(p->iris_version_id, "xQYJAYTI") == 0);

    p = sodium_iris_pin("1.21.4");
    assert(p);
    assert(strcmp(p->fabric_api_version_id, "p96k10UR") == 0);
    assert(strcmp(p->sodium_version_id, "c3YkZvne") == 0);
    assert(strcmp(p->iris_version_id, "Ca054sTe") == 0);

    for (const char *v : {"1.21.6", "1.21.7", "1.21.8"}) {
        p = sodium_iris_pin(v);
        assert(p);
        assert(strcmp(p->sodium_version_id, "pJRT8Zxt") == 0);
        assert(strcmp(p->iris_version_id, "Rhzf61g1") == 0);
    }
    assert(strcmp(sodium_iris_pin("1.21.6")->fabric_api_version_id, "F5TVHWcE") == 0);
    assert(strcmp(sodium_iris_pin("1.21.7")->fabric_api_version_id, "JntuF9Ul") == 0);
    assert(strcmp(sodium_iris_pin("1.21.8")->fabric_api_version_id, "g58ofrov") == 0);

    for (const char *v : {"1.21.9", "1.21.10"}) {
        p = sodium_iris_pin(v);
        assert(p);
        assert(strcmp(p->sodium_version_id, "sFfidWgd") == 0);
        assert(strcmp(p->iris_version_id, "a98UkgML") == 0);
    }
    assert(strcmp(sodium_iris_pin("1.21.9")->fabric_api_version_id, "vczmWJBj") == 0);
    assert(strcmp(sodium_iris_pin("1.21.10")->fabric_api_version_id, "tV4Gc0Zo") == 0);

    p = sodium_iris_pin("26.4.1");
    assert(p);
    assert(strcmp(p->fabric_api_version_id, "PBs6hru1") == 0);
    assert(strcmp(p->fabric_api_version_number, "0.170.1+26.4.1") == 0);
    assert(strcmp(p->sodium_version_id, "Q5eO2uNw") == 0);
    assert(strcmp(p->sodium_version_number, "mc26.4-0.9.4-fabric") == 0);
    assert(strcmp(p->iris_version_id, "nBF8yX1c") == 0);
    assert(strcmp(p->iris_version_number, "1.12.5+26.4.1-fabric") == 0);

    for (int i = 0; i < sodium_iris_pin_count(); i++) {
        const SodiumIrisPinned *x = sodium_iris_pin_at(i);
        assert(x);
        assert(sodium_iris_pin(x->mc_version) == x);
        assert(sodium_iris_is_supported_version(x->mc_version));
        assert(x->fabric_api_version_id[0] && x->fabric_api_version_number[0]);
        assert(x->sodium_version_id[0] && x->sodium_version_number[0]);
        assert(x->iris_version_id[0] && x->iris_version_number[0]);
    }
}

static void test_support_gating(void) {
    char reason[240] = "";
    for (size_t i = 0; i < sizeof(SUPPORTED) / sizeof(SUPPORTED[0]); i++) {
        assert(sodium_iris_is_supported_version(SUPPORTED[i]));
        assert(sodium_iris_support(SUPPORTED[i], true, reason,
                                   sizeof(reason)) == SODIUM_IRIS_SUPPORTED);
        assert(strstr(reason, "Supported") != NULL);
        assert(strstr(reason, SUPPORTED[i]) != NULL);
        assert(sodium_iris_support(SUPPORTED[i], false, reason,
                                   sizeof(reason)) == SODIUM_IRIS_NEEDS_FABRIC);
        assert(strstr(reason, "Fabric profile") != NULL);
        assert(!sodium_iris_is_vulkan_version(SUPPORTED[i]));
        assert(!sodium_iris_requires_opengl_backend(SUPPORTED[i]));
    }
    for (size_t i = 0; i < sizeof(OPENGL_REQUIRED) / sizeof(OPENGL_REQUIRED[0]); i++) {
        const char *v = OPENGL_REQUIRED[i];
        assert(sodium_iris_is_supported_version(v));
        assert(sodium_iris_pin(v) != NULL);
        assert(!sodium_iris_is_vulkan_version(v));
        assert(sodium_iris_requires_opengl_backend(v));
        assert(sodium_iris_support(v, true, reason, sizeof(reason)) ==
               SODIUM_IRIS_SUPPORTED);
        assert(strstr(reason, "Experimental OpenGL backend") != NULL);
        assert(strstr(reason, "Supported") != NULL);
        assert(sodium_iris_support(v, false, reason, sizeof(reason)) ==
               SODIUM_IRIS_NEEDS_FABRIC);
    }
    for (size_t i = 0; i < sizeof(VULKAN) / sizeof(VULKAN[0]); i++) {
        assert(!sodium_iris_is_supported_version(VULKAN[i]));
        assert(sodium_iris_pin(VULKAN[i]) == NULL);
        assert(sodium_iris_is_vulkan_version(VULKAN[i]));
        assert(!sodium_iris_requires_opengl_backend(VULKAN[i]));
        assert(sodium_iris_support(VULKAN[i], true, reason,
                                   sizeof(reason)) ==
               SODIUM_IRIS_UNSUPPORTED_VULKAN);
        assert(strstr(reason, "Vulkan backend") != NULL);
        assert(strstr(reason, "Not supported for shaders") != NULL);
        assert(sodium_iris_support(VULKAN[i], false, reason,
                                   sizeof(reason)) ==
               SODIUM_IRIS_UNSUPPORTED_VULKAN);
    }
    for (size_t i = 0; i < sizeof(NO_BUILD) / sizeof(NO_BUILD[0]); i++) {
        assert(!sodium_iris_is_supported_version(NO_BUILD[i]));
        assert(sodium_iris_support(NO_BUILD[i], true, reason,
                                   sizeof(reason)) ==
               SODIUM_IRIS_UNSUPPORTED_NO_BUILD);
        assert(strstr(reason, "Not supported") != NULL);
        assert(strstr(reason, "no pinned") != NULL);
    }
    assert(sodium_iris_support("", true, reason, sizeof(reason)) ==
           SODIUM_IRIS_UNSUPPORTED_INVALID);
    assert(sodium_iris_support(NULL, true, reason, sizeof(reason)) ==
           SODIUM_IRIS_UNSUPPORTED_INVALID);
    assert(!sodium_iris_requires_opengl_backend(""));
    assert(!sodium_iris_requires_opengl_backend(NULL));
    assert(!sodium_iris_requires_opengl_backend("26.4"));
    assert(!sodium_iris_requires_opengl_backend("26.1"));
    // NULL reason buffer is accepted.
    assert(sodium_iris_support("26.1", true, NULL, 0) ==
           SODIUM_IRIS_SUPPORTED);
}

static void test_ram_advice(void) {
    assert(sodium_iris_ram_advice(0) == SODIUM_IRIS_RAM_TOO_LOW);
    assert(sodium_iris_ram_advice(512) == SODIUM_IRIS_RAM_TOO_LOW);
    assert(sodium_iris_ram_advice(768) == SODIUM_IRIS_RAM_TOO_LOW);
    assert(sodium_iris_ram_advice(1023) == SODIUM_IRIS_RAM_TOO_LOW);
    assert(sodium_iris_ram_advice(1024) == SODIUM_IRIS_RAM_OK);
    assert(sodium_iris_ram_advice(1280) == SODIUM_IRIS_RAM_TOO_HIGH);
    assert(sodium_iris_ram_advice(1536) == SODIUM_IRIS_RAM_TOO_HIGH);

    // Stage C: only offer raising RAM when profile RAM is below the audited
    // 1024 MB minimum; target must stay inside the existing 512..1536 cap.
    assert(SODIUM_IRIS_RAM_MINIMUM >= PROFILE_RAM_MIN);
    assert(SODIUM_IRIS_RAM_MINIMUM <= PROFILE_RAM_MAX);
    assert(!sodium_iris_should_offer_ram_raise(0));
    assert(!sodium_iris_should_offer_ram_raise(-1));
    assert(sodium_iris_should_offer_ram_raise(PROFILE_RAM_MIN));
    assert(sodium_iris_should_offer_ram_raise(768));
    assert(sodium_iris_should_offer_ram_raise(1023));
    assert(!sodium_iris_should_offer_ram_raise(1024));
    assert(!sodium_iris_should_offer_ram_raise(1280));
    assert(!sodium_iris_should_offer_ram_raise(1536));
}

static void test_jar_conflicts(void) {
    assert(sodium_iris_jar_kind("fabric-api-0.155.5+26.1.2.jar") ==
           SODIUM_IRIS_JAR_FABRIC_API);
    assert(sodium_iris_jar_kind("SODIUM-FABRIC-0.8.9+mc26.1.1.JAR") ==
           SODIUM_IRIS_JAR_SODIUM);
    assert(sodium_iris_jar_kind("sodium-fabric-mc1.20.4-0.5.8.jar") ==
           SODIUM_IRIS_JAR_SODIUM);
    assert(sodium_iris_jar_kind("iris-fabric-1.11.4+mc26.1.2.jar") ==
           SODIUM_IRIS_JAR_IRIS);
    assert(sodium_iris_jar_kind("iris-1.7.2+mc1.20.4.jar") ==
           SODIUM_IRIS_JAR_IRIS);
    assert(sodium_iris_jar_kind("iris-mc1.20.4-1.6.17.jar") ==
           SODIUM_IRIS_JAR_IRIS);
    // Other mods are not treated as managed conflicts.
    assert(sodium_iris_jar_kind("sodium-extra-0.5.3+mc1.20.1.jar") ==
           SODIUM_IRIS_JAR_NONE);
    assert(sodium_iris_jar_kind("iris-explorer-1.0.jar") ==
           SODIUM_IRIS_JAR_NONE);
    assert(sodium_iris_jar_kind("fabric-api-0.155.5.jar.part") ==
           SODIUM_IRIS_JAR_NONE);
    assert(sodium_iris_jar_kind("dir/sodium-fabric-1.jar") ==
           SODIUM_IRIS_JAR_NONE);
    assert(sodium_iris_jar_kind("sodium-fabric-.jar") ==
           SODIUM_IRIS_JAR_SODIUM); // still a jar name; exact target checked by caller
    assert(sodium_iris_jar_kind("") == SODIUM_IRIS_JAR_NONE);
    assert(sodium_iris_jar_kind(NULL) == SODIUM_IRIS_JAR_NONE);

    assert(sodium_iris_jar_conflicts("sodium-fabric-old.jar",
                                     "sodium-fabric-pinned.jar"));
    assert(!sodium_iris_jar_conflicts("sodium-fabric-pinned.jar",
                                      "sodium-fabric-pinned.jar"));
    assert(!sodium_iris_jar_conflicts("SODIUM-FABRIC-PINNED.JAR",
                                      "sodium-fabric-pinned.jar"));
    assert(sodium_iris_jar_conflicts("fabric-api-old.jar", NULL));
    assert(sodium_iris_jar_conflicts("iris-fabric-old.jar",
                                     "iris-fabric-pinned.jar"));
    assert(sodium_iris_jar_conflicts("iris-1.7.2+mc1.20.4.jar",
                                     "iris-fabric-pinned.jar"));
    assert(!sodium_iris_jar_conflicts("sodium-extra.jar",
                                      "sodium-fabric-pinned.jar"));
    assert(!sodium_iris_jar_conflicts("unrelated.jar",
                                      "sodium-fabric-pinned.jar"));
    assert(strcmp(sodium_iris_jar_kind_label(SODIUM_IRIS_JAR_FABRIC_API),
                  "Fabric API") == 0);
    assert(strcmp(sodium_iris_jar_kind_label(SODIUM_IRIS_JAR_SODIUM),
                  "Sodium") == 0);
    assert(strcmp(sodium_iris_jar_kind_label(SODIUM_IRIS_JAR_IRIS),
                  "Iris") == 0);
}

int main(void) {
    test_pin_table();
    test_support_gating();
    test_ram_advice();
    test_jar_conflicts();
    printf("sodium_iris_test: ok\n");
    return 0;
}
