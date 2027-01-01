#!/usr/bin/env python3
"""Source-level wiring/security checks for the Round 9 Modrinth browser."""
from pathlib import Path

root = Path(__file__).resolve().parent.parent


def read(rel):
    return (root / rel).read_text()


def between(text, start, end):
    i = text.index(start)
    j = text.index(end, i)
    return text[i:j]


def main():
    policy = read("src/http_policy.cpp")
    hdr = read("src/http_policy.h")
    http_cpp = read("src/http.cpp")

    # Separate Modrinth allowlist: exact API/CDN hosts over HTTPS port 443.
    assert "TESSEL_MODRINTH_API_HOST" in hdr
    assert "TESSEL_MODRINTH_CDN_HOST" in hdr
    assert '"api.modrinth.com"' in hdr
    assert '"cdn.modrinth.com"' in hdr
    assert "TESSEL_MODRINTH_API_HOST" in policy
    assert "TESSEL_MODRINTH_CDN_HOST" in policy
    api_fn = between(policy, "bool http_url_modrinth_api_allowed",
                     "bool http_url_modrinth_download_allowed")
    cdn_fn = between(policy, "bool http_url_modrinth_download_allowed",
                     "bool http_user_agent_build")
    assert "http_modrinth_api_host_allowed" in api_fn
    assert "/v2/" in api_fn
    assert "http_modrinth_cdn_host_allowed" in cdn_fn
    assert "/data/" in cdn_fn
    # Existing download/Fabric allowlists must not include Modrinth.
    fabric_fn = between(policy, "bool http_fabric_host_allowed",
                        "bool http_download_host_allowed")
    assert "modrinth" not in fabric_fn.lower()
    dl_fn = between(policy, "bool http_download_host_allowed",
                    "static bool url_allowed_for")
    assert "modrinth" not in dl_fn.lower()

    # Descriptive User-Agent and scoped HTTP helpers.
    assert "http_user_agent_build(TESSEL_VERSION" in http_cpp
    assert "MaCHeaMaRoBi/tessel/" in policy
    assert "http_modrinth_request(" in http_cpp
    assert "http_modrinth_get(" in http_cpp
    assert "http_url_modrinth_api_allowed(url)" in http_cpp
    assert "http_url_modrinth_download_allowed(url)" in http_cpp
    assert "capture_modrinth_headers" in http_cpp
    assert "X-Ratelimit-Reset" in http_cpp
    assert "Retry-After" in http_cpp
    assert "sceHttpSetAutoRedirect" in http_cpp and "redirect(tpl, 0)" in http_cpp

    mod = read("src/modrinth.cpp")
    assert "http_modrinth_request(" in mod
    assert "http_modrinth_get(" in mod
    assert "http_modrinth_request" in mod and "http_modrinth_get" in mod
    # Must not use unscoped HTTP helpers or send auth/account headers.
    assert "http_request(" not in mod
    assert "http_get(" not in mod
    assert "Authorization" not in mod
    assert "account.json" not in mod
    assert "client_id" not in mod
    assert "AsyncJob" in mod
    assert "modrinth_api_get(" in mod and "modrinth_file_verify(" in mod
    assert "modrinth_resolve_dependencies(" in mod
    assert "sleep_seconds(" in mod and "job.sleep_ms" in mod
    assert "tessel HTTP" not in mod

    # UI entry, filters, IME search and two-step remove/install.
    ui = read("src/launcher_ui.h")
    assert "P_MODRINTH" in ui
    assert '{"Browse Modrinth", A_OPEN_MODRINTH}' in ui
    assert "modrinth_type_label" in ui
    assert "Search (PS4 keyboard)" in ui
    assert "draw_modrinth" in ui
    main = read("src/main.cpp")
    assert "ime.open(" in main and "IME_MODRINTH_SEARCH" in main
    assert '"Search Modrinth"' in main
    assert "modrinth_refresh_begin(" in main
    assert "modrinth_search_begin(" in main
    assert "modrinth_versions_begin(" in main
    assert "modrinth_install_begin(" in main
    assert "modrinth_remove_begin(" in main
    assert "modrinth_cancel()" in main
    stop = between(main, "static void stop_all_background_jobs",
                   "static int crash_collect_literals")
    assert "modrinth_stop();" in stop
    assert "modrinth_busy()" in main
    assert "Press Cross again to remove" in main
    assert "Press Cross again to install" in main

    # Only the worker/host-testable helpers implement network/hash/file work.
    manifest = read("src/modrinth_manifest.cpp")
    assert "SHA-512 digest mismatch" in manifest
    assert "SHA-1 digest mismatch" in manifest
    assert "sha512_hex_equal" in manifest
    assert "sha1_hex_equal" in manifest
    assert "Refusing to remove" in manifest
    assert "S_ISREG" in manifest
    assert "tessel_open_atomic_temp" in manifest
    assert "rename(tmp, path)" in manifest
    assert "MODRINTH_MANIFEST_NAME" in read("src/modrinth_manifest.h")

    makefile = read("Makefile")
    for obj in ("sha512.o", "modrinth_codec.o", "modrinth_manifest.o",
                "modrinth.o"):
        assert obj in makefile
    for test in ("test_sha512", "test_modrinth_codec",
                 "test_modrinth_manifest", "test_modrinth_install"):
        assert test in makefile
    assert "tests/modrinth_install_test.cpp" in makefile
    assert "user_file" in read("src/modrinth_manifest.h")
    assert "adopt_user_file" in mod
    assert "Please remove or rename it first." in mod
    assert "find_other_mod_version_file" in mod
    assert "MODRINTH_PHASE_CONFIRM_REPLACE" in read("src/modrinth.h")
    assert "modrinth_confirm_replace_begin" in mod
    assert "ask_replace_tessel_file" in mod
    assert "Kept existing" in mod
    print("modrinth_source_test: ok")


if __name__ == "__main__":
    main()
