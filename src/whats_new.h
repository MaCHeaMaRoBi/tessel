#pragma once

#include <stddef.h>

// "What's new" release notes and one-shot seen-version state.
//
// Notes are compiled into the launcher (owned code, no assets or network) and
// use the version supplied by main.cpp (from TESSEL_VERSION at runtime). The
// only runtime file is /data/tessel/whats_new.cfg with a bounded
// "last_seen_version=<version>" line; it never contains secrets or account data
// and is intentionally excluded from settings_backup.cfg.

#define WHATS_NEW_VERSION_MAX 32
#define WHATS_NEW_MAX_LINES 64
#define WHATS_NEW_LINE_MAX 112
#define WHATS_NEW_VISIBLE_LINES 17
#define WHATS_NEW_CFG_MAX_BYTES 256

enum WhatsNewLineKind {
    WHATS_NEW_HEADING = 0,
    WHATS_NEW_BULLET = 1,
    WHATS_NEW_BODY = 2,
    WHATS_NEW_BLANK = 3
};

struct WhatsNewLine {
    char text[WHATS_NEW_LINE_MAX];
    unsigned char kind;
};

struct WhatsNewView {
    char version[WHATS_NEW_VERSION_MAX];
    int line_count;
    WhatsNewLine lines[WHATS_NEW_MAX_LINES];
};

struct WhatsNewState {
    bool seen_known;
    char last_seen_version[WHATS_NEW_VERSION_MAX];
};

enum WhatsNewDecision {
    WHATS_NEW_NONE = 0, // already seen the current version
    WHATS_NEW_SEED = 1, // silently record current version (fresh/downgrade)
    WHATS_NEW_SHOW = 2  // auto-open the release notes once
};

// Version strings match the release version format (e.g. "1.11", "1.12").
bool whats_new_valid_version(const char *version);
// Compares two valid versions numerically; returns -1, 0 or 1. Invalid
// versions compare as less than valid ones (equal invalid versions -> 0).
int whats_new_compare_versions(const char *a, const char *b);

// Builds the bounded, pre-wrapped release-note view for the given runtime
// version. `{VERSION}` placeholders in compiled notes are substituted.
void whats_new_build_view(const char *version, WhatsNewView *out);

// Clamps a line scroll offset for a viewer showing `visible` lines.
int whats_new_scroll_clamp(int total_lines, int visible_lines, int offset);

// Reads /data/tessel/whats_new.cfg (regular file only, bounded, symlink and
// non-regular rejected; unknown keys ignored, last valid last_seen_version
// wins). Missing/invalid files leave seen_known = false and return false.
bool whats_new_state_load(const char *path, WhatsNewState *out);

// Atomically writes last_seen_version=<version> (unique temp + 0644 + fsync +
// rename). Returns false on any validation/write error.
bool whats_new_state_save(const char *path, const char *version);

// True when prior launcher state exists under data_root (for example a 1.11
// install before whats_new.cfg existed). Uses existence/type checks only and
// never reads settings.cfg, account data or other secret files.
bool whats_new_prior_install(const char *data_root);

// Pure show-once decision table:
//   seen == current              -> NONE
//   seen < current (upgrade)     -> SHOW
//   seen > current (downgrade)   -> SEED
//   no/invalid seen, prior state -> SHOW
//   no/invalid seen, fresh       -> SEED
WhatsNewDecision whats_new_decision(const WhatsNewState *state,
                                    const char *current_version,
                                    bool prior_install);
