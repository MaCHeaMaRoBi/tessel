#pragma once

#include <cstddef>
#include "mc_version.h"

// Fetches Mojang's official version manifest and fills out[].
// Returns 0 on success; writes a short reason to err otherwise.
int versions_load(McVersion *out, int max, int *count, char *err, size_t err_sz);

// Result codes for client_download(). Non-zero positive codes are planned
// refusals rather than download failures and leave the verified version JSON
// cached under /data/tessel/versions/<id>/ without downloading client.jar.
#define MC_DOWNLOAD_OK 0
#define MC_DOWNLOAD_UNSUPPORTED 1
#define MC_DOWNLOAD_MISSING_NATIVES 2

// Downloads the selected version JSON and its client.jar from Mojang's servers,
// verifies client.jar against the manifest SHA-1, and stores them under
// /data/tessel/versions/<id>/. After saving the version JSON it classifies the
// version's native plan and refuses unsupported versions/missing native sets
// before downloading client.jar. Returns 0 on success, a positive refusal code
// above, or -1 on error.
int client_download(const McVersion *v, char *err, size_t err_sz);
