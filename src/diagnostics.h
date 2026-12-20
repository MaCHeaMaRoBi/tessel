#pragma once

#include <stddef.h>

// Optional verbose native diagnostic logging (Vulkan/Mesa/SDL shims).
// Persisted to /data/tessel/diagnostics.cfg; default is off for normal play.
struct DiagnosticsSettings {
    int verbose_logs; // 0 = off, 1 = on
};

void diagnostics_defaults(DiagnosticsSettings *d);
void diagnostics_cycle(DiagnosticsSettings *d);
bool diagnostics_load(const char *path, DiagnosticsSettings *d);
bool diagnostics_save(const char *path, const DiagnosticsSettings *d);
const char *diagnostics_value(const DiagnosticsSettings *d);
