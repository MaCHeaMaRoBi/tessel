#pragma once

#include <stddef.h>

// Extracts the bundled Orbis OpenJDK runtime + jdkpatch from the package
// bundle (assets/jre-runtime.bundle) into dst_root (/data/tessel) when the
// version stamp differs or critical files are missing. Creates jvm_extra.txt
// with the jdk.net patch module flag if it does not exist.
// Returns 1 if files were extracted, 0 if already up to date, -1 on error.
int runtime_sync_bundle(const char *bundle_path, const char *dst_root,
                        const char *version, char *err, size_t err_sz);
