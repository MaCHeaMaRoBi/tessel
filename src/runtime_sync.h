#pragma once

#include <stddef.h>

// Extracts the bundled Orbis OpenJDK runtime + jdkpatch from the package
// bundle (assets/jre-runtime.bundle) into dst_root (/data/tessel) when the
// version stamp differs or critical files are missing. Ensures jvm_extra.txt
// carries the required jdk.net and java.base patch-module flags. The desktop
// PlatformFontInfo patch is loaded only by pre-1.6 launches (mc_launch.cpp).
// Returns 1 if files were extracted, 0 if already up to date, -1 on error.
int runtime_sync_bundle(const char *bundle_path, const char *dst_root,
                        const char *version, char *err, size_t err_sz);

// Writes the console's configured DNS servers (from sceNetCtlGetInfo) to the
// file read by the patched java.base ResolverConfigurationImpl. Removes a
// stale file when neither server is valid.
bool runtime_sync_write_dns_config(const char *path, const char *primary,
                                   const char *secondary, char *err,
                                   size_t err_sz);
