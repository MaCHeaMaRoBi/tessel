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
        "SurfaceData.getPrimarySurfaceData(image);",
        "new SunGraphics2D(",
        "sun.java2d.SunGraphics2D",
        "sun.java2d.SurfaceData",
    ],
    "java/org/tessel/compat/LegacyLaunch.java": [
        "public final class LegacyLaunch",
        "net.minecraft.client.Minecraft",
        "net.minecraft.client.MinecraftApplet",
        "setGameDirectory(gameDir);",
        "applet.setStub(new Stub(username, session));",
        "invoke(applet, \"init\");",
        "invoke(applet, \"start\");",
        "invoke(applet, \"a\");",
        "field.getType() == Thread.class",
        "new URL(\"http://www.minecraft.net/game/\")",
        "private static final class TesselCanvas extends Canvas",
        "public boolean isDisplayable()",
        "replaceCanvas(applet, minecraft, width, height);",
    ],
    "java/sun/font/PlatformFontInfo.java": [
        "package sun.font;",
        "final class PlatformFontInfo",
        "static FontManager createFontManager()",
        "System.load(\"/data/tessel/jre/25/lib/libfreetype.so\");",
        "return new OrbisFontManager();",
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
        "static void put_be32(",
        "static void put_be64(",
        "put_be32(p + 0, (uint32_t)key);",
        "put_be32(p + 5, (uint32_t)ch);",
        "put_be64(p + 9, (uint64_t)e->nanos);",
        "put_be32(p + 2, (uint32_t)e->dx);",
        "put_be32(p + 6, (uint32_t)e->dy);",
        "put_be32(p + 10, (uint32_t)e->wheel);",
        "put_be64(p + 14, (uint64_t)e->nanos);",
        "g_lctrl_hold_polls",
        "g_batch_lctrl_down && g_batch_a && g_batch_c",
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
        "keep the PRX",
        "resident until process exit",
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
        "mc_version_is_pre_1_6_release",
        "map_to_resources",
    ]:
        assert needle in version, f"mc_version.cpp missing {needle!r}"

    launch = (ROOT / "src" / "mc_launch.cpp").read_text(encoding="utf-8")
    for needle in [
        "mc_lwjgl2_unseal_classpath",
        "lwjgl2-unsealed",
        "Manifest-Version: 1.0",
        "mc_launch_spec_lwjgl2",
        '"/tessel-lwjgl2-compat.jar"',
        'out->main_class = "org.tessel.compat.LegacyLaunch";',
        "mc_version_is_pre_1_6_release(version_id)",
        '"-Djava.awt.headless=false"',
        '"-Dorbis.awt.toolkit=org.tessel.compat.TesselToolkit"',
        '"-Dorbis.awt.graphicsenv=org.tessel.compat.TesselGraphicsEnvironment"',
        '"--add-opens=java.base/java.nio=ALL-UNNAMED"',
        '"--add-exports=java.desktop/sun.java2d=ALL-UNNAMED"',
        '"--patch-module=java.desktop=/data/tessel/jdkpatch/desktop"',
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
        "char *buf = (char *)malloc(kBufSize)",
        "mc_install_profile_resources_prepare",
    ]:
        assert needle in install, f"mc_install.cpp missing {needle!r}"
    # The install worker runs on a small PS4 thread stack; a 64 KiB local
    # copy buffer in virtual_copy_asset overflowed it on the 1.6.4 install.
    assert "char buf[64 * 1024]" not in install, (
        "mc_install.cpp must not put a 64 KiB buffer on the worker stack")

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
    java = shutil.which("java")
    jar = ROOT / ".work" / "lwjgl2" / "lwjgl-2.9.4-nightly-20150209.jar"
    if not javac or not java or not jar.is_file():
        print("lwjgl2_compat_test: host LWJGL 2 jar/javac/java unavailable, skipped compile probe")
        return
    with tempfile.TemporaryDirectory() as td:
        sources = []
        for base in [ROOT / "java" / "org" / "lwjgl", ROOT / "java" / "org" / "tessel"]:
            for p in base.rglob("*.java"):
                sources.append(str(p))
        r = subprocess.run(
            [javac, "--add-exports", "java.desktop/sun.java2d=ALL-UNNAMED",
             "-cp", str(jar), "-d", td] + sorted(sources),
            capture_output=True, text=True, timeout=60,
        )
        assert r.returncode == 0, r.stdout + r.stderr
        smoke = Path(td) / "TgeSmoke.java"
        smoke.write_text(
            "import java.awt.Graphics2D;\n"
            "import java.awt.image.BufferedImage;\n"
            "import org.tessel.compat.TesselGraphicsEnvironment;\n"
            "public final class TgeSmoke {\n"
            "  public static void main(String[] a) {\n"
            "    BufferedImage src = new BufferedImage(4, 4, BufferedImage.TYPE_INT_ARGB);\n"
            "    src.setRGB(0, 0, 0xffff0000);\n"
            "    BufferedImage dst = new BufferedImage(64, 64, BufferedImage.TYPE_INT_ARGB);\n"
            "    Graphics2D g = new TesselGraphicsEnvironment().createGraphics(dst);\n"
            "    g.drawImage(src, 0, 0, 64, 64, 0, 0, 4, 4, null);\n"
            "    g.dispose();\n"
            "    if (dst.getRGB(10, 10) != 0xffff0000) throw new RuntimeException(\"bad pixel\");\n"
            "  }\n"
            "}\n",
            encoding="utf-8")
        r = subprocess.run(
            [javac, "-cp", td, "-d", td, str(smoke)],
            capture_output=True, text=True, timeout=60,
        )
        assert r.returncode == 0, r.stdout + r.stderr
        r = subprocess.run(
            [java, "--add-exports", "java.desktop/sun.java2d=ALL-UNNAMED",
             "-cp", td + os.pathsep + str(jar), "TgeSmoke"],
            capture_output=True, text=True, timeout=60,
        )
        assert r.returncode == 0, r.stdout + r.stderr

        # Synthetic pre-1.6 client classes verify LegacyLaunch reflection,
        # Applet stub parameters, explicit a() thread start, join/cleanup.
        fake_src = Path(td) / "fakesrc"
        pkg = fake_src / "net" / "minecraft" / "client"
        pkg.mkdir(parents=True)
        (pkg / "Minecraft.java").write_text(
            "package net.minecraft.client;\n"
            "import java.awt.Canvas;\n"
            "import java.io.File;\n"
            "public class Minecraft implements Runnable {\n"
            "  private static File gameDir;\n"
            "  public Canvas m;\n"
            "  public static File gameDirectory() { return gameDir; }\n"
            "  public void run() {\n"
            "    System.out.println(\"FAKE_RUN \" + (gameDir == null ? \"null\" : gameDir.getPath()));\n"
            "  }\n"
            "  public String canvasState() {\n"
            "    return (m != null) + \" \" + (m != null && m.isDisplayable()) + \" \" +\n"
            "        (m == null ? 0 : m.getWidth()) + \"x\" + (m == null ? 0 : m.getHeight());\n"
            "  }\n"
            "}\n",
            encoding="utf-8")
        (pkg / "MinecraftApplet.java").write_text(
            "package net.minecraft.client;\n"
            "import java.applet.Applet;\n"
            "import java.awt.Canvas;\n"
            "public class MinecraftApplet extends Applet {\n"
            "  private Canvas a;\n"
            "  private Minecraft b;\n"
            "  private Thread c;\n"
            "  public void init() {\n"
            "    a = new Canvas();\n"
            "    b = new Minecraft();\n"
            "    b.m = a;\n"
            "    System.out.println(\"FAKE_INIT \" + getParameter(\"username\") + \" \" +\n"
            "        getParameter(\"sessionid\") + \" \" +\n"
            "        Minecraft.gameDirectory().getPath() + \" \" + getWidth() + \"x\" + getHeight());\n"
            "  }\n"
            "  public void start() { System.out.println(\"FAKE_START\"); }\n"
            "  public void a() {\n"
            "    System.out.println(\"FAKE_A\");\n"
            "    System.out.println(\"FAKE_CANVAS \" + b.canvasState() + \" \" +\n"
            "        (a == b.m) + \" \" + a.isDisplayable());\n"
            "    c = new Thread(new Runnable() { public void run() {\n"
            "      try { Thread.sleep(30); } catch (Exception e) {}\n"
            "      System.out.println(\"FAKE_THREAD_DONE\");\n"
            "    } });\n"
            "    c.start();\n"
            "  }\n"
            "  public void stop() { System.out.println(\"FAKE_STOP\"); }\n"
            "  public void destroy() { System.out.println(\"FAKE_DESTROY\"); }\n"
            "}\n",
            encoding="utf-8")
        r = subprocess.run(
            [javac, "-d", td, str(pkg / "Minecraft.java"),
             str(pkg / "MinecraftApplet.java")],
            capture_output=True, text=True, timeout=60,
        )
        assert r.returncode == 0, r.stdout + r.stderr
        fake_game = str(Path(td) / "game")
        r = subprocess.run(
            [java, "-cp", td, "org.tessel.compat.LegacyLaunch", "TestUser",
             "-TestSession", "--gameDir", fake_game, "--width", "1280",
             "--height", "720"],
            capture_output=True, text=True, timeout=60,
        )
        out = r.stdout + r.stderr
        assert r.returncode == 0, out
        assert "FAKE_INIT TestUser -TestSession " + fake_game + " 1280x720" in out, out
        assert "FAKE_START" in out and "FAKE_A" in out, out
        assert "FAKE_CANVAS true true 1280x720 true true" in out, out
        assert "FAKE_THREAD_DONE" in out and "FAKE_STOP" in out and "FAKE_DESTROY" in out, out


def main():
    check_sources()
    check_launcher_wiring()
    check_staged_assets()
    optional_host_compile()
    print("lwjgl2_compat_test OK")


if __name__ == "__main__":
    main()
