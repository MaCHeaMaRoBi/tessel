#pragma once

#include <stddef.h>
#include <stdint.h>

// Safe, host-testable importer for a USB stick's <mount>/tessel folder.
// Layout (exact names at the stick's tessel/ root):
//   tessel/mods/<name>.jar
//   tessel/resourcepacks/<name>.zip or <folder>/pack.mcmeta
//   tessel/shaderpacks/<name>.zip or <folder>/shaders/...
//   tessel/worlds/<folder>/level.dat
// The USB stick is read-only: every source open is O_RDONLY|O_NOFOLLOW and no
// write/rename/unlink is ever performed on the stick. Destinations are staged
// under the profile game folder and committed with atomic renames only after
// the whole copy succeeds; cancel/failure removes staging state.

#define USB_IMPORT_MAX_ITEMS 128
#define USB_IMPORT_NAME_MAX 128
#define USB_IMPORT_PATH_MAX 512
#define USB_IMPORT_ERROR_MAX 192
#define USB_IMPORT_WARNING_MAX 192
#define USB_IMPORT_RESERVE_BYTES (16LL * 1024 * 1024)
#define USB_IMPORT_MAX_FILES 65536
#define USB_IMPORT_MAX_DEPTH 32
#define USB_IMPORT_MAX_ZIP_ENTRIES 20000
#define USB_IMPORT_MAX_ZIP_CD_BYTES (32u * 1024u * 1024u)

enum UsbImportKind {
    USB_IMPORT_KIND_MOD = 0,
    USB_IMPORT_KIND_RESOURCEPACK,
    USB_IMPORT_KIND_SHADERPACK,
    USB_IMPORT_KIND_WORLD,
    USB_IMPORT_KIND_COUNT
};

struct UsbImportItem {
    char name[USB_IMPORT_NAME_MAX];
    unsigned char kind;
    bool is_dir;
    bool valid;
    bool conflict;
    long long size_bytes;
    long long file_count;
    char error[96]; // why skipped when !valid
};

struct UsbImportPlan {
    char usb_root[USB_IMPORT_PATH_MAX]; // <mount>/tessel
    char game_dir[USB_IMPORT_PATH_MAX];
    int count;
    int valid_count;
    int invalid_count;
    int conflict_count;
    long long total_bytes;
    long long total_files;
    bool free_known;
    long long free_bytes;
    bool space_ok;
    char warning[USB_IMPORT_WARNING_MAX];
    char error[USB_IMPORT_ERROR_MAX];
    UsbImportItem items[USB_IMPORT_MAX_ITEMS];
};

struct UsbImportProgress {
    long long done_bytes;
    long long total_bytes;
    long long done_files;
    long long total_files;
    int done_items;
    int total_items;
    int stage; // 0 scan, 1 copy, 2 commit
    char item[USB_IMPORT_NAME_MAX];
};

typedef void (*UsbImportProgressFn)(void *ctx,
                                    const UsbImportProgress *progress);
typedef bool (*UsbImportCancelFn)(void *ctx); // true = cancel requested

const char *usb_import_kind_label(int kind);
const char *usb_import_kind_dir(int kind);

// Direct-child/component validation: bounded safe UTF-8, no separators,
// control chars, leading dot, "." or "..".
bool usb_import_valid_name(const char *name);

// Discovers the first mount containing a real, non-symlink tessel/ folder.
bool usb_import_discover(const char *const *mounts, int mount_count,
                         char *out, size_t out_sz);
bool usb_import_find_usb(char *out, size_t out_sz);

// Validates a zip/jar structure (EOCD + central directory + local headers)
// without extracting or writing anything. Rejects truncated/encrypted/zip64,
// unsafe entry names and malformed bounds.
bool usb_import_validate_zip(const char *path, long long size, char *err,
                             size_t err_sz);

// Scans <usb_tessel_root> and measures all candidate items without writing
// anywhere. Invalid/skipped items are listed with error text; conflicts are
// noted for later overwrite confirmation. `game_dir` must already exist.
bool usb_import_scan(const char *usb_tessel_root, const char *game_dir,
                     UsbImportPlan *out, char *err, size_t err_sz,
                     UsbImportProgressFn progress, void *progress_ctx,
                     UsbImportCancelFn cancelled, void *cancel_ctx);

// Copies all valid items in plan into plan->game_dir using hidden staging
// directories and atomic commit renames. If overwrite_conflicts is false and
// any destination exists (checked at start and again before commit), fails
// without changing anything. Re-checks free space before copying.
bool usb_import_copy(const UsbImportPlan *plan, bool overwrite_conflicts,
                     char *err, size_t err_sz,
                     UsbImportProgressFn progress, void *progress_ctx,
                     UsbImportCancelFn cancelled, void *cancel_ctx);
