#pragma once

#include <cstddef>
#include <cstdint>

// Modal PS4 system IME dialog for launcher text entry (same system keyboard the
// game uses via the SDL3 shim). Create one instance and call open(), then
// tick() once per rendered frame while active() is true.
class LauncherIme {
public:
    LauncherIme();
    bool open(const char *title, const char *placeholder, const char *initial,
              int max_len, int user_id);
    bool active() const { return running_; }
    // Returns true on the frame the dialog finishes; check accepted()/result().
    bool tick();
    bool accepted() const { return accepted_; }
    const char *result() const { return result_; }
    void close();

private:
    enum { MAX_TEXT = 64 };
    bool ensure_ready(int user_id);
    int32_t raw_init();

    alignas(8) uint16_t text_[MAX_TEXT + 1];
    alignas(8) uint16_t title_[128];
    alignas(8) uint16_t placeholder_[128];
    char result_[MAX_TEXT * 4 + 1];
    bool ready_;
    bool running_;
    bool accepted_;
    int32_t user_id_;
    int max_len_;
    int opened_;
    int none_runs_;
};
