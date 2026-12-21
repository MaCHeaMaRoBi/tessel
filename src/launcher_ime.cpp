#include "launcher_ime.h"
#include "log.h"

#include <cstdio>
#include <cstring>
#include <orbis/CommonDialog.h>
#include <orbis/ImeDialog.h>
#include <orbis/Sysmodule.h>

static void ascii_to_utf16(const char *s, uint16_t *out, size_t out_count) {
    if (!out || out_count == 0) return;
    size_t o = 0;
    if (s) {
        for (size_t i = 0; s[i] && o + 1 < out_count; i++) {
            unsigned char c = (unsigned char)s[i];
            out[o++] = (c < 0x80) ? (uint16_t)c : (uint16_t)'?';
        }
    }
    out[o] = 0;
}

static void utf16_to_utf8(const uint16_t *src, int max_units, char *out, size_t out_sz) {
    if (!out || out_sz == 0) return;
    size_t o = 0;
    for (int i = 0; i < max_units && src[i]; i++) {
        uint32_t c = src[i];
        if (c >= 0xD800 && c <= 0xDBFF) {
            if (i + 1 < max_units) {
                uint32_t lo = src[i + 1];
                if (lo >= 0xDC00 && lo <= 0xDFFF) {
                    c = 0x10000 + ((c - 0xD800) << 10) + (lo - 0xDC00);
                    i++;
                } else {
                    continue;
                }
            } else {
                continue;
            }
        } else if (c >= 0xDC00 && c <= 0xDFFF) {
            continue;
        }
        if (c < 0x80) {
            if (o + 1 >= out_sz) break;
            out[o++] = (char)c;
        } else if (c < 0x800) {
            if (o + 2 >= out_sz) break;
            out[o++] = (char)(0xC0 | (c >> 6));
            out[o++] = (char)(0x80 | (c & 0x3F));
        } else if (c < 0x10000) {
            if (o + 3 >= out_sz) break;
            out[o++] = (char)(0xE0 | (c >> 12));
            out[o++] = (char)(0x80 | ((c >> 6) & 0x3F));
            out[o++] = (char)(0x80 | (c & 0x3F));
        } else {
            if (o + 4 >= out_sz) break;
            out[o++] = (char)(0xF0 | (c >> 18));
            out[o++] = (char)(0x80 | ((c >> 12) & 0x3F));
            out[o++] = (char)(0x80 | ((c >> 6) & 0x3F));
            out[o++] = (char)(0x80 | (c & 0x3F));
        }
    }
    out[o] = 0;
}

LauncherIme::LauncherIme()
    : ready_(false), running_(false), accepted_(false), user_id_(0),
      max_len_(16), opened_(0), none_runs_(0) {
    memset(text_, 0, sizeof(text_));
    memset(title_, 0, sizeof(title_));
    memset(placeholder_, 0, sizeof(placeholder_));
    result_[0] = 0;
}

bool LauncherIme::ensure_ready(int user_id) {
    user_id_ = user_id;
    if (ready_) return true;
    int32_t m1 = sceSysmoduleLoadModule(ORBIS_SYSMODULE_LIBIME);
    int32_t m2 = sceSysmoduleLoadModule(ORBIS_SYSMODULE_IME_DIALOG);
    int32_t cd = sceCommonDialogInitialize();
    logf("launcher ime: init libime=0x%08x imeDialog=0x%08x commonDialog=0x%08x user=%d",
         (unsigned)m1, (unsigned)m2, (unsigned)cd, user_id_);
    ready_ = (m2 == 0 && cd == 0);
    if (!ready_)
        logf("launcher ime: init failed (imeDialog=0x%08x commonDialog=0x%08x)",
             (unsigned)m2, (unsigned)cd);
    return ready_;
}

int32_t LauncherIme::raw_init() {
    OrbisImeDialogSetting p;
    memset(&p, 0, sizeof(p));
    p.userId = (uint32_t)user_id_;
    p.type = ORBIS_TYPE_BASIC_LATIN;
    p.supportedLanguages = 0;
    p.enterLabel = ORBIS_BUTTON_LABEL_DEFAULT;
    p.inputMethod = ORBIS__DEFAULT;
    p.filter = NULL;
    p.option = 0;
    p.maxTextLength = (uint32_t)max_len_;
    p.inputTextBuffer = (wchar_t *)text_;
    p.posx = 960.0f;
    p.posy = 540.0f;
    p.horizontalAlignment = ORBIS_H_CENTER;
    p.verticalAlignment = ORBIS_V_CENTER;
    p.placeholder = (const wchar_t *)placeholder_;
    p.title = (const wchar_t *)title_;
    return sceImeDialogInit(&p, NULL);
}

bool LauncherIme::open(const char *title, const char *placeholder, const char *initial,
                       int max_len, int user_id) {
    if (running_) return true;
    if (!ensure_ready(user_id)) return false;
    if (max_len < 1) max_len = 16;
    if (max_len > MAX_TEXT) max_len = MAX_TEXT;
    max_len_ = max_len;

    memset(text_, 0, sizeof(text_));
    ascii_to_utf16(initial, text_, (size_t)max_len + 1);
    ascii_to_utf16(title ? title : "Enter text", title_, sizeof(title_) / sizeof(title_[0]));
    ascii_to_utf16(placeholder ? placeholder : "", placeholder_,
                   sizeof(placeholder_) / sizeof(placeholder_[0]));
    accepted_ = false;
    result_[0] = 0;
    none_runs_ = 0;

    if (opened_ == 0) {
        int32_t rc = raw_init();
        logf("launcher ime: panel 1 -> sceImeDialogInit 0x%08x", (unsigned)rc);
        if (rc == 0) {
            opened_++;
            running_ = true;
            return true;
        }
    }
    for (int attempt = 0; attempt < 4; attempt++) {
        if (attempt == 1) {
            sceImeDialogForceClose();
            int32_t t = sceImeDialogTerm();
            logf("launcher ime: ForceClose+Term -> 0x%08x", (unsigned)t);
        } else if (attempt == 2) {
            int32_t t = sceImeDialogTerm();
            logf("launcher ime: second Term -> 0x%08x", (unsigned)t);
        } else if (attempt == 3) {
            int32_t u = sceSysmoduleUnloadModule(ORBIS_SYSMODULE_IME_DIALOG);
            int32_t l = sceSysmoduleLoadModule(ORBIS_SYSMODULE_IME_DIALOG);
            logf("launcher ime: unload+load IME_DIALOG -> 0x%08x / 0x%08x",
                 (unsigned)u, (unsigned)l);
        }
        int32_t rc = raw_init();
        logf("launcher ime: panel %d attempt %d -> sceImeDialogInit 0x%08x",
             opened_ + 1, attempt, (unsigned)rc);
        if (rc == 0) {
            opened_++;
            running_ = true;
            return true;
        }
    }
    logf("launcher ime: could not raise panel");
    return false;
}

bool LauncherIme::tick() {
    if (!running_) return false;
    OrbisDialogStatus st = sceImeDialogGetStatus();
    if (st == ORBIS_DIALOG_STATUS_RUNNING) {
        none_runs_ = 0;
        return false;
    }
    if (st != ORBIS_DIALOG_STATUS_STOPPED) {
        if (++none_runs_ < 180) return false;
        logf("launcher ime: status %d for %d polls; forcing close", (int)st, none_runs_);
        sceImeDialogForceClose();
        int32_t term = sceImeDialogTerm();
        logf("launcher ime: timeout ForceClose+Term -> 0x%08x", (unsigned)term);
        none_runs_ = 0;
        if (term == 0) {
            running_ = false;
            accepted_ = false;
            result_[0] = 0;
            return true;
        }
        // Keep the modal state: the system dialog may still be intercepting
        // pad input, so do not report closed until Term succeeds.
        return false;
    }
    none_runs_ = 0;
    OrbisDialogResult res;
    memset(&res, 0, sizeof(res));
    int32_t rc = sceImeDialogGetResult(&res);
    bool ok = (rc == 0 && res.endstatus == ORBIS_DIALOG_OK);
    if (ok)
        utf16_to_utf8(text_, MAX_TEXT + 1, result_, sizeof(result_));
    else
        result_[0] = 0;
    int32_t term = sceImeDialogTerm();
    logf("launcher ime: result rc=0x%08x endstatus=%d ok=%d term=0x%08x len=%u",
         (unsigned)rc, (int)res.endstatus, ok ? 1 : 0, (unsigned)term,
         (unsigned)strlen(result_));
    running_ = false;
    accepted_ = ok;
    return true;
}

void LauncherIme::close() {
    if (!running_) return;
    sceImeDialogForceClose();
    sceImeDialogTerm();
    running_ = false;
    accepted_ = false;
    result_[0] = 0;
}
