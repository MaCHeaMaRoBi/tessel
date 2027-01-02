# Controls & input

## 🎮 Controls

### Launcher navigation

| Control | Action |
| :--- | :--- |
| Left stick up/down / D-pad Up, Down | Move selection |
| Cross | Select / Play |
| Circle | Back / cancel |
| Square | Show/hide snapshots on the Versions page |

Launcher text fields (for example **Rename offline account**, **Extra JVM options**, **Rename profile** and **Browse Modrinth → Search (PS4 keyboard)**) open the default PS4 system keyboard dialog automatically.

### Minecraft menus and inventory

| Control | Action |
| :--- | :--- |
| Left stick | Move the cursor |
| D-pad Up / Down / Left / Right | Move the cursor up / down / left / right |
| L2 (hold) | Shift — quick-move items with Cross (click) |
| Cross | Select / click |
| Circle | Right-click |
| Touchpad | Open the PS4 keyboard for the focused text field (fallback) |
| L1 / R1 | Scroll lists / hotbar |
| Options | Pause / back (`Esc`) |

### In-game mapping

Because Minecraft Java has no native PS4 gamepad API, Tessel's SDL shim translates the DualShock 4 into mouse and keyboard events:

| Input | Action |
| :--- | :--- |
| Left stick | Move (`WASD`) |
| Right stick | Camera look |
| R2 / L2 | Attack / destroy · Use / place |
| Cross / Circle | Jump / fly up · Sneak / fly down (`Shift`) |
| Triangle / Square | Inventory (`E`) · Swap off-hand (`F`) |
| L1 / R1 | Previous / next hotbar slot |
| D-pad up / down | Toggle perspective (`F5`) · Drop item (`Q`) |
| D-pad right / left | Open chat (`T`) · Pick block (middle click) |
| L3 / R3 | Sprint (hold or toggle) · Debug overlay (`F3`) |
| Touchpad / Options | Player list (`Tab`) · Pause (`Esc`) |

**Settings → Controls** changes **Look sensitivity**, **Invert Y axis**, **Sprint mode**, **Swap L2 / R2**, **Swap Triangle / Square**, **Stick deadzone**, **IME chat confirm mode** (off by default; when enabled for chat/command input, IME confirm keeps chat open for suggestions with **R3** = Tab, **D-pad Up/Down** = arrows and **R2** = Enter), **Mouse and keyboard** (Off by default; On enables optional USB mouse/keyboard input alongside the pad), and **Mouse sensitivity** (Low/Normal/High). Changes apply to the next Minecraft launch. The Controls page notes D-pad Left = pick block in gameplay, D-pad Left moves the cursor in menus, and L2 (hold) = Shift quick-move.

### Optional USB mouse and keyboard

With **Settings → Controls → Mouse and keyboard** set **On** and a USB mouse/keyboard plugged into the PS4, Minecraft accepts relative mouse look, left/right/middle buttons, wheel, USB keyboard keys (WASD, Space, Shift, **Escape** pause, chat, etc.) and direct typing in text fields. Pad input keeps working alongside USB input, and unplugging a device releases its held keys/buttons. With the setting Off (the default) or no USB device connected, pad mapping, IME mapping (Cross/Circle/R2), cursor and Touchpad behavior are unchanged. **USB input status:** USB keyboard was tested on Minecraft 26.1 only; the USB mouse has never been tested, and USB input was not tested on other versions; USB input is not marked hardware-confirmed. Launcher menus remain pad-driven.

### Native controller (mods) — 1.21.11 Experimental

On exact **1.21.11** profiles, **Profiles → profile → Native controller (mods)** is an Experimental setting, **Off by default**. When On, Tessel stops translating the PS4 pad into mouse/keyboard events for that game launch and GLFW exposes the raw PS4 pad as a standard gamepad; a controller mod must handle it. The first supported target is **Legacy4J on Fabric**; without a controller mod the pad will not work in game (the PS4 system IME can still be opened with **Touchpad**). The profile page and toggle status warn about this requirement. The setting is stored per profile, written fresh into `/data/tessel/launch_env.cfg` for each launch, and never carries over to another launch or profile; changing the profile's Minecraft version clears it. With the setting Off, all existing Tessel controls are unchanged.

If the pad stops responding inside the game while this option is On, hold the **PS** button and close the application from the PS4 system UI, relaunch Tessel (the launcher always uses its normal pad controls), open the profile and turn **Native controller (mods)** back Off.

### Text fields and the PS4 keyboard

In Minecraft menus, clicking an editable text field opens the **default PS4 system keyboard** automatically (newer GLFW clients on an I-beam click; older GLFW clients via a brief clipboard/IME probe). When editing an existing field, it opens prefilled so you can edit or backspace; confirming replaces the field with the edited text. In the keyboard dialog, **Cross** = enter/select, **Circle** = back/cancel, **R2** = confirm text (and send Enter for chat unless IME chat confirm mode is on). Touchpad opens the keyboard manually on the focused field as a fallback. With a USB keyboard connected and **Mouse and keyboard** On, text fields accept direct typing and the keyboard dialog does not pop up automatically; Touchpad still opens the system keyboard at any time.
