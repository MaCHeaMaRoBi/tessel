#pragma once

#include <cstddef>
#include <string>
#include <vector>

// Advanced override detection for debugging files. Reads only key names (never
// values) from runtime_env.cfg and jvm_extra.txt, plus the active profile's
// extra JVM option tokens, for log/UI/crash-report visibility. It deliberately
// does not validate or restrict file contents; these files are debugging hooks.
struct AdvancedOverrides {
    bool runtime_env;
    bool jvm_extra;
    bool profile_jvm;
    std::vector<std::string> runtime_keys;
    std::vector<std::string> jvm_keys;
    std::vector<std::string> profile_keys;
    bool runtime_env_error;
    bool jvm_extra_error;
    AdvancedOverrides()
        : runtime_env(false), jvm_extra(false), profile_jvm(false),
          runtime_env_error(false), jvm_extra_error(false) {}
    bool any() const { return runtime_env || jvm_extra || profile_jvm; }
};

// Scans <root>/runtime_env.cfg and <root>/jvm_extra.txt plus comma/space-free
// profile JVM args. Missing files are not overrides. Unreadable/oversized/
// non-regular files are reported as active with an explicit marker in the key
// list so problems are never silently hidden. Never stores values.
void overrides_scan(const char *root_dir, const char *profile_jvm_args,
                    AdvancedOverrides *out);

// One-line key-name summary (never values). The crash form uses "; " between
// active categories; the log form is the same compact summary. If the key
// list would be too long for one bounded line, an explicit "+N more" marker is
// appended instead of silently truncating.
std::string overrides_summary(const AdvancedOverrides &o);

// Renames <root>/runtime_env.cfg to <root>/runtime_env.cfg.disabled. Fails
// without touching anything if the source is missing/not regular or the
// destination already exists (the rename stays reversible).
bool overrides_disable_runtime_env(const char *root_dir, char *err,
                                   size_t err_sz);
