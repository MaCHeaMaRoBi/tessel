# Logs & console files

## 📝 Logs & console files

`launcher.log` and `java.log` are appended normally. Verbose native logs (`sdl.log`, `mesa.log`, `vk_shim.log`, `gl.log` and the legacy shim logs) are **off by default**; to capture them, enable **Settings → Diagnostic logging**, relaunch Minecraft, then fetch them:

```sh
curl -sS -o launcher.log ftp://<PS4_IP>:2121/data/tessel/launcher.log
curl -sS -o sdl.log      ftp://<PS4_IP>:2121/data/tessel/sdl.log
curl -sS -o mesa.log     ftp://<PS4_IP>:2121/data/tessel/mesa.log
curl -sS -o java.log     ftp://<PS4_IP>:2121/data/tessel/java.log
```

Useful files:

- `launcher.log` — launcher actions and status (never tokens)
- `<game_dir>/logs/latest.log` and `<game_dir>/crash-reports/*.txt` — Minecraft logs and crash reports (the default profile uses `/data/tessel/game`; other profiles use `/data/tessel/games/<sanitized profile>/`)
- `/data/tessel/glfw.log`, `dlopen.log`, `openal.log`, `jit.log`, `lwjgl2.log` — legacy shim logs, gated by diagnostic logging
- `/data/tessel/vk_shim.log`, `gl.log` — verbose graphics shim logs, gated by diagnostic logging; `/data/tessel/gc.log` — JVM GC log (always written)
- `/data/tessel/jvm-native.log` — opt-in via `/data/tessel/jvm_native_debug`
- `/data/tessel/jvm_stderr.log` — JVM native stderr capture, appended on launch

Note: `native/src/orbis_crashlog.c` exists as unbuilt legacy source and is not linked into the shipped PRXs, so `/data/tessel/crashlog_enable`/`crash.log` are not active in release builds.

### Key console paths

| Path | Purpose |
| :--- | :--- |
| `/data/tessel/natives/` | Modern native PRXs (`libSDL3.so`, `libvulkan.so.1`, `libopenal.so`, …) |
| `/data/tessel/natives-lwjgl/<set>/` | Per-family native sets: `3.1.6`, `3.2.1`, `3.2.2`, `3.3.1`, `3.3.2`, `3.3.3`, `3.4.1`, `2.9.x` |
| `/data/tessel/jre/25/` | Orbis OpenJDK 25 runtime (plus `/data/tessel/jdkpatch/`) |
| `/data/tessel/versions/<id>/` | Verified Minecraft files and `.tessel-installed` marker |
| `/data/tessel/game/` | Default 26.4.1 profile game folder |
| `/data/tessel/games/<profile>/` | Other profile game folders (`saves/`, `screenshots/`, `mods/`, `resourcepacks/`, `options.txt`) |
| `/data/tessel/tmp/lwjgl2-unsealed/` | Derived unsealed LWJGL 2 jar classpath copies (official jars stay unchanged) |
| `/data/tessel/backups/` | World backups and automatic safety backups |
| `/data/tessel/launch_profiles.cfg` | Profiles, RAM/resolution/JVM/online-skins settings, play stats and colors |
| `/data/tessel/controls.cfg` | Controller settings |
| `/data/tessel/diagnostics.cfg` | Diagnostic logging toggle |
| `/data/tessel/update_check.cfg` | Quiet startup update-check setting |
| `/data/tessel/whats_new.cfg` | Seen release-notes version |
| `/data/tessel/settings_backup.cfg` | Exported launcher settings |
| `/data/tessel/account.json` | Saved account and refresh token (mode `0600`, never logged) |
| `/data/tessel/settings.cfg` | Your Microsoft Entra public client ID (never in the repo) |
| `/data/tessel/last_launch.cfg` | Launch-outcome marker for crash detection (prior crash/`hs_err` snapshots and normal-JVM-exit flag) |
| `/data/tessel/launch_env.cfg` | Per-launch native shim settings (profile resolution / SDL window sizing) applied inside each PRX's own environment |

Temporary directories under `/data/tessel/tmp/` are tightened to mode `0700`; downloads use `.part` files for resume.
