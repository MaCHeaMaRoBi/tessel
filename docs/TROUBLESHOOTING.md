# Troubleshooting & known limitations

## 🔍 Troubleshooting & logs

| Symptom | What to check |
| :--- | :--- |
| Online Play does not sign in | Microsoft sign-in doesn't work at the moment. **Play** uses a saved Microsoft account online when available; if sign-in or refresh fails it asks **Couldn't sign in. Play offline?** The sign-in setup steps are kept for when it works again. |
| No notice when a new version is available | Keep **Settings → Quiet startup check** on, or run **Settings → Check for updates** manually. |
| A version shows `Experimental` | It is not on the hardware-confirmed list; it runs with an experimental warning. |
| A version is refused as `Not supported yet` | It needs an unsupported native family or windowing stack. See [Supported versions](VERSIONS.md). |
| Text fields do not open the keyboard | In Minecraft menus, tap **Touchpad** as a fallback on the focused field, and reinstall the latest package so the rebuilt GLFW shims sync. Launcher text fields open the PS4 keyboard automatically when selected. With **Mouse and keyboard** On and a USB keyboard connected, text fields type directly by design; Touchpad still opens the PS4 keyboard. |
| USB mouse or keyboard not responding | Enable **Settings → Controls → Mouse and keyboard** (default Off), press the confirmation on the next launch, and check that Diagnostic logging is on and `/data/tessel/sdl.log` shows the `usb hid:` open/read lines. Pad input remains available regardless. |
| Need logs for a bug report | Enable **Settings → Diagnostic logging**, reproduce the issue, and fetch the logs above. For Minecraft crashes use **Settings → Crash report**; **Cross → Report a bug** opens the prefilled QR overlay. |
| `no saved account; sign in first` / account errors | Update Tessel to the latest release, then press **Play** — it uses the offline profile when no Microsoft account is saved. Open **Accounts → Rename offline account** to choose the local name. This is a launcher pre-launch error, not a Minecraft crash; newer versions show guided prompts instead of a crash report. |
| Shader pack freezes or crashes while compiling | On Fabric with Sodium + Iris, use light shader packs first, expect a long first load, use a profile RAM of 1024 MB (512/768 MB is too low; 1280+ MB risks OOM), and remove or rename any old `/data/tessel/runtime_env.cfg` debug override (for example `ORBIS_ARENA_MIB=1536`) before relaunching. Since 1.16, releases include a safe large-buffer `realloc` fix, upstream Mesa NIR memory-corruption fixes, the NIR phi-serialization repair and the GFX6/7 SMEM constant-load clamp (fixes the BSL/ComplementaryReimagined GPU fault) in the rebuilt `libSDL3.so`; shader rendering has been hardware-tested on Minecraft 26.1, 1.20.1, 1.21.1 and 26.4.1 (OpenGL opt-in), and all other shader versions remain Experimental and untested. On 26.4.1 OpenGL, switching BSL profiles in-game can exhaust Mesa/driver memory and crash; choose the profile before loading a world or restart after changing it, and try 720p or a lighter pack if memory is tight. |

**Known limitations**

- Minecraft Java has no native gamepad input API; Tessel's SDL shim exposes the pad as mouse/keyboard input rather than a native gamepad.
- Microsoft sign-in doesn't work at the moment; without a saved account **Play** starts offline with the local profile.
- `26.1`/`26.2` are hardware-confirmed on the GLFW 3.4.1 set (26.1 OpenGL, 26.2 Vulkan); 26.2 launches pass `--graphicsBackend vulkan`; `26.3-snapshot-1`–`3` are hardware-confirmed on the same set with Vulkan, and `26.3-snapshot-4+` use Modern SDL. `26.4.1` launches Vulkan by default (unchanged); its opt-in OpenGL backend uses the existing Modern SDL set and is Experimental. Pre-1.6 `1.0`, `1.1`, `1.2.5`, `1.3.2`, `1.4.7` and `1.5.2` are hardware-confirmed on the LWJGL 2.9.x set; other pre-1.6 releases remain Experimental.
- If relaunch is rejected, Tessel falls back to clean `"exit"` and finally `_exit(0)` rather than idling.
- **v1.26** is the latest release (tag `v1.26`) and has been hardware-tested on a PS4; if something breaks, use **v1.24** (tag `v1.24`). **v1.25** is the previous icon-refresh release (not yet tested on a PS4). **v1.23**, **v1.22**, **v1.21**, **v1.20**, **v1.19**, **v1.18**, **v1.17**, **v1.16**, **v1.15**, **v1.14**, **v1.13** and **v1.12** remain available for rollback.
- 1.6.4, 1.7.10 and 1.12.2 are hardware-confirmed on the LWJGL 2.9.x set; other numeric 1.6.4–1.12.2 releases remain Experimental.
- Sodium + Iris shader rendering has been hardware-tested on **26.1, 1.20.1, 1.21.1 and 26.4.1 (OpenGL opt-in)**; all other shader versions remain Experimental and untested (version labels and `MC_CONFIRMED_VERSIONS` are unchanged). `1.21.5` is not supported (Sodium beta-only); Vulkan-only `26.2`, `26.3` and other `26.4.x` are not supported for shaders; OptiFine is not supported.
- Higher resolutions use more GPU memory and may crash the Vulkan versions (see issues #3 and #6); if a Vulkan profile crashes, switch its profile Resolution back to 1920×1080 (the default).
