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

**Settings → Controls** changes **Look sensitivity**, **Invert Y axis**, **Sprint mode**, **Swap L2 / R2**, **Swap Triangle / Square**, **Stick deadzone**, **IME chat confirm mode** (off by default; when enabled for chat/command input, IME confirm keeps chat open for suggestions with **R3** = Tab, **D-pad Up/Down** = arrows and **R2** = Enter), **Mouse and keyboard** (Off by default; On enables optional USB mouse/keyboard input alongside the pad), **Mouse sensitivity** (Low/Normal/High), and **Button remapping** (separate **Menus** and **In-game** profiles). Changes apply to the next Minecraft launch. The Controls page notes D-pad Left = pick block in gameplay, D-pad Left moves the cursor in menus, and L2 (hold) = Shift quick-move.

### Controller button remapping

**Settings → Controls → Button remapping** opens a per-profile remapping page with separate **Menus** and **In-game** profiles (the profile row switches between them). The mapping table above is the unchanged built-in default for both profiles; existing `/data/tessel/controls.cfg` files without remap keys load exactly those defaults, and `Swap L2 / R2` / `Swap Triangle / Square` still change only the defaults.

- **Rebinding:** select an action and press **Cross** to cycle its controller button. `controls.cfg` stores only explicit overrides as `menu_<action>=<button>` / `game_<action>=<button>` (button names `cross`, `circle`, `square`, `triangle`, `up`, `down`, `left`, `right`, `l1`, `r1`, `l2`, `r2`, `l3`, `r3`, `options`, `touchpad`); settings backup includes them as `controls.bind.*` entries.
- **Protected essential actions:** Menus protect **Click (left mouse)**, **Back / close (Escape)**, **Open on-screen keyboard**, and **Right click**; In-game protects **Pause / back (Escape)**, **Attack (left click)**, and **Use / place (right click)**. Protected actions cannot share a button with each other, and no other action may take a protected action's button, so essential controls stay reachable. A protected action may take a non-protected action's button; it wins in the shim and the page shows an explicit conflict warning.
- **Duplicate conflicts:** non-essential actions may share a button. The page/list marks conflicts, the shim resolves duplicates deterministically **first listed wins** (protected entries are listed first), and the status line says which actions share the button. A hand-edited config with two protected actions on the same button is repaired on load by restoring that profile's protected defaults; invalid button names fall back to defaults.
- **Reset to default:** **Reset to default** restores both menu and in-game button mappings to the built-in defaults while keeping look/sensitivity, swap flags and other controls settings.
- **Scope:** remapping applies to the normal pad → mouse/keyboard translation in the SDL3 shim. **Native controller (mods)** raw pad mode, the launcher's own pad navigation (Cross/Circle/D-pad/left stick/Square snapshots), and USB keyboard/mouse input are unchanged. The remapped keyboard-open action replaces the menu IME-open button; in Native mode Touchpad remains the IME fallback.

### Optional USB mouse and keyboard

With **Settings → Controls → Mouse and keyboard** set **On** and a USB mouse/keyboard plugged into the PS4, Minecraft accepts relative mouse look, left/right/middle buttons, wheel, USB keyboard keys (WASD, Space, Shift, **Escape** pause, chat, etc.) and direct typing in text fields. Pad input keeps working alongside USB input, and unplugging a device releases its held keys/buttons. With the setting Off (the default) or no USB device connected, pad mapping, IME mapping (Cross/Circle/R2), cursor and Touchpad behavior are unchanged. **USB input status:** USB keyboard was tested on Minecraft 26.1 only; the USB mouse has never been tested, and USB input was not tested on other versions; USB input is not marked hardware-confirmed. Launcher menus remain pad-driven.

### Native controller (mods) — 1.21.11 Experimental

On exact **1.21.11** profiles, **Profiles → profile → Native controller (mods)** is an Experimental setting, **Off by default**. When On, Tessel stops translating the PS4 pad into mouse/keyboard events for that game launch and GLFW exposes the raw PS4 pad as a standard gamepad; a controller mod must handle it. The first supported target is **Legacy4J on Fabric**; without a controller mod the pad will not work in game (the PS4 system IME can still be opened with **Touchpad**). The profile page and toggle status warn about this requirement. The setting is stored per profile, written fresh into `/data/tessel/launch_env.cfg` for each launch, and never carries over to another launch or profile; changing the profile's Minecraft version clears it. With the setting Off, all existing Tessel controls are unchanged.

If the pad stops responding inside the game while this option is On, hold the **PS** button and close the application from the PS4 system UI, relaunch Tessel (the launcher always uses its normal pad controls), open the profile and turn **Native controller (mods)** back Off.

### Text fields and the PS4 keyboard

In Minecraft menus, clicking an editable text field opens the **default PS4 system keyboard** automatically (newer GLFW clients on an I-beam click; older GLFW clients via a brief clipboard/IME probe). When editing an existing field, it opens prefilled so you can edit or backspace; confirming replaces the field with the edited text. In the keyboard dialog, **Cross** = enter/select, **Circle** = back/cancel, **R2** = confirm text (and send Enter for chat unless IME chat confirm mode is on). Touchpad opens the keyboard manually on the focused field as a fallback (or the remapped **Open on-screen keyboard** menu button; Touchpad remains the Native controller fallback). With a USB keyboard connected and **Mouse and keyboard** On, text fields accept direct typing and the keyboard dialog does not pop up automatically; Touchpad still opens the system keyboard at any time.
