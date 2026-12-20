#pragma once

#include <stddef.h>

// Copies the native PRX bundle shipped in the package from src_dir
// (/app0/assets) into dst_dir (/data/tessel/natives) when the
// version stamp differs or any destination file is missing.
// Returns 1 if files were copied, 0 if already up to date, -1 on error.
int natives_sync_bundle(const char *src_dir, const char *dst_dir,
                        const char *version, char *err, size_t err_sz);
