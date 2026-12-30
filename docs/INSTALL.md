# Installing Tessel

## 🚀 Quick start

### Requirements

- PS4 with **GoldHEN** active (target: PS4 Slim, firmware 9.00, GoldHEN 2.4b18.14).
- FTP access to the console (anonymous FTP on port 2121 is used in the examples below).
- Microsoft sign-in doesn't work at the moment, so **Play** uses the local offline profile unless a saved Microsoft account is present. Online Play, when it works again, requires your own Microsoft account owning Minecraft: Java Edition.
- Internet access on the PS4 for official game and Fabric downloads.

### Install Tessel on your PS4

1. **Get the package.** Use the latest **v1.25** release (not yet tested on a PS4; if something breaks, use the [v1.24 release](https://github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.24)). The filename is `IV0000-TESS00001_00-TESSEL0000000000.pkg`.
2. **Upload it to the console** (replace `<PS4_IP>`):

   ```sh
   curl -T IV0000-TESS00001_00-TESSEL0000000000.pkg ftp://<PS4_IP>:2121/data/pkg/
   ```

3. **Install it on the PS4:** open **Debug Settings → Game → Package Installer → Package Source `hdd:/data/pkg/`**, select the package and install it.
4. **Launch TESSEL** from the home screen. Reinstall over the existing title when updating.

> [!NOTE]
> Packages from 1.06 onward bundle the owned native PRX shims and the Orbis OpenJDK 25 runtime. On first launch Tessel copies them into `/data/tessel/`. Game files are never bundled: they download from Mojang's official servers when needed.

> [!IMPORTANT]
> The package `param.sfo` keeps `ATTRIBUTE = 2`, so the PS4 keyboard dialog uses **Cross = Enter/select, Circle = Back/cancel, R2 = confirm**. Do not change this to `0`; some console regions reverse Cross and Circle otherwise.
