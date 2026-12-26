#pragma once

#include <stddef.h>

// Minimal QR Code encoder owned by this project (no third-party library).
// Byte mode, error correction level L, versions 1-32 (up to 1800 bytes,
// enough for the crash viewer's prefilled GitHub issue URL). Used by the
// crash report viewer to show a scannable prefilled issue QR code.

#define QR_CODE_MAX_VERSION 32
#define QR_CODE_MAX_DIM 145
#define QR_CODE_MAX_BYTES 1800

// Encodes `text` as a QR Code byte-mode symbol with error correction L.
// Writes the square module matrix (1 = dark, 0 = light, row-major) into
// `modules`, which must hold at least dim*dim bytes.
// Returns the matrix dimension (17 + 4*version), or 0 on failure
// (NULL/empty/too long text or too small output buffer). `mask_out` receives
// the chosen mask pattern 0-7 when non-NULL.
int qr_encode_byte_l(const char *text, unsigned char *modules, size_t cap,
                     int *mask_out);
