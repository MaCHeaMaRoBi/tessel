# tessel - native PS4 Minecraft Java launcher. Build: make
# Requires OO_PS4_TOOLCHAIN pointing at the OpenOrbis v0.5.4 tree.

TITLE      := TESSEL
VERSION    := 1.29
TITLE_ID   := TESS00001
CONTENT_ID := IV0000-TESS00001_00-TESSEL0000000000

TOOLCHAIN  := $(OO_PS4_TOOLCHAIN)
COMMONDIR  := $(TOOLCHAIN)/samples/_common
PROJDIR    := $(shell basename $(CURDIR))
INTDIR     := build

LIBS       := -lc -lkernel -lc++ -lSceVideoOut -lSceSysmodule -lSceFreeType -lScePad -lSceUserService \
              -lSceNet -lSceNetCtl -lSceSsl -lSceHttp -lSceSystemService \
              -lSceImeDialog -lSceIme -lSceCommonDialog
EXTRAFLAGS := -DGRAPHICS_USES_FONT -DTESSEL_VERSION=\"$(VERSION)\" -I$(COMMONDIR) -I$(INTDIR) -Ithird_party

CC         := clang
LD         := ld.lld
CDIR       := linux

# PkgTool.Core is a self-contained .NET app and aborts without ICU otherwise.
export DOTNET_SYSTEM_GLOBALIZATION_INVARIANT := 1

# PkgTool.Core also links against OpenSSL 1.1, which Arch/CachyOS no longer ships.
# Drop-in from the Arch archive lives in ~/ps4/ssl11 (see README).
LD_LIBRARY_PATH := $(HOME)/ps4/ssl11/usr/lib$(if $(LD_LIBRARY_PATH),:$(LD_LIBRARY_PATH))
export LD_LIBRARY_PATH

CFLAGS     := --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -O2 -c $(EXTRAFLAGS) \
              -MMD -MP -isysroot $(TOOLCHAIN) -isystem $(TOOLCHAIN)/include
CXXFLAGS   := $(CFLAGS) -isystem $(TOOLCHAIN)/include/c++/v1
HOST_CXXFLAGS := -std=c++17 -Wall -Wextra -DTESSEL_VERSION=\"$(VERSION)\"
LDFLAGS    := -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x --eh-frame-hdr \
              -L$(TOOLCHAIN)/lib $(LIBS) $(TOOLCHAIN)/lib/crt1.o

JNI_INC    := /usr/lib/jvm/java-25-openjdk/include

# Build-target check for the shipped LWJGL 2 compatibility jar. The official
# LWJGL 2 API jar is a Mojang runtime library and is never bundled here; pass
# LWJGL2_API_JAR=/path/to/lwjgl-2.9.4-nightly-20150209.jar if not already in
# the local scratch tree.
LWJGL2_API_JAR ?= $(firstword $(wildcard \
    .work/opencode/legacy_audit/libs/1.12.2/org/lwjgl/lwjgl/lwjgl/2.9.4-nightly-20150209/lwjgl-2.9.4-nightly-20150209.jar \
    .work/opencode/lwjgl2_112/lwjgl-2.9.4-nightly-20150209.jar))
LWJGL2_COMPAT_SOURCES := \
    java/org/lwjgl/LinuxSysImplementation.java \
    java/org/lwjgl/opengl/LinuxContextImplementation.java \
    java/org/lwjgl/opengl/LinuxDisplay.java \
    java/org/lwjgl/opengl/TesselBridge.java \
    java/org/lwjgl/opengl/TesselPeerInfo.java \
    java/org/tessel/compat/LegacyLaunch.java \
    java/org/tessel/compat/TesselClipboard.java \
    java/org/tessel/compat/TesselGraphicsEnvironment.java \
    java/org/tessel/compat/TesselToolkit.java
LWJGL2_COMPAT_JAR := $(INTDIR)/tessel-lwjgl2-compat.jar

OBJS       := $(INTDIR)/main.o $(INTDIR)/log.o $(INTDIR)/startup_timeline.o $(INTDIR)/http.o $(INTDIR)/http_policy.o $(INTDIR)/async_job.o \
              $(INTDIR)/auth.o $(INTDIR)/auth_codec.o $(INTDIR)/auth_refresh.o $(INTDIR)/sha1.o $(INTDIR)/mc_version.o \
              $(INTDIR)/mc_download.o $(INTDIR)/mc_install.o $(INTDIR)/cJSON.o $(INTDIR)/graphics.o \
              $(INTDIR)/text_render.o $(INTDIR)/controls.o $(INTDIR)/profiles.o \
              $(INTDIR)/profile_perms.o $(INTDIR)/legacy4j_compat.o \
              $(INTDIR)/diagnostics.o $(INTDIR)/settings_backup.o $(INTDIR)/launcher_ime.o $(INTDIR)/natives_sync.o \
              $(INTDIR)/runtime_sync.o $(INTDIR)/fabric_codec.o $(INTDIR)/fabric.o \
              $(INTDIR)/fabric_api.o \
              $(INTDIR)/screenshots.o $(INTDIR)/screenshot_image.o \
              $(INTDIR)/resource_packs.o \
              $(INTDIR)/disk_space.o $(INTDIR)/world_level.o $(INTDIR)/worlds.o \
              $(INTDIR)/world_manager.o \
              $(INTDIR)/jvm_runner.o $(INTDIR)/mc_launch.o \
              $(INTDIR)/loading_screen.o $(INTDIR)/scene2d_dtor.o $(INTDIR)/relaunch.o \
              $(INTDIR)/crash_report.o $(INTDIR)/qr_code.o $(INTDIR)/whats_new.o $(INTDIR)/update_checker.o \
              $(INTDIR)/online_skins.o \
              $(INTDIR)/overrides.o \
              $(INTDIR)/sha512.o $(INTDIR)/modrinth_codec.o \
              $(INTDIR)/modrinth_manifest.o $(INTDIR)/modrinth.o \
              $(INTDIR)/sodium_iris.o
NATIVE_NAMES := libSDL3.so libvulkan.so.1 liblwjgl.so liblwjgl_vma.so \
                liblwjgl_opengl.so liblwjgl_stb.so libopenal.so libfreetype.so \
                libshaderc.so libspirv-cross.so libjnidispatch.so libGL.so.1 \
                liblwjgl322.so liblwjgl_opengl322.so liblwjgl_stb322.so \
                liblwjgl_tinyfd322.so libglfw322.so \
                liblwjgl316.so liblwjgl_opengl316.so liblwjgl_stb316.so \
                liblwjgl321.so liblwjgl_opengl321.so liblwjgl_stb321.so \
                liblwjgl331.so liblwjgl_opengl331.so liblwjgl_stb331.so \
                liblwjgl332.so liblwjgl_opengl332.so liblwjgl_stb332.so \
                liblwjgl333.so liblwjgl_opengl333.so liblwjgl_stb333.so \
                libglfw340.so liblwjgl_tinyfd33.so \
                liblwjgl341.so liblwjgl_opengl341.so liblwjgl_stb341.so \
                libglfw341.so libopenal341.so liblwjgl2.so \
                tessel-lwjgl2-compat.jar
NATIVE_FILES := $(addprefix assets/,$(NATIVE_NAMES))
RUNTIME_BUNDLE := assets/jre-runtime.bundle
ASSETS     := assets/font.ttf assets/OFL.txt LICENSE THIRD_PARTY_NOTICES.md $(NATIVE_FILES) $(RUNTIME_BUNDLE)
LIBMODULES := sce_module/libc.prx sce_module/libSceFios2.prx

all: $(CONTENT_ID).pkg

# Toolchain-supplied binaries, copied rather than vendored so they can never drift.
prepare:
	@test -n "$(TOOLCHAIN)" || { echo "OO_PS4_TOOLCHAIN is not set"; exit 1; }
	mkdir -p $(INTDIR) sce_module sce_sys/about
	cp $(TOOLCHAIN)/samples/hello_world/sce_module/*.prx sce_module/
	cp $(TOOLCHAIN)/samples/hello_world/sce_sys/about/right.sprx sce_sys/about/

sce_sys/icon0.png: assets/icon0.png | prepare
	cp $< $@

$(INTDIR)/main.o: src/main.cpp Makefile $(INTDIR)/native_manifest.h src/launcher_ui.h src/play_mode.h src/lucide_icons.h src/text_render.h src/loading_screen.h src/controls.h src/profiles.h src/profile_perms.h src/legacy4j_compat.h src/diagnostics.h src/settings_backup.h src/launcher_ime.h src/natives_sync.h src/runtime_sync.h src/relaunch.h src/fabric.h src/fabric_api.h src/fabric_codec.h src/fs_util.h src/profile_jvm.h src/screenshots.h src/screenshot_image.h src/resource_packs.h src/crash_report.h src/qr_code.h src/worlds.h src/world_manager.h src/whats_new.h src/update_checker.h src/online_skins.h src/modrinth.h src/modrinth_codec.h src/modrinth_manifest.h src/sodium_iris.h src/overrides.h src/scene2d_ext.h | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

# Package-build fingerprint of every bundled native asset. Used by the native
# sync fast path to detect same-version package hotfixes without re-reading
# installed PRX files on every launcher start (see src/natives_sync.cpp).
$(INTDIR)/native_manifest.h: $(NATIVE_FILES) Makefile | prepare
	@printf '#pragma once\n#define TESSEL_NATIVES_PACKAGE_ID "' > $@.tmp
	@sha256sum $(NATIVE_FILES) | sha256sum | cut -c1-32 | tr -d '\n' >> $@.tmp
	@printf '"\n' >> $@.tmp
	@mv $@.tmp $@

$(INTDIR)/loading_screen.o: src/loading_screen.cpp src/loading_screen.h src/log.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/relaunch.o: src/relaunch.cpp src/relaunch.h src/log.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/controls.o: src/controls.cpp src/controls.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/profiles.o: src/profiles.cpp src/profiles.h src/profile_jvm.h src/profile_perms.h src/fabric_codec.h src/fs_util.h src/mc_install.h src/mc_version.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/profile_perms.o: src/profile_perms.cpp src/profile_perms.h src/fs_util.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/legacy4j_compat.o: src/legacy4j_compat.cpp src/legacy4j_compat.h src/profile_perms.h src/fs_util.h third_party/cJSON.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/screenshots.o: src/screenshots.cpp src/screenshots.h src/fs_util.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/crash_report.o: src/crash_report.cpp src/crash_report.h src/fs_util.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/overrides.o: src/overrides.cpp src/overrides.h src/fs_util.h src/profile_jvm.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/qr_code.o: src/qr_code.cpp src/qr_code.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/whats_new.o: src/whats_new.cpp src/whats_new.h src/fs_util.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/update_checker.o: src/update_checker.cpp src/update_checker.h src/http_policy.h src/async_job.h src/http.h src/fs_util.h src/log.h third_party/cJSON.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/online_skins.o: src/online_skins.cpp src/online_skins.h src/mc_version.h src/http_policy.h src/http.h src/async_job.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/sha512.o: src/sha512.cpp src/sha512.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/modrinth_codec.o: src/modrinth_codec.cpp src/modrinth_codec.h src/http_policy.h third_party/cJSON.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/modrinth_manifest.o: src/modrinth_manifest.cpp src/modrinth_manifest.h src/modrinth_codec.h src/fs_util.h src/http_policy.h src/sha1.h src/sha512.h third_party/cJSON.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/modrinth.o: src/modrinth.cpp src/modrinth.h src/modrinth_codec.h src/modrinth_manifest.h src/sodium_iris.h src/async_job.h src/fs_util.h src/http.h src/http_policy.h src/log.h src/profiles.h src/sha1.h src/sha512.h third_party/cJSON.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/sodium_iris.o: src/sodium_iris.cpp src/sodium_iris.h src/mc_version.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/screenshot_image.o: src/screenshot_image.cpp src/screenshot_image.h src/screenshots.h src/fs_util.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/resource_packs.o: src/resource_packs.cpp src/resource_packs.h src/fs_util.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/disk_space.o: src/disk_space.cpp src/disk_space.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/world_level.o: src/world_level.cpp src/world_level.h src/fs_util.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/worlds.o: src/worlds.cpp src/worlds.h src/world_level.h src/fs_util.h src/profile_perms.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/world_manager.o: src/world_manager.cpp src/world_manager.h src/worlds.h src/world_level.h src/async_job.h src/disk_space.h src/log.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/diagnostics.o: src/diagnostics.cpp src/diagnostics.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/settings_backup.o: src/settings_backup.cpp src/settings_backup.h src/controls.h src/diagnostics.h src/profiles.h src/profile_jvm.h src/fs_util.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/launcher_ime.o: src/launcher_ime.cpp src/launcher_ime.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/natives_sync.o: src/natives_sync.cpp src/natives_sync.h src/mc_version.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/runtime_sync.o: src/runtime_sync.cpp src/runtime_sync.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/fabric_codec.o: src/fabric_codec.cpp src/fabric_codec.h src/http_policy.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/fabric.o: src/fabric.cpp src/fabric.h src/fabric_codec.h src/async_job.h src/fs_util.h src/http.h src/http_policy.h src/log.h src/mc_version.h src/profiles.h src/profile_perms.h src/sha1.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/fabric_api.o: src/fabric_api.cpp src/fabric_api.h src/fabric.h src/fabric_codec.h src/async_job.h src/fs_util.h src/http.h src/http_policy.h src/log.h src/mc_version.h src/profiles.h src/profile_perms.h src/sha1.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(NATIVE_FILES) $(RUNTIME_BUNDLE):
	@test -f $@ || { echo "Missing $@ - stage the deployed PRXs / runtime bundle in assets/ before packaging"; exit 1; }

$(INTDIR)/text_render.o: src/text_render.cpp src/text_render.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/mc_launch.o: src/mc_launch.cpp src/mc_launch.h src/profile_jvm.h src/profiles.h src/fs_util.h src/mc_version.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/%.o: src/%.cpp Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

$(INTDIR)/cJSON.o: third_party/cJSON.c third_party/cJSON.h Makefile | prepare
	$(CC) $(CFLAGS) -o $@ $<

$(INTDIR)/jvm_runner.o: src/jvm_runner.cpp src/jvm_runner.h src/log.h src/diagnostics.h src/crash_report.h Makefile | prepare
	$(CC) $(CXXFLAGS) -I$(JNI_INC) -I$(JNI_INC)/linux -o $@ $<

$(INTDIR)/graphics.o: $(COMMONDIR)/graphics.cpp $(COMMONDIR)/graphics.h Makefile | prepare
	$(CC) $(CXXFLAGS) -o $@ $<

eboot.bin: $(OBJS) Makefile | prepare
	$(LD) $(OBJS) -o $(INTDIR)/$(PROJDIR).elf $(LDFLAGS)
	$(TOOLCHAIN)/bin/$(CDIR)/create-fself -in=$(INTDIR)/$(PROJDIR).elf -out=$(INTDIR)/$(PROJDIR).oelf \
		--eboot "eboot.bin" --paid 0x3800000000000011

sce_sys/param.sfo: Makefile | prepare
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_new $@
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ APP_TYPE --type Integer --maxsize 4 --value 1
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ APP_VER --type Utf8 --maxsize 8 --value '$(VERSION)'
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ ATTRIBUTE --type Integer --maxsize 4 --value 2
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ CATEGORY --type Utf8 --maxsize 4 --value 'gd'
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ CONTENT_ID --type Utf8 --maxsize 48 --value '$(CONTENT_ID)'
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ DOWNLOAD_DATA_SIZE --type Integer --maxsize 4 --value 0
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ SYSTEM_VER --type Integer --maxsize 4 --value 0
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ TITLE --type Utf8 --maxsize 128 --value '$(TITLE)'
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ TITLE_ID --type Utf8 --maxsize 12 --value '$(TITLE_ID)'
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ VERSION --type Utf8 --maxsize 8 --value '$(VERSION)'

pkg.gp4: eboot.bin sce_sys/about/right.sprx sce_sys/param.sfo sce_sys/icon0.png $(LIBMODULES) $(ASSETS)
	$(TOOLCHAIN)/bin/$(CDIR)/create-gp4 -out $@ --content-id=$(CONTENT_ID) --files "$^"

$(CONTENT_ID).pkg: pkg.gp4
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core pkg_build $< .

# Host-side self-checks for pure launcher/native helpers (no PS4 needed).
# Includes round-2 auth refresh/HTTP policy/async/relaunch/fs_util/marker,
# round-3 Fabric/profiles/screenshots/install-integrity, round-4 crash report,
# world manager/backups, resource packs, settings backup, Fabric API,
# round-5 What's new/profile colors, round-6 version status labels, GLFW 3.3.2
# freetype mapping and background update checker, round-7 GLFW 3.4.1 plan/ABI,
# round-8 LWJGL 2 compat, round-9 Modrinth/Sodium+Iris/profile permissions/IME
# controls, and round-10 theme contrast/QR/crash privacy coverage. Every
# tests/*.cpp and tests/*.py script is wired below (metadata fixtures live in
# tests/fixtures/); all tests are serial and self-contained.
test:
	mkdir -p $(INTDIR)
	clang -c -Wall -Wextra -Ithird_party -o $(INTDIR)/cJSON_host.o third_party/cJSON.c
	clang++ $(HOST_CXXFLAGS) -Isrc -Ithird_party -o $(INTDIR)/test_auth_codec \
		tests/auth_codec_test.cpp src/auth_codec.cpp $(INTDIR)/cJSON_host.o
	./$(INTDIR)/test_auth_codec
	clang++ $(HOST_CXXFLAGS) -Isrc -o $(INTDIR)/test_auth_refresh \
		tests/auth_refresh_test.cpp src/auth_refresh.cpp
	./$(INTDIR)/test_auth_refresh
	clang++ $(HOST_CXXFLAGS) -Isrc -o $(INTDIR)/test_play_mode \
		tests/play_mode_test.cpp
	./$(INTDIR)/test_play_mode
	clang++ $(HOST_CXXFLAGS) -DTESSEL_HOST_TEST -DTESSEL_AUTH_SETTINGS_PATH=\"/tmp/tessel_auth_commit_test/settings.cfg\" -DTESSEL_AUTH_ACCOUNT_PATH=\"/tmp/tessel_auth_commit_test/account.json\" -Isrc -Ithird_party -pthread -o $(INTDIR)/test_auth_commit \
		tests/auth_commit_test.cpp src/auth.cpp src/auth_codec.cpp src/auth_refresh.cpp src/async_job.cpp $(INTDIR)/cJSON_host.o
	./$(INTDIR)/test_auth_commit
	clang++ $(HOST_CXXFLAGS) -DTESSEL_AUTH_SETTINGS_PATH=\"/tmp/tessel_offline_profile_test/settings.cfg\" -DTESSEL_AUTH_ACCOUNT_PATH=\"/tmp/tessel_offline_profile_test/account.json\" -DTESSEL_AUTH_OFFLINE_DIR=\"/tmp/tessel_offline_profile_test/profiles\" -DTESSEL_AUTH_OFFLINE_PROFILE_PATH=\"/tmp/tessel_offline_profile_test/profiles/default_offline.json\" -Isrc -Ithird_party -pthread -o $(INTDIR)/test_offline_profile \
		tests/offline_profile_test.cpp src/auth.cpp src/auth_codec.cpp src/auth_refresh.cpp src/async_job.cpp $(INTDIR)/cJSON_host.o
	./$(INTDIR)/test_offline_profile
	clang++ $(HOST_CXXFLAGS) -Isrc -Ithird_party -o $(INTDIR)/test_mc_version \
		tests/mc_version_test.cpp src/mc_version.cpp src/sha1.cpp $(INTDIR)/cJSON_host.o
	./$(INTDIR)/test_mc_version
	clang++ $(HOST_CXXFLAGS) -Isrc -Ithird_party -o $(INTDIR)/test_version_sweep \
		tests/version_sweep_test.cpp src/mc_version.cpp src/sha1.cpp $(INTDIR)/cJSON_host.o
	./$(INTDIR)/test_version_sweep
	clang++ $(HOST_CXXFLAGS) -Isrc -Ithird_party -o $(INTDIR)/test_mc_launch \
		tests/mc_launch_test.cpp src/mc_launch.cpp src/mc_version.cpp src/sha1.cpp $(INTDIR)/cJSON_host.o
	./$(INTDIR)/test_mc_launch
	clang++ $(HOST_CXXFLAGS) -Isrc -o $(INTDIR)/test_controls \
		tests/controls_test.cpp src/controls.cpp
	./$(INTDIR)/test_controls
	clang++ $(HOST_CXXFLAGS) -Isrc -o $(INTDIR)/test_screenshots \
		tests/screenshots_test.cpp src/screenshots.cpp
	./$(INTDIR)/test_screenshots
	clang++ $(HOST_CXXFLAGS) -Isrc -Ithird_party -o $(INTDIR)/test_resource_packs \
		tests/resource_packs_test.cpp src/resource_packs.cpp $(INTDIR)/cJSON_host.o
	./$(INTDIR)/test_resource_packs
	clang++ $(HOST_CXXFLAGS) -Isrc -o $(INTDIR)/test_crash_report \
		tests/crash_report_test.cpp src/crash_report.cpp
	./$(INTDIR)/test_crash_report
	clang++ $(HOST_CXXFLAGS) -Isrc -o $(INTDIR)/test_qr_code \
		tests/qr_code_test.cpp src/qr_code.cpp
	./$(INTDIR)/test_qr_code
	clang++ $(HOST_CXXFLAGS) -Isrc -o $(INTDIR)/test_whats_new \
		tests/whats_new_test.cpp src/whats_new.cpp
	./$(INTDIR)/test_whats_new
	clang++ $(HOST_CXXFLAGS) -Isrc -o $(INTDIR)/test_overrides \
		tests/overrides_test.cpp src/overrides.cpp
	./$(INTDIR)/test_overrides
	clang++ $(HOST_CXXFLAGS) -Isrc -Ithird_party -pthread -o $(INTDIR)/test_update_checker \
		tests/update_checker_test.cpp src/update_checker.cpp src/http_policy.cpp src/async_job.cpp $(INTDIR)/cJSON_host.o
	./$(INTDIR)/test_update_checker
	clang++ $(HOST_CXXFLAGS) -Isrc -Ithird_party -pthread -o $(INTDIR)/test_online_skins \
		tests/online_skins_test.cpp src/online_skins.cpp src/mc_version.cpp src/http_policy.cpp \
		src/async_job.cpp src/sha1.cpp $(INTDIR)/cJSON_host.o
	./$(INTDIR)/test_online_skins
	clang++ $(HOST_CXXFLAGS) -Isrc -o $(INTDIR)/test_world_level \
		tests/world_level_test.cpp src/world_level.cpp
	./$(INTDIR)/test_world_level
	clang++ $(HOST_CXXFLAGS) -DTESSEL_HOST_TEST -Isrc -o $(INTDIR)/test_worlds \
		tests/worlds_test.cpp src/worlds.cpp src/world_level.cpp src/disk_space.cpp src/profile_perms.cpp src/sha1.cpp
	./$(INTDIR)/test_worlds
	clang++ $(HOST_CXXFLAGS) -DTESSEL_HOST_TEST -Isrc -pthread -o $(INTDIR)/test_world_manager \
		tests/world_manager_test.cpp src/world_manager.cpp src/worlds.cpp src/world_level.cpp \
		src/disk_space.cpp src/profile_perms.cpp src/async_job.cpp src/sha1.cpp
	./$(INTDIR)/test_world_manager
	clang++ $(HOST_CXXFLAGS) -Isrc -Ithird_party -pthread -o $(INTDIR)/test_profiles \
		tests/profiles_test.cpp src/profiles.cpp src/profile_perms.cpp src/fabric_codec.cpp src/mc_install.cpp src/async_job.cpp \
		src/mc_version.cpp src/http_policy.cpp src/sha1.cpp $(INTDIR)/cJSON_host.o
	./$(INTDIR)/test_profiles
	clang++ $(HOST_CXXFLAGS) -Isrc -Ithird_party -pthread -o $(INTDIR)/test_settings_backup \
		tests/settings_backup_test.cpp src/settings_backup.cpp src/controls.cpp \
		src/diagnostics.cpp src/profiles.cpp src/profile_perms.cpp src/fabric_codec.cpp src/mc_install.cpp src/async_job.cpp \
		src/mc_version.cpp src/http_policy.cpp src/sha1.cpp $(INTDIR)/cJSON_host.o
	./$(INTDIR)/test_settings_backup
	clang++ $(HOST_CXXFLAGS) -Isrc -Ithird_party -pthread -o $(INTDIR)/test_install_marker \
		tests/install_marker_test.cpp src/mc_install.cpp src/async_job.cpp src/mc_version.cpp \
		src/http_policy.cpp src/sha1.cpp src/profiles.cpp src/profile_perms.cpp src/fabric_codec.cpp $(INTDIR)/cJSON_host.o
	./$(INTDIR)/test_install_marker
	clang++ $(HOST_CXXFLAGS) -Isrc -pthread -o $(INTDIR)/test_async_job \
		tests/async_job_test.cpp src/async_job.cpp
	./$(INTDIR)/test_async_job
	clang++ $(HOST_CXXFLAGS) -Isrc -o $(INTDIR)/test_http_policy \
		tests/http_policy_test.cpp src/http_policy.cpp
	./$(INTDIR)/test_http_policy
	clang++ $(HOST_CXXFLAGS) -Isrc -Ithird_party -o $(INTDIR)/test_fabric_codec \
		tests/fabric_codec_test.cpp src/fabric_codec.cpp src/http_policy.cpp $(INTDIR)/cJSON_host.o
	./$(INTDIR)/test_fabric_codec
	clang++ $(HOST_CXXFLAGS) -Isrc -Ithird_party -o $(INTDIR)/test_fabric_api \
		tests/fabric_api_test.cpp src/fabric_codec.cpp src/http_policy.cpp $(INTDIR)/cJSON_host.o
	./$(INTDIR)/test_fabric_api
	clang++ $(HOST_CXXFLAGS) -DTESSEL_HOST_TEST -DTESSEL_FABRIC_ROOT=\"/tmp/tessel_fabric_cancel_test/fabric\" -Isrc -Ithird_party -pthread -o $(INTDIR)/test_fabric_cancel \
		tests/fabric_cancel_test.cpp src/fabric.cpp src/fabric_api.cpp src/fabric_codec.cpp \
		src/async_job.cpp src/http_policy.cpp src/sha1.cpp src/mc_version.cpp $(INTDIR)/cJSON_host.o
	./$(INTDIR)/test_fabric_cancel
	clang++ $(HOST_CXXFLAGS) -Isrc -o $(INTDIR)/test_diagnostics \
		tests/diagnostics_test.cpp src/diagnostics.cpp
	./$(INTDIR)/test_diagnostics
	clang++ $(HOST_CXXFLAGS) -Isrc -Ithird_party -o $(INTDIR)/test_natives_sync \
		tests/natives_sync_test.cpp src/natives_sync.cpp src/mc_version.cpp \
		src/sha1.cpp $(INTDIR)/cJSON_host.o
	./$(INTDIR)/test_natives_sync
	clang++ $(HOST_CXXFLAGS) -Isrc -o $(INTDIR)/test_runtime_sync \
		tests/runtime_sync_test.cpp src/runtime_sync.cpp
	./$(INTDIR)/test_runtime_sync
	clang++ $(HOST_CXXFLAGS) -Isrc -o $(INTDIR)/test_fs_util \
		tests/fs_util_test.cpp
	./$(INTDIR)/test_fs_util
	clang++ $(HOST_CXXFLAGS) -Isrc -o $(INTDIR)/test_profile_perms \
		tests/profile_perms_test.cpp src/profile_perms.cpp
	./$(INTDIR)/test_profile_perms
	clang++ $(HOST_CXXFLAGS) -Isrc -Ithird_party -o $(INTDIR)/test_legacy4j_compat \
		tests/legacy4j_compat_test.cpp src/legacy4j_compat.cpp src/profile_perms.cpp $(INTDIR)/cJSON_host.o
	./$(INTDIR)/test_legacy4j_compat
	clang++ $(HOST_CXXFLAGS) -Inative/src -Isrc -o $(INTDIR)/test_native_diag \
		tests/native_diag_test.cpp src/diagnostics.cpp
	./$(INTDIR)/test_native_diag
	clang++ $(HOST_CXXFLAGS) -Inative/src -o $(INTDIR)/test_display_modes \
		tests/display_modes_test.cpp
	./$(INTDIR)/test_display_modes
	clang -std=c11 -Wall -Wextra -DOPENAL_HOST_TEST -o $(INTDIR)/test_openal \
		native/src/openal_fake.c -lm
	./$(INTDIR)/test_openal
	clang++ $(HOST_CXXFLAGS) -Isrc -pthread -o $(INTDIR)/test_loading_screen \
		tests/loading_screen_test.cpp
	./$(INTDIR)/test_loading_screen
	clang++ $(HOST_CXXFLAGS) -DTESSEL_HOST_TEST -Isrc -o $(INTDIR)/test_relaunch \
		tests/relaunch_test.cpp src/relaunch.cpp
	./$(INTDIR)/test_relaunch
	clang++ $(HOST_CXXFLAGS) -Isrc -o $(INTDIR)/test_startup_timeline \
		tests/startup_timeline_test.cpp src/startup_timeline.cpp
	./$(INTDIR)/test_startup_timeline
	clang++ $(HOST_CXXFLAGS) -DLAUNCHER_HOST_PREVIEW -Isrc -o $(INTDIR)/test_text_utf8 \
		tests/text_render_utf8_test.cpp
	./$(INTDIR)/test_text_utf8
	clang++ $(HOST_CXXFLAGS) -Isrc -o $(INTDIR)/test_theme_contrast \
		tests/theme_contrast_test.cpp
	./$(INTDIR)/test_theme_contrast
	clang++ $(HOST_CXXFLAGS) -Isrc -o $(INTDIR)/test_sha512 \
		tests/sha512_test.cpp src/sha512.cpp
	./$(INTDIR)/test_sha512
	clang++ $(HOST_CXXFLAGS) -Isrc -Ithird_party -o $(INTDIR)/test_modrinth_codec \
		tests/modrinth_codec_test.cpp src/modrinth_codec.cpp src/http_policy.cpp $(INTDIR)/cJSON_host.o
	./$(INTDIR)/test_modrinth_codec
	clang++ $(HOST_CXXFLAGS) -Isrc -Ithird_party -o $(INTDIR)/test_modrinth_manifest \
		tests/modrinth_manifest_test.cpp src/modrinth_manifest.cpp src/modrinth_codec.cpp \
		src/http_policy.cpp src/sha512.cpp src/sha1.cpp src/profile_perms.cpp $(INTDIR)/cJSON_host.o
	./$(INTDIR)/test_modrinth_manifest
	clang++ $(HOST_CXXFLAGS) -DTESSEL_HOST_TEST -Isrc -Ithird_party -pthread -o $(INTDIR)/test_modrinth_cancel \
		tests/modrinth_cancel_test.cpp src/modrinth.cpp src/modrinth_manifest.cpp \
		src/modrinth_codec.cpp src/sodium_iris.cpp src/http_policy.cpp src/sha512.cpp \
		src/sha1.cpp src/async_job.cpp src/mc_version.cpp $(INTDIR)/cJSON_host.o
	./$(INTDIR)/test_modrinth_cancel
	clang++ $(HOST_CXXFLAGS) -DTESSEL_HOST_TEST -Isrc -Ithird_party -pthread -o $(INTDIR)/test_modrinth_install \
		tests/modrinth_install_test.cpp src/modrinth.cpp src/modrinth_manifest.cpp \
		src/modrinth_codec.cpp src/sodium_iris.cpp src/http_policy.cpp src/sha512.cpp \
		src/sha1.cpp src/async_job.cpp src/mc_version.cpp $(INTDIR)/cJSON_host.o
	./$(INTDIR)/test_modrinth_install
	clang++ $(HOST_CXXFLAGS) -Isrc -Ithird_party -o $(INTDIR)/test_sodium_iris \
		tests/sodium_iris_test.cpp src/sodium_iris.cpp src/mc_version.cpp $(INTDIR)/cJSON_host.o
	./$(INTDIR)/test_sodium_iris
	python3 tests/modrinth_source_test.py
	python3 tests/sodium_iris_source_test.py
	python3 tests/runtime_bundle_tool_test.py
	python3 tests/dns_patch_test.py
	python3 tests/multicast_patch_test.py
	python3 tests/round22_controls_lan_source_test.py
	python3 tests/exit_hook_class_test.py
	python3 tests/native_ime_trigger_test.py
	python3 tests/native_glfw341_test.py
	python3 tests/native_display_modes_test.py
	python3 tests/jvm_diag_source_test.py
	python3 tests/native_usb_hid_test.py
	python3 tests/native_controller_source_test.py
	python3 tests/legacy4j_savecache_source_test.py
	python3 tests/legacy4j_fullscreen_source_test.py
	python3 tests/brand_wordmark_test.py
	python3 tests/lwjgl2_compat_test.py
	python3 tests/round14_ui_test.py
	python3 tests/round14_docs_test.py
	python3 tests/round15_cancel_source_test.py
	python3 tests/round16_pickblock_test.py
	python3 tests/round16_fixes_test.py
	python3 tests/round17_features_test.py
	python3 tests/round18_icons_test.py
	python3 tests/ui_icons_aa_test.py
	python3 tests/ui_aa_shapes_test.py
	python3 tests/round21_online_skins_source_test.py
	python3 tests/flamegraph_test.py
	python3 tests/startup_timeline_test.py
	python3 tests/scene2d_state_test.py
	python3 tests/musl_libc_abi.py
	python3 tests/version_check_test.py
	python3 tools/check_version.py

check-version:
	python3 tools/check_version.py

# Rebuild the owned LWJGL 2 compatibility jar from repo Java sources and
# compare every entry with the shipped asset (contents only; jar metadata is
# ignored). Does not modify assets/ or any package output.
lwjgl2-compat-jar:
	@test -f "$(LWJGL2_API_JAR)" || { \
		echo "Missing $(LWJGL2_API_JAR); set LWJGL2_API_JAR to the official lwjgl-2.9.4-nightly-20150209.jar"; \
		exit 1; \
	}
	mkdir -p $(INTDIR)
	rm -rf $(INTDIR)/lwjgl2_compat_classes
	mkdir -p $(INTDIR)/lwjgl2_compat_classes
	javac -cp "$(LWJGL2_API_JAR)" --add-exports java.desktop/sun.java2d=ALL-UNNAMED \
		-d $(INTDIR)/lwjgl2_compat_classes $(LWJGL2_COMPAT_SOURCES)
	jar --create --file $(LWJGL2_COMPAT_JAR) -C $(INTDIR)/lwjgl2_compat_classes .
	python3 tools/check_jar_contents.py assets/tessel-lwjgl2-compat.jar $(LWJGL2_COMPAT_JAR)

clean:
	rm -rf build eboot.bin pkg.gp4 *.pkg sce_module sce_sys

.PHONY: all prepare clean test check-version lwjgl2-compat-jar

-include $(OBJS:.o=.d)
