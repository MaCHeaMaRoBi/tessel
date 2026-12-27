// Host-side version compatibility sweep over curated real Mojang metadata
// fixtures (tests/fixtures/version_sweep, metadata only, no game jars).
// Pins manifest/version JSON parsing, LWJGL/native-plan classification and
// asset-index selection across old releases, snapshots, pre-releases and the
// newest versions. Offline and deterministic; no network access.

#include "mc_version.h"
#include "sha1.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static const char *FIXTURE_ROOT = "tests/fixtures/version_sweep";

static bool read_file(const std::string &path, std::string *out) {
    out->clear();
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return false;
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return false;
    }
    long n = ftell(f);
    if (n <= 0 || n > 4 * 1024 * 1024 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return false;
    }
    out->resize((size_t)n);
    size_t got = fread(&(*out)[0], 1, (size_t)n, f);
    fclose(f);
    if (got != (size_t)n) {
        out->clear();
        return false;
    }
    return true;
}

static std::string sha1_hex(const std::string &data) {
    Sha1 ctx;
    uint8_t digest[20];
    sha1_init(&ctx);
    sha1_update(&ctx, data.data(), data.size());
    sha1_final(&ctx, digest);
    static const char hx[] = "0123456789abcdef";
    std::string out(40, '0');
    for (int i = 0; i < 20; i++) {
        out[(size_t)i * 2] = hx[digest[i] >> 4];
        out[(size_t)i * 2 + 1] = hx[digest[i] & 15];
    }
    return out;
}

static const McVersion *find_version(const std::vector<McVersion> &entries,
                                     const char *id) {
    for (size_t i = 0; i < entries.size(); i++)
        if (strcmp(entries[i].id, id) == 0) return &entries[i];
    return NULL;
}

struct VersionCase {
    const char *id;
    const char *lwjgl;   // "" => LWJGL 2 / no LWJGL 3 entry
    McNativePlan plan;
    const char *natives_dir; // empty for unsupported plans
    const char *asset_index;
    int libs;
    int duplicates;
    int linux_native_artifacts;
    bool has_log;
};

// Expected values were verified against the live Mojang manifest/version JSON
// snapshot used to build the fixtures. Duplicate counts document the real
// 1.13-1.18 base-artifact repetition alongside classifier entries; Linux
// native artifacts are the 1.19+ "-natives-linux" jars included in the plan.
static const VersionCase CASES[] = {
    {"26.4.1", "3.4.3-mojang", MC_NATIVE_MODERN_SDL, "/data/tessel/natives", "36", 67, 0, 11, true},
    {"26.4-pre-3", "3.4.3-mojang", MC_NATIVE_MODERN_SDL, "/data/tessel/natives", "36", 67, 0, 11, true},
    {"26.4-pre-1", "3.4.3", MC_NATIVE_MODERN_SDL, "/data/tessel/natives", "36", 67, 0, 11, true},
    {"26.3", "3.4.3", MC_NATIVE_MODERN_SDL, "/data/tessel/natives", "34", 66, 0, 11, true},
    {"26.3-snapshot-4", "3.4.1", MC_NATIVE_MODERN_SDL, "/data/tessel/natives", "33", 68, 0, 12, true},
    {"26.3-snapshot-3", "3.4.1", MC_NATIVE_GLFW_341, "/data/tessel/natives-lwjgl/3.4.1", "33", 68, 0, 12, true},
    {"26.3-snapshot-2", "3.4.1", MC_NATIVE_GLFW_341, "/data/tessel/natives-lwjgl/3.4.1", "33", 68, 0, 12, true},
    {"26.3-snapshot-1", "3.4.1", MC_NATIVE_GLFW_341, "/data/tessel/natives-lwjgl/3.4.1", "33", 68, 0, 12, true},
    {"26.2", "3.4.1", MC_NATIVE_GLFW_341, "/data/tessel/natives-lwjgl/3.4.1", "32", 68, 0, 12, true},
    {"26.1", "3.4.1", MC_NATIVE_GLFW_341, "/data/tessel/natives-lwjgl/3.4.1", "30", 61, 0, 9, true},
    {"25w43a", "3.3.6", MC_NATIVE_UNSUPPORTED_GLFW, "", "28", 63, 0, 9, true},
    {"1.21.4", "3.3.3", MC_NATIVE_GLFW_333, "/data/tessel/natives-lwjgl/3.3.3", "19", 70, 0, 9, true},
    {"1.20.4", "3.3.2", MC_NATIVE_GLFW_332, "/data/tessel/natives-lwjgl/3.3.2", "12", 52, 0, 7, true},
    {"1.20.1", "3.3.1", MC_NATIVE_GLFW_331, "/data/tessel/natives-lwjgl/3.3.1", "5", 52, 0, 7, true},
    {"1.19.4", "3.3.1", MC_NATIVE_GLFW_331, "/data/tessel/natives-lwjgl/3.3.1", "3", 52, 0, 7, true},
    {"1.16.5", "3.2.2", MC_NATIVE_LEGACY_322, "/data/tessel/natives-lwjgl/3.2.2", "1.16", 41, 8, 0, true},
    {"1.14.4", "3.2.2", MC_NATIVE_LEGACY_322, "/data/tessel/natives-lwjgl/3.2.2", "1.14", 39, 7, 0, true},
    {"1.14", "3.2.1", MC_NATIVE_GLFW_321, "/data/tessel/natives-lwjgl/3.2.1", "1.14", 40, 7, 0, true},
    {"1.14 Pre-Release 1", "3.2.1", MC_NATIVE_GLFW_321, "/data/tessel/natives-lwjgl/3.2.1", "1.14", 40, 7, 0, true},
    {"1.13.2", "3.1.6", MC_NATIVE_GLFW_316, "/data/tessel/natives-lwjgl/3.1.6", "1.13.1", 43, 7, 0, true},
    {"1.12.2", "", MC_NATIVE_LWJGL2, "/data/tessel/natives-lwjgl/2.9.x", "1.12", 33, 1, 0, true},
    {"1.7.10", "", MC_NATIVE_LWJGL2, "/data/tessel/natives-lwjgl/2.9.x", "1.7.10", 29, 0, 0, true},
    {"1.6.4", "", MC_NATIVE_LWJGL2, "/data/tessel/natives-lwjgl/2.9.x", "legacy", 16, 0, 0, false},
    {"1.5.2", "", MC_NATIVE_LWJGL2, "/data/tessel/natives-lwjgl/2.9.x", "pre-1.6", 7, 0, 0, false},
    {"rd-132211", "", MC_NATIVE_UNSUPPORTED_LWJGL2, "", "pre-1.6", 7, 0, 0, false},
};

static const char *SPACE_IDS[] = {
    "1.14.2 Pre-Release 4", "1.14.2 Pre-Release 3", "1.14.2 Pre-Release 2",
    "1.14.2 Pre-Release 1", "1.14.1 Pre-Release 2", "1.14.1 Pre-Release 1",
    "1.14 Pre-Release 5", "1.14 Pre-Release 4", "1.14 Pre-Release 3",
    "1.14 Pre-Release 2", "1.14 Pre-Release 1", "3D Shareware v1.34",
};

int main(void) {
    // Real manifest excerpt: all selected fixture versions plus every real
    // manifest ID containing a space (12 entries). Metadata only.
    std::string manifest_path = std::string(FIXTURE_ROOT) + "/manifest_v2_excerpt.json";
    std::string manifest;
    assert(read_file(manifest_path, &manifest));

    std::vector<McVersion> entries(128);
    int n = 0;
    assert(manifest_parse(manifest.c_str(), entries.data(), (int)entries.size(), &n));
    assert(n == 59);
    entries.resize((size_t)n);
    assert(strcmp(entries[0].id, "26.4.1") == 0);
    assert(strcmp(entries[n - 1].id, "rd-132211") == 0);
    for (int i = 0; i < n; i++) {
        assert(mc_id_valid(entries[i].id, 64));
        assert(strlen(entries[i].sha1) == 40);
        assert(entries[i].type[0] != '\0');
        assert(strlen(entries[i].url) > 8);
    }
    for (size_t i = 0; i < sizeof(SPACE_IDS) / sizeof(SPACE_IDS[0]); i++) {
        const McVersion *v = find_version(entries, SPACE_IDS[i]);
        assert(v != NULL);
        assert(mc_id_valid(v->id, 64));
    }
    assert(find_version(entries, "26.4.1") != NULL);
    assert(find_version(entries, "rd-132211") != NULL);
    assert(find_version(entries, "1.14.3") != NULL);
    assert(find_version(entries, "3D Shareware v1.34") != NULL);
    assert(strcmp(find_version(entries, "3D Shareware v1.34")->type, "snapshot") == 0);

    // Manifest-only status must agree with the authoritative hardware-confirmed
    // list and the real version-JSON classification families. Exactly the
    // README-confirmed IDs present in this fixture are Confirmed; every other
    // manifest entry is Experimental (mapped family) or Not supported yet.
    {
        static const char *const CONFIRMED[] = {
            "26.4.1", "26.3", "1.16.5", "1.13.2",
            "1.14.2", "1.20.1", "1.20.4", "1.21.11",
            "1.18.2", "1.19.4", "1.14 Pre-Release 3",
            "26.1", "26.2", "1.12.2", "1.7.10", "1.6.4",
            "1.5.2", "1.0", "26.3-snapshot-1", "26.3-snapshot-2",
            "26.3-snapshot-3",
        };
        int confirmed_seen = 0;
        for (int i = 0; i < n; i++) {
            McVersionStatus st =
                mc_version_status_for_id(entries[i].id, entries[i].type);
            if (mc_version_is_confirmed(entries[i].id)) {
                assert(st == MC_VERSION_STATUS_CONFIRMED);
                confirmed_seen++;
            } else {
                assert(st != MC_VERSION_STATUS_CONFIRMED);
            }
            McNativePlan ip =
                mc_version_id_plan_estimate(entries[i].id, entries[i].type);
            if (mc_native_plan_supported(ip) &&
                !mc_version_is_confirmed(entries[i].id))
                assert(st == MC_VERSION_STATUS_EXPERIMENTAL);
            if (!mc_native_plan_supported(ip))
                assert(st == MC_VERSION_STATUS_NOT_SUPPORTED);
        }
        assert(confirmed_seen == 21);
        for (size_t i = 0; i < sizeof(CONFIRMED) / sizeof(CONFIRMED[0]); i++) {
            const McVersion *cv = find_version(entries, CONFIRMED[i]);
            assert(cv != NULL);
            assert(mc_version_status_for_id(cv->id, cv->type) ==
                   MC_VERSION_STATUS_CONFIRMED);
        }
        const char *unsupported_manifest[] = {
            "25w43a",
            "18w01a", "a1.2.6",
        };
        for (size_t i = 0; i < sizeof(unsupported_manifest) /
                                       sizeof(unsupported_manifest[0]); i++) {
            const McVersion *uv = find_version(entries, unsupported_manifest[i]);
            assert(uv != NULL);
            assert(mc_version_status_for_id(uv->id, uv->type) ==
                   MC_VERSION_STATUS_NOT_SUPPORTED);
        }
        const char *experimental_manifest[] = {
            "26.4.1-rc-4", "26.4-pre-3", "26.3-snapshot-4",
            "1.21.4", "1.14.4", "1.14 Pre-Release 1", "24w14potato",
            "3D Shareware v1.34", "1.20.6",
        };
        for (size_t i = 0; i < sizeof(experimental_manifest) /
                                       sizeof(experimental_manifest[0]); i++) {
            const McVersion *ev = find_version(entries, experimental_manifest[i]);
            assert(ev != NULL);
            assert(mc_version_status_for_id(ev->id, ev->type) ==
                   MC_VERSION_STATUS_EXPERIMENTAL);
            char warn[192] = "";
            assert(mc_version_experimental_warning(ev->id, warn,
                                                   sizeof(warn)));
            assert(strncmp(warn, "Experimental:", 13) == 0);
            assert(strstr(warn, ev->id) != NULL);
        }
    }

    // Every version JSON fixture must be a real, unmodified manifest entry:
    // its raw bytes hash to the manifest SHA-1, and all parsers accept it
    // with the expected LWJGL/native-plan/asset-index classification.
    for (size_t c = 0; c < sizeof(CASES) / sizeof(CASES[0]); c++) {
        const VersionCase &vc = CASES[c];
        std::string path = std::string(FIXTURE_ROOT) + "/versions/" + vc.id + ".json";
        std::string json;
        if (!read_file(path, &json)) {
            fprintf(stderr, "missing fixture: %s\n", path.c_str());
            return 1;
        }
        const McVersion *mv = find_version(entries, vc.id);
        assert(mv != NULL);
        assert(sha1_hex(json) == mv->sha1);

        McClientFile client;
        assert(version_client_parse(json.c_str(), &client));
        assert(strlen(client.sha1) == 40 && client.size > 0);
        assert(strstr(client.url, "https://") == client.url);

        char lwjgl[64] = "";
        bool have_lwjgl = version_lwjgl_version(json.c_str(), lwjgl, sizeof(lwjgl));
        assert(have_lwjgl == (vc.lwjgl[0] != '\0'));
        if (have_lwjgl) assert(strcmp(lwjgl, vc.lwjgl) == 0);

        McNativeClassification info;
        assert(version_native_classify(json.c_str(), &info));
        McNativePlan plan = version_native_plan(json.c_str());
        assert(plan == vc.plan && info.plan == vc.plan);
        assert(mc_version_id_plan_estimate(vc.id, mv->type) == vc.plan);
        McVersionStatus status = mc_version_status_for_id(vc.id, mv->type);
        if (mc_version_is_confirmed(vc.id))
            assert(status == MC_VERSION_STATUS_CONFIRMED);
        else if (mc_native_plan_supported(vc.plan))
            assert(status == MC_VERSION_STATUS_EXPERIMENTAL);
        else
            assert(status == MC_VERSION_STATUS_NOT_SUPPORTED);
        char warn[192] = "";
        if (status == MC_VERSION_STATUS_EXPERIMENTAL) {
            assert(mc_version_experimental_warning(vc.id, warn, sizeof(warn)));
            assert(strncmp(warn, "Experimental:", 13) == 0);
            assert(strstr(warn, vc.id) != NULL);
        } else {
            assert(!mc_version_experimental_warning(vc.id, warn, sizeof(warn)));
            assert(warn[0] == '\0');
        }
        assert(mc_native_plan_name(plan) != NULL && mc_native_plan_name(plan)[0] != '\0');
        assert(mc_native_plan_set_id(plan) != NULL && mc_native_plan_set_id(plan)[0] != '\0');
        assert(mc_native_plan_label(plan) != NULL && mc_native_plan_label(plan)[0] != '\0');
        char ndir[256] = "";
        bool supported = mc_native_plan_supported(plan);
        if (supported) {
            assert(vc.natives_dir[0] != '\0');
            assert(mc_native_plan_dir(plan, "/data/tessel/natives", ndir,
                                      sizeof(ndir)));
            assert(strcmp(ndir, vc.natives_dir) == 0);
        } else {
            assert(vc.natives_dir[0] == '\0');
            assert(!mc_native_plan_supported(plan));
            assert(!mc_native_plan_dir(plan, "/data/tessel/natives", ndir,
                                       sizeof(ndir)));
            char msg[256] = "";
            mc_native_unsupported_status(vc.id, &info, msg, sizeof(msg));
            assert(strstr(msg, "not supported yet") != NULL);
            assert(strstr(msg, vc.id) != NULL);
        }

        char ai_id[64] = "";
        assert(version_asset_index_id(json.c_str(), ai_id, sizeof(ai_id)));
        assert(strcmp(ai_id, vc.asset_index) == 0);

        std::vector<McLibrary> libs(512);
        int nlibs = 0;
        McAssetIndex ai;
        McLogConfig log;
        bool has_log = false;
        assert(version_plan_parse(json.c_str(), libs.data(), (int)libs.size(),
                                  &nlibs, &ai, &log, &has_log));
        assert(nlibs == vc.libs);
        assert(strcmp(ai.id, vc.asset_index) == 0);
        assert(strlen(ai.sha1) == 40 && ai.size > 0);
        assert(strstr(ai.url, "https://") == ai.url);
        assert(has_log == vc.has_log);
        if (has_log) assert(log.id[0] != '\0' && strlen(log.sha1) == 40);

        // The install path caps MAX_LIBS at 256; all real fixtures fit.
        std::vector<McLibrary> libs256(256);
        int n256 = 0;
        McAssetIndex ai2;
        McLogConfig log2;
        bool has_log2 = false;
        assert(version_plan_parse(json.c_str(), libs256.data(), 256, &n256,
                                  &ai2, &log2, &has_log2));
        assert(n256 == nlibs);

        int duplicates = 0;
        int linux_natives = 0;
        for (int i = 0; i < nlibs; i++) {
            for (int k = 0; k < i; k++) {
                if (strcmp(libs[i].path, libs[k].path) == 0) {
                    duplicates++;
                    break;
                }
            }
            if (strstr(libs[i].path, "-natives-linux") != NULL)
                linux_natives++;
        }
        assert(duplicates == vc.duplicates);
        assert(linux_natives == vc.linux_native_artifacts);
    }

    // Conservative native-plan edge cases: malformed/empty JSON never claims
    // a supported plan; an unknown LWJGL 3 version without SDL/GLFW modules is
    // unsupported rather than silently mapped to the modern set.
    assert(version_native_plan(NULL) == MC_NATIVE_UNSUPPORTED_UNKNOWN);
    assert(version_native_plan("not json") == MC_NATIVE_UNSUPPORTED_UNKNOWN);
    assert(version_native_plan("{\"libraries\":[]}") == MC_NATIVE_UNSUPPORTED_UNKNOWN);
    assert(version_native_plan(
               "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.3.3\"}]}") ==
           MC_NATIVE_UNSUPPORTED_UNKNOWN);
    assert(version_native_plan(
               "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.4.1\"},"
               "{\"name\":\"org.lwjgl:lwjgl-sdl:3.4.1\"}]}") ==
           MC_NATIVE_MODERN_SDL);
    assert(version_native_plan(
               "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.4.1\"},"
               "{\"name\":\"org.lwjgl:lwjgl-glfw:3.4.1\"}]}") ==
           MC_NATIVE_GLFW_341);
    assert(version_native_plan(
               "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.4.1\"},"
               "{\"name\":\"org.lwjgl:lwjgl-glfw:3.4.1\"},"
               "{\"name\":\"org.lwjgl:lwjgl-vulkan:3.4.1\"}]}") ==
           MC_NATIVE_UNSUPPORTED_GLFW);
    assert(version_native_plan(
               "{\"id\":\"26.2\",\"libraries\":["
               "{\"name\":\"org.lwjgl:lwjgl:3.4.1\"},"
               "{\"name\":\"org.lwjgl:lwjgl-glfw:3.4.1\"},"
               "{\"name\":\"org.lwjgl:lwjgl-vulkan:3.4.1\"}]}") ==
           MC_NATIVE_GLFW_341);
    assert(version_native_plan(
               "{\"id\":\"26.3-snapshot-1\",\"libraries\":["
               "{\"name\":\"org.lwjgl:lwjgl:3.4.1\"},"
               "{\"name\":\"org.lwjgl:lwjgl-glfw:3.4.1\"},"
               "{\"name\":\"org.lwjgl:lwjgl-vulkan:3.4.1\"}]}") ==
           MC_NATIVE_GLFW_341);
    assert(version_native_plan(
               "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.3.6\"},"
               "{\"name\":\"org.lwjgl:lwjgl-glfw:3.3.6\"}]}") ==
           MC_NATIVE_UNSUPPORTED_GLFW);
    assert(version_native_plan(
               "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.1.2\"},"
               "{\"name\":\"org.lwjgl:lwjgl-glfw:3.1.2\"}]}") ==
           MC_NATIVE_UNSUPPORTED_GLFW);
    assert(version_native_plan(
               "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.1.6\"},"
               "{\"name\":\"org.lwjgl:lwjgl-glfw:3.1.6\"}]}") ==
           MC_NATIVE_GLFW_316);
    assert(version_native_plan(
               "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.2.1\"},"
               "{\"name\":\"org.lwjgl:lwjgl-glfw:3.2.1\"}]}") ==
           MC_NATIVE_GLFW_321);
    assert(version_native_plan(
               "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.3.1\"},"
               "{\"name\":\"org.lwjgl:lwjgl-glfw:3.3.1\"}]}") ==
           MC_NATIVE_GLFW_331);
    assert(version_native_plan(
               "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.3.2\"},"
               "{\"name\":\"org.lwjgl:lwjgl-glfw:3.3.2\"}]}") ==
           MC_NATIVE_GLFW_332);
    assert(version_native_plan(
               "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.3.3\"},"
               "{\"name\":\"org.lwjgl:lwjgl-glfw:3.3.3\"}]}") ==
           MC_NATIVE_GLFW_333);
    // Ambiguous windowing metadata never maps to a set.
    assert(version_native_plan(
               "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.4.1\"},"
               "{\"name\":\"org.lwjgl:lwjgl-sdl:3.4.1\"},"
               "{\"name\":\"org.lwjgl:lwjgl-glfw:3.4.1\"}]}") ==
           MC_NATIVE_UNSUPPORTED_UNKNOWN);
    assert(version_native_plan(
               "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.3.3\"},"
               "{\"name\":\"org.lwjgl:lwjgl-sdl:3.3.3\"}]}") ==
           MC_NATIVE_UNSUPPORTED_UNKNOWN);
    // Exact legacy 3.2.2 behavior is preserved.
    assert(version_native_plan(
               "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.2.2\"}]}") ==
           MC_NATIVE_LEGACY_322);
    assert(version_native_plan(
               "{\"libraries\":[{\"name\":\"org.lwjgl.lwjgl:lwjgl:2.9.4-nightly-20150209\"}]}") ==
           MC_NATIVE_UNSUPPORTED_LWJGL2);

    // Plan directories are pinned for the confirmed modern/legacy sets and
    // every experimental GLFW family, and overflow/bad arguments are rejected.
    {
        struct DirCase { McNativePlan p; const char *suffix; const char *name; };
        static const DirCase D[] = {
            {MC_NATIVE_MODERN_SDL, "", "modern-sdl"},
            {MC_NATIVE_LEGACY_322, "-lwjgl/3.2.2", "legacy-3.2.2"},
            {MC_NATIVE_GLFW_316, "-lwjgl/3.1.6", "glfw-3.1.6"},
            {MC_NATIVE_GLFW_321, "-lwjgl/3.2.1", "glfw-3.2.1"},
            {MC_NATIVE_GLFW_331, "-lwjgl/3.3.1", "glfw-3.3.1"},
            {MC_NATIVE_GLFW_332, "-lwjgl/3.3.2", "glfw-3.3.2"},
            {MC_NATIVE_GLFW_333, "-lwjgl/3.3.3", "glfw-3.3.3"},
            {MC_NATIVE_GLFW_341, "-lwjgl/3.4.1", "glfw-3.4.1"},
        };
        for (size_t i = 0; i < sizeof(D) / sizeof(D[0]); i++) {
            char buf[128], want[128];
            snprintf(want, sizeof(want), "/data/tessel/natives%s", D[i].suffix);
            assert(mc_native_plan_supported(D[i].p));
            assert(strcmp(mc_native_plan_name(D[i].p), D[i].name) == 0);
            assert(strcmp(mc_native_plan_set_id(D[i].p), D[i].name) == 0);
            assert(mc_native_plan_dir(D[i].p, "/data/tessel/natives", buf,
                                      sizeof(buf)));
            assert(strcmp(buf, want) == 0);
            char tiny[8];
            assert(!mc_native_plan_dir(D[i].p, "/data/tessel/natives", tiny,
                                       sizeof(tiny)));
        }
        assert(!mc_native_plan_dir(MC_NATIVE_UNSUPPORTED_GLFW,
                                   "/data/tessel/natives", (char[64]){0}, 64));
        assert(!mc_native_plan_dir(MC_NATIVE_MODERN_SDL, NULL,
                                   (char[64]){0}, 64));
    }
    {
        McNativeClassification ci;
        assert(version_native_classify(
            "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.3.6\"},"
            "{\"name\":\"org.lwjgl:lwjgl-glfw:3.3.6\"}]}", &ci));
        assert(ci.plan == MC_NATIVE_UNSUPPORTED_GLFW);
        assert(strcmp(ci.lwjgl_version, "3.3.6") == 0);
        assert(strcmp(ci.windowing, "glfw") == 0);
        char msg[256] = "";
        mc_native_unsupported_status("25w43a", &ci, msg, sizeof(msg));
        assert(strstr(msg, "not supported yet") != NULL);
        assert(strstr(msg, "25w43a") != NULL);
        assert(strstr(msg, "3.3.6") != NULL);

        assert(version_native_classify(
            "{\"libraries\":[{\"name\":\"org.lwjgl.lwjgl:lwjgl:2.9.4\"}]}", &ci));
        assert(ci.plan == MC_NATIVE_UNSUPPORTED_LWJGL2);
        mc_native_unsupported_status("1.12.2", &ci, msg, sizeof(msg));
        assert(strstr(msg, "not supported yet") != NULL);
        assert(strstr(msg, "LWJGL 2") != NULL);

        assert(version_native_classify(
            "{\"libraries\":[{\"name\":\"org.lwjgl:lwjgl:3.4.1\"},"
            "{\"name\":\"org.lwjgl:lwjgl-sdl:3.4.1\"},"
            "{\"name\":\"org.lwjgl:lwjgl-glfw:3.4.1\"}]}", &ci));
        assert(ci.plan == MC_NATIVE_UNSUPPORTED_UNKNOWN);
        assert(strcmp(ci.windowing, "both") == 0);
        mc_native_unsupported_status("weird", &ci, msg, sizeof(msg));
        assert(strstr(msg, "not supported yet") != NULL);
        mc_native_unsupported_status("weird", NULL, msg, sizeof(msg));
        assert(strstr(msg, "not supported yet") != NULL);
        assert(!version_native_classify(NULL, &ci));
        assert(!version_native_classify("not json", &ci));
        assert(!version_native_classify("{}", NULL));
    }

    puts("version_sweep_test OK");
    return 0;
}
