#pragma once

#include <cstddef>

// Pure (no Orbis/Sce) helpers for the Microsoft -> Xbox -> Minecraft sign-in
// chain. Kept separate so they can be unit-tested on the host.

struct AuthDeviceCode {
    char device_code[2048];
    char user_code[32];
    char verify_uri[192];
    int interval;    // seconds between token polls
    int expires_in;  // seconds until the device code expires
};

// Reads `client_id=...` from settings.cfg text.
bool cfg_get_client_id(const char *cfg, char *out, size_t sz);

// Appends `[&]key=urlencoded(val)` to buf (buf must be NUL-terminated).
void form_add(char *buf, size_t sz, const char *key, const char *val);

bool dc_parse(const char *json, AuthDeviceCode *out);
bool oauth_token_parse(const char *json, char *access, size_t asz,
                       char *refresh, size_t rsz, int *expires_in);
// Sets code to the OAuth "error" field (e.g. authorization_pending), or "".
bool oauth_error_parse(const char *json, char *code, size_t csz);

// All three return malloc'd JSON or NULL.
char *xbl_request_body(const char *ms_access_token);
char *xsts_request_body(const char *xbl_token);
char *mc_login_body(const char *uhs, const char *xsts_token);

// Parses an Xbox/XSTS response: Token, DisplayClaims.xui[0].uhs, and XErr.
bool jwt_response_parse(const char *json, char *token, size_t tsz,
                        char *uhs, size_t usz, long long *xerr);

bool mc_token_parse(const char *json, char *access, size_t sz);
bool mc_owns_game(const char *json);
bool mc_profile_parse(const char *json, char *name, size_t nsz,
                      char *id, size_t isz);

// Local offline player names: 1-16 ASCII letters, digits or underscores.
bool offline_name_valid(const char *name);
