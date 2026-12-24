#!/usr/bin/env python3
"""Host self-check for Round 8 LWJGL 2 compatibility/platform sources.

Verifies the owned Java platform overrides, JNI bridge source contracts,
native-set asset mappings, and staged package assets. Does not require the
external official LWJGL 2 jars or a PS4.
"""
import os
import shutil
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

JAVA_FILES = {
    "java/org/lwjgl/opengl/TesselBridge.java": [
        "package org.lwjgl.opengl;",
        "native boolean init();",
        "native boolean createWindow(",
        "native void swapBuffers();",
        "native long getProcAddress(String name);",
        "native void getKeyboardState(byte[] state);",
        "native int getKeyboardEvents(byte[] out, int maxBytes);",
        "native void getMouseState(",
        "native int getMouseEvents(byte[] out, int maxBytes);",
        "native String getClipboard();",
        "native void setClipboard(String text);",
        "native void startTextInput();",
        "native void stopTextInput();",
    ],
    "java/org/lwjgl/opengl/LinuxDisplay.java": [
        "implements DisplayImplementation",
        "TesselBridge.createWindow(",
        "TesselBridge.getKeyboardState(",
        "TesselBridge.getKeyboardEvents(",
        "TesselBridge.getMouseState(",
        "TesselBridge.getMouseEvents(",
        "TesselBridge.pumpEvents();",
        "TesselBridge.setGrabbed(",
    ],
    "java/org/lwjgl/opengl/LinuxContextImplementation.java": [
        "implements ContextImplementation",
        "TesselBridge.createContext()",
        "TesselBridge.swapBuffers();",
        "TesselBridge.makeCurrent(",
        "TesselBridge.destroyContext();",
        "TesselBridge.setSwapInterval(",
    ],
    "java/org/lwjgl/opengl/TesselPeerInfo.java": [
        "extends PeerInfo",
        "super(ByteBuffer.allocateDirect(4));",
    ],
    "java/org/lwjgl/LinuxSysImplementation.java": [
        "implements SysImplementation",
        "return 19;",
        "return 8;",
        "TesselBridge.getClipboard()",
    ],
    "java/org/tessel/compat/TesselToolkit.java": [
        "extends Toolkit",
        "public final class TesselToolkit",
        "new TesselClipboard(\"system\")",
        "public Clipboard getSystemClipboard()",
        "return clipboard;",
        "protected EventQueue getSystemEventQueueImpl()",
        "getMenuShortcutKeyMask()",
    ],
    "java/org/tessel/compat/TesselClipboard.java": [
        "extends Clipboard",
        "TesselBridge.setClipboard(text);",
        "TesselBridge.getClipboard();",
        "new StringSelection(text);",
        "fallbackText",
    ],
    "java/org/tessel/compat/TesselGraphicsEnvironment.java": [
        "extends GraphicsEnvironment",
        "private static final GraphicsDevice[] NO_DEVICES = new GraphicsDevice[0];",
        "throw new HeadlessException();",
        "return image.createGraphics();",
    ],
}

NATIVE_CONTRACTS = {
    "native/src/lwjgl2_shim.c": [
        "#define SDL3_PATH \"/data/tessel/natives/libSDL3.so\"",
        "Java_org_lwjgl_opengl_TesselBridge_init",
        "Java_org_lwjgl_opengl_TesselBridge_getProcAddress",
        "Java_org_lwjgl_opengl_TesselBridge_getClipboard",
        "Java_org_lwjgl_opengl_TesselBridge_setClipboard",
        "if (key < 0 || key > 255) return;",
        "kq_push(0, 1,",
        "SDL_GL_GetProcAddress",
        "SDL_SetClipboardText",
        "SDL_StartTextInput",
        "void *extgl_GetProcAddress",
        "bool extgl_Open",
        "void extgl_Close",
        "tessel_diag_verbose_enabled",
    ],
    "native/src/lwjgl2_al.c": [
        "Java_org_lwjgl_openal_AL_nCreate",
        "Java_org_lwjgl_openal_AL_nCreateDefault",
        "Java_org_lwjgl_openal_AL_nDestroy",
        "Java_org_lwjgl_openal_AL_resetNativeStubs",
        "extal_NativeGetFunctionPointer",
        "sceKernelLoadStartModule",
        "sceKernelDlsym",
        "orbis_run_initializers",
    ],
}


def check_sources():
    for rel, needles in JAVA_FILES.items():
        path = ROOT / rel
        assert path.is_file(), f"missing {rel}"
        text = path.read_text(encoding="utf-8")
        for needle in needles:
            assert needle in text, f"{rel} missing {needle!r}"
    for rel, needles in NATIVE_CONTRACTS.items():
        path = ROOT / rel
        assert path.is_file(), f"missing {rel}"
        text = path.read_text(encoding="utf-8")
        for needle in needles:
            assert needle in text, f"{rel} missing {needle!r}"
    # No X11/GLX native linkage in the owned bridge sources.
    for rel in NATIVE_CONTRACTS:
        text = (ROOT / rel).read_text(encoding="utf-8")
        for forbidden in ["XOpenDisplay", "glXCreateContext", "libX11", "libGL.so"]:
            assert forbidden not in text, f"{rel} should not use {forbidden}"


def check_launcher_wiring():
    sync = (ROOT / "src" / "natives_sync.cpp").read_text(encoding="utf-8")
    for needle in [
        "static const NativeFileMap LWJGL2_FILES[]",
        '{"liblwjgl2.so", "liblwjgl64.so", true}',
        '{"liblwjgl2.so", "liblwjgl.so", false}',
        '{"tessel-lwjgl2-compat.jar", "tessel-lwjgl2-compat.jar", true}',
        '{"libopenal.so", "libopenal.so", false}',
        '{"libjnidispatch.so", "libjnidispatch.so", false}',
        "MC_NATIVE_LWJGL2",
    ]:
        assert needle in sync, f"natives_sync.cpp missing {needle!r}"

    version = (ROOT / "src" / "mc_version.cpp").read_text(encoding="utf-8")
    for needle in [
        'case MC_NATIVE_LWJGL2: return "lwjgl2-2.9.x";',
        'case MC_NATIVE_LWJGL2: return "LWJGL 2.9.x";',
        'case MC_NATIVE_LWJGL2: suffix = "-lwjgl/2.9.x"; break;',
        "lwjgl2_release_id_supported",
        "version_launch_metadata_parse",
        "version_asset_index_virtual",
        "asset_index_virtual_entries_parse",
    ]:
        assert needle in version, f"mc_version.cpp missing {needle!r}"

    launch = (ROOT / "src" / "mc_launch.cpp").read_text(encoding="utf-8")
    for needle in [
        "mc_lwjgl2_unseal_classpath",
        "lwjgl2-unsealed",
        "Manifest-Version: 1.0",
        "mc_launch_spec_lwjgl2",
        '"/tessel-lwjgl2-compat.jar"',
        '"-Djava.awt.headless=false"',
        '"-Dorbis.awt.toolkit=org.tessel.compat.TesselToolkit"',
        '"-Dorbis.awt.graphicsenv=org.tessel.compat.TesselGraphicsEnvironment"',
        '"--add-opens=java.base/java.nio=ALL-UNNAMED"',
        '${auth_session}',
        '${user_properties}',
        '${user_type}',
        '${game_assets}',
        '${assets_root}',
    ]:
        # ${...} is inside the C++ implementation as plain string comparisons.
        cneedle = needle.replace("${", "\\\"${") if needle.startswith("${") else needle
        if needle.startswith("${"):
            name = needle[2:-1]
            assert f'"{name}"' in launch, f"mc_launch.cpp missing placeholder {name}"
        else:
            assert cneedle in launch, f"mc_launch.cpp missing {cneedle!r}"

    install = (ROOT / "src" / "mc_install.cpp").read_text(encoding="utf-8")
    for needle in [
        "mc_install_virtual_assets_materialize",
        "mc_install_virtual_assets_verify",
        "assets/virtual/%s",
        "INST_VIRTUAL",
    ]:
        assert needle in install, f"mc_install.cpp missing {needle!r}"

    main_cpp = (ROOT / "src" / "main.cpp").read_text(encoding="utf-8")
    assert "mc_lwjgl2_unseal_classpath(" in main_cpp
    assert "lwjgl2 unsealed classpath copy ready" in main_cpp

    makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
    for needle in ["liblwjgl2.so", "tessel-lwjgl2-compat.jar",
                   "tests/lwjgl2_compat_test.py"]:
        assert needle in makefile, f"Makefile missing {needle!r}"


def check_staged_assets():
    # Staged PRX/jar outputs are gitignored for package builds; when present
    # locally they must be nonempty regular files.
    for name in ["liblwjgl2.so", "tessel-lwjgl2-compat.jar"]:
        path = ROOT / "assets" / name
        if path.exists():
            assert path.is_file(), f"staged asset not a regular file: assets/{name}"
            assert path.stat().st_size > 0, f"empty staged asset assets/{name}"
    # Official Mojang LWJGL 2 jars must never be bundled in the repo.
    if (ROOT / "assets").is_dir():
        for path in (ROOT / "assets").iterdir():
            if path.is_file():
                name = path.name.lower()
                assert not (name.startswith("lwjgl-2.") or
                            name.startswith("lwjgl_util-2.")), (
                    f"official LWJGL 2 jar must not be bundled: {path}")


def optional_host_compile():
    javac = shutil.which("javac")
    jar = ROOT / ".work" / "lwjgl2" / "lwjgl-2.9.4-nightly-20150209.jar"
    if not javac or not jar.is_file():
        print("lwjgl2_compat_test: host LWJGL 2 jar/javac unavailable, skipped compile probe")
        return
    with tempfile.TemporaryDirectory() as td:
        sources = []
        for base in [ROOT / "java" / "org" / "lwjgl", ROOT / "java" / "org" / "tessel"]:
            for p in base.rglob("*.java"):
                sources.append(str(p))
        r = subprocess.run(
            [javac, "-source", "8", "-target", "8", "-Xlint:-options",
             "-cp", str(jar), "-d", td] + sorted(sources),
            capture_output=True, text=True, timeout=60,
        )
        assert r.returncode == 0, r.stdout + r.stderr


def main():
    check_sources()
    check_launcher_wiring()
    check_staged_assets()
    optional_host_compile()
    print("lwjgl2_compat_test OK")


if __name__ == "__main__":
    main()
