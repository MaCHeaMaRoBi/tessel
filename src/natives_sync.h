#pragma once

#include <stddef.h>
#include "mc_version.h"

// Copies the native PRX bundle shipped in the package from src_dir
// (/app0/assets) into dst_dir (/data/tessel/natives) when the
// version stamp differs, any destination file is missing, or any mapped
// destination's size/content differs from the bundled source. Without a
// package_id, content is verified for every active set on same-version sync
// too, so a same-version reinstall replaces stale PRXs in required
// (modern/legacy) and optional GLFW sets alike; natives_sync_bundle_ex adds a
// build-fingerprint + destination-size fast path used by the launcher.
// Modern SDL and legacy 3.2.2 sets are always required. Experimental GLFW
// family sets are additive: they are synced only when all of their unique
// base assets exist in src_dir; a missing optional set is skipped without
// touching its destination, while a partially staged set fails loudly.
// Returns 1 if files were copied, 0 if already up to date, -1 on error.
int natives_sync_bundle(const char *src_dir, const char *dst_dir,
                        const char *version, char *err, size_t err_sz);

// Production entry point with a build-time fingerprint of all bundled native
// assets (see build/native_manifest.h). When package_id matches the installed
// stamp and every active destination file still has the recorded size, sync
// returns 0 without re-reading the PRX bytes; a changed package_id or any
// missing/size-changed destination falls back to full content verification.
int natives_sync_bundle_ex(const char *src_dir, const char *dst_dir,
                           const char *version, const char *package_id,
                           char *err, size_t err_sz);

// Returns true when every mapped destination file for a supported native plan
// exists as a regular file below natives_root (e.g. /data/tessel/natives).
// On failure writes the first missing destination basename into missing (if
// provided) and returns false.
bool natives_set_ready(const char *natives_root, McNativePlan plan,
                       char *missing, size_t missing_sz);
