#pragma once

#include "usb_import.h"

// Background USB import scan/copy manager. One AsyncJob at a time; workers
// never touch UI objects and publish a mutex-protected status/plan snapshot.
// Call tick() once per UI frame and stop() before launch/teardown.
enum UsbImportOp {
    USB_IMPORT_OP_NONE = 0,
    USB_IMPORT_OP_SCAN,
    USB_IMPORT_OP_COPY,
};

enum UsbImportPhase {
    USB_IMPORT_PHASE_IDLE = 0,
    USB_IMPORT_PHASE_RUNNING,
    USB_IMPORT_PHASE_DONE,
    USB_IMPORT_PHASE_ERROR,
    USB_IMPORT_PHASE_CANCELLED,
};

struct UsbImportStatus {
    int op;
    int phase;
    int stage; // 0 scan, 1 copy, 2 commit
    long long done_bytes;
    long long total_bytes;
    long long done_files;
    long long total_files;
    int done_items;
    int total_items;
    char item[USB_IMPORT_NAME_MAX];
    char message[256];
};

int usb_import_manager_scan_begin(const char *game_dir);
int usb_import_manager_copy_begin(const UsbImportPlan *plan,
                                  bool overwrite_conflicts);

// Returns 1 while busy, 2 once on completion/cancel (event), 0 idle.
int usb_import_manager_tick(void);
bool usb_import_manager_busy(void);
void usb_import_manager_snapshot(UsbImportStatus *out);
bool usb_import_manager_result_plan(UsbImportPlan *out);
void usb_import_manager_cancel(void);
// Cooperative cancel + join; call before launch/teardown.
void usb_import_manager_stop(void);
