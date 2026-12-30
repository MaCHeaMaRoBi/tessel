#!/usr/bin/env bash
# Build and profile the real host launcher UI code, then render a flamegraph.
#
# Usage:
#   tools/profile_launcher.sh [OUTPUT_DIR]
#
# Environment:
#   TESSEL_PROFILE_SECONDS  workload duration (default 3)
#   TESSEL_PROFILE_FONT     font path (default assets/font.ttf)
#
# Outputs in OUTPUT_DIR (default build/profile):
#   launcher_profile.er   gprofng experiment
#   calltree.txt          gprofng text call tree
#   flamegraph.svg        self-contained SVG flamegraph
set -euo pipefail

cd "$(dirname "$0")/.."

out_dir="${1:-build/profile}"
font="${TESSEL_PROFILE_FONT:-assets/font.ttf}"
seconds="${TESSEL_PROFILE_SECONDS:-3}"

if ! command -v gprofng >/dev/null 2>&1; then
    echo "profile_launcher: gprofng not found (install binutils/gprofng)" >&2
    exit 1
fi
if ! command -v clang >/dev/null 2>&1 || ! command -v clang++ >/dev/null 2>&1; then
    echo "profile_launcher: clang/clang++ not found" >&2
    exit 1
fi
if ! command -v pkg-config >/dev/null 2>&1 || ! pkg-config --exists freetype2; then
    echo "profile_launcher: pkg-config freetype2 not found" >&2
    exit 1
fi
if [ ! -f "$font" ]; then
    echo "profile_launcher: font not found: $font (set TESSEL_PROFILE_FONT)" >&2
    exit 1
fi

mkdir -p build "$out_dir"
version="$(sed -n 's/^VERSION[[:space:]]*:=[[:space:]]*//p' Makefile | head -n1)"
ft_cflags="$(pkg-config --cflags freetype2)"
ft_libs="$(pkg-config --libs freetype2)"

# cJSON is C; compile separately to avoid C-as-C++ diagnostics.
clang -std=c11 -O2 -g -Wall -Wextra -Ithird_party \
    -c third_party/cJSON.c -o build/profile_cJSON.o

clang++ -std=c++17 -O2 -g -fno-omit-frame-pointer \
    -DLAUNCHER_HOST_PREVIEW -DTESSEL_VERSION=\"$version\" \
    -Isrc -Ithird_party $ft_cflags \
    -o build/launcher_profile tools/profile_launcher.cpp \
    src/controls.cpp src/whats_new.cpp src/diagnostics.cpp src/qr_code.cpp \
    src/screenshots.cpp src/sodium_iris.cpp src/mc_version.cpp \
    src/http_policy.cpp src/sha1.cpp src/profiles.cpp src/profile_perms.cpp \
    src/fabric_codec.cpp src/async_job.cpp src/modrinth_codec.cpp \
    build/profile_cJSON.o $ft_libs -pthread

rm -rf "$out_dir/launcher_profile.er"
gprofng collect app -O "$out_dir/launcher_profile.er" \
    build/launcher_profile --seconds "$seconds" --font "$font" \
    > "$out_dir/workload.log" 2>&1
cat "$out_dir/workload.log"

gprofng display text -calltree "$out_dir/launcher_profile.er" \
    > "$out_dir/calltree.txt"

python3 tools/flamegraph.py \
    --gprofng-calltree "$out_dir/calltree.txt" \
    --output "$out_dir/flamegraph.svg" \
    --title "Tessel launcher host flamegraph (${seconds}s workload)"
