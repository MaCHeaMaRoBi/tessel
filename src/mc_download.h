#pragma once

#include <cstddef>
#include "mc_version.h"

// Fetches Mojang's official version manifest and fills out[].
// Returns 0 on success; writes a short reason to err otherwise.
int versions_load(McVersion *out, int max, int *count, char *err, size_t err_sz);

// Downloads the selected version JSON and its client.jar from Mojang's servers,
// verifies client.jar against the manifest SHA-1, and stores them under
// /data/tessel/versions/<id>/. Returns 0 on success.
int client_download(const McVersion *v, char *err, size_t err_sz);
