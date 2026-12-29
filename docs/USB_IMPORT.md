# Import from USB

Profiles → profile → **Import from USB** copies user files from a USB stick
into the chosen profile. The launcher scans `/mnt/usb0` through `/mnt/usb7`
for a `tessel` folder and previews every item before copying.

## USB folder layout

Create this exact layout at the root of the USB stick:

```text
<USB stick>/
└── tessel/
    ├── mods/
    │   └── example-mod.jar
    ├── resourcepacks/
    │   ├── pack.zip
    │   └── MyPack/
    │       └── pack.mcmeta
    ├── shaderpacks/
    │   ├── shader.zip
    │   └── MyShaders/
    │       └── shaders/...
    └── worlds/
        └── MyWorld/
            └── level.dat
```

- `tessel/` must be a real folder directly under `/mnt/usb0`–`/mnt/usb7`.
- `mods/` takes direct `*.jar` files (validated as zip/jar archives).
- `resourcepacks/` takes direct `*.zip` files or folders containing a regular
  `pack.mcmeta`.
- `shaderpacks/` takes direct `*.zip` files or folders containing a `shaders/`
  folder.
- `worlds/` takes direct world folders containing a regular `level.dat`; an
  entire world folder is copied, not just `level.dat`.
- Hidden dot-entries are skipped. Symlinks are never followed; a candidate
  containing a symlink, an unsafe file name, a bad/truncated/encrypted/zip64
  archive or missing required metadata is listed as skipped with a reason.
- Files land in the profile's `mods/`, `resourcepacks/`, `shaderpacks/` and
  `saves/` folders (`/data/tessel/game/...` for the default profile,
  `/data/tessel/games/<profile>/...` for others).

## Safety and progress

- The preview shows every valid and skipped item, sizes, file counts, existing
  destination conflicts, and free space on the target profile filesystem.
- **Overwrite confirmation:** if any destination already exists, a separate
  confirmation page lists the conflicts and requires **Overwrite and copy**;
  otherwise the copy can never replace an existing item.
- **Free-space check:** refuses to start when known free space is below the
  import size plus a 16 MiB reserve; unknown free space warns but writes are
  still ENOSPC-safe.
- **Background copy with cancel:** Circle cancels during scanning or copying.
  Cancelling or failing removes staging data and changes nothing; once the
  final commit starts it completes atomically.
- **No half-copied files or worlds:** all items are copied into a hidden
  `.tessel-import-*` staging folder inside the profile folder first. Files are
  fsynced, then each item is committed by atomic rename (with a hidden backup
  and rollback for replaced items); hidden staging/backup folders are removed
  after success/failure.
- **USB is read-only:** source files are opened read-only with no-follow
  checks; the importer never writes, renames or deletes anything on the USB
  stick.
- If a copy finishes or fails, the action changes to **Rescan USB** so the
  preview/conflicts are refreshed before another copy.

## Diagnostics and PS4 sandbox

Every scan probes `/mnt` and each mount `/mnt/usb0`–`/mnt/usb7` plus its
`tessel/` folder, and writes one line per check to
`/data/tessel/launcher.log` with the result and `errno`, for example:

```text
usb: sandbox probe /mnt exists=0 is_dir=0 errno=2(ENOENT)
usb: probe mount=/mnt/usb0 mount_exists=0 ... mount_errno=2(ENOENT) tessel=/mnt/usb0/tessel tessel_exists=0 ... tessel_errno=2(ENOENT)
```

The on-screen not-found message names the exact paths checked
(`/mnt/usb0..7/tessel`) and the `errno` results, and says when `/mnt` is not
visible to the app. On PS4, the app sandbox may hide `/mnt` and the USB
mounts completely (`ENOENT`); if the log shows `/mnt` missing and every
`/mnt/usbN` check returning `ENOENT`, no launcher-only change can read the
USB stick. Import from USB then requires a platform access path beyond the
app sandbox (not added by default). The safe fallback is to transfer files
over FTP into `/data/tessel/...` on the PS4.

## PS4 test checklist

1. Create the `tessel/` layout above on a USB stick (include a mod zip/jar, a
   resource pack, a shader pack and a world folder) and insert it into the PS4.
2. Open Profiles → a profile → **Import from USB**; confirm the USB path shows
   `/mnt/usbN/tessel`, every item is listed with size, and skipped/invalid
   entries show why they were skipped. If nothing is found, check
   `/data/tessel/launcher.log` for the `/mnt` and `/mnt/usb0..7` probe lines
   with `errno`.
3. Try an item whose destination already exists; confirm the overwrite screen
   appears and Cancel leaves the old item untouched.
4. Run a copy; confirm the progress screen updates, Circle cancels cleanly,
   and a completed copy appears in the profile (`mods/`, `resourcepacks/`,
   `shaderpacks/`, `saves/`) without leftover `.tessel-import-*` folders.
5. Verify the USB stick contents are unchanged after preview, cancel, and copy.
6. With the USB stick unplugged and with a bad/truncated zip or symlink in
   `tessel/`, confirm clear messages/skips without crashes.
