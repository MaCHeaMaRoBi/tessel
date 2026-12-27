# 1.14 issue fixes (`fix-issues` branch, after v1.14)

[← History index](README.md) · [HANDOFF](../../HANDOFF.md)

- **Multiplayer SRV resolution (issue #1):** the PS4 JDK's JNDI DNS provider
  reads nameservers from `/etc/resolv.conf`, which is unavailable on console,
  so SRV records such as `_minecraft._tcp.blocksmc.com` failed and Minecraft
  fell back to the domain's web A record. The launcher now writes the console's
  configured primary/secondary DNS servers (`sceNetCtlGetInfo`) to
  `/data/tessel/dns.conf`; a project-owned
  `java/sun/net/dns/ResolverConfigurationImpl.java` patch in
  `/data/tessel/jdkpatch/base` is loaded with
  `--patch-module=java.base=/data/tessel/jdkpatch/base`. No download host or
  allowlist change is involved. A rebuilt `assets/jre-runtime.bundle` stages
  both JDK patch classes.
- **26.4.1 Vulkan out-of-memory report (issue #2):** `VK_ERROR_OUT_OF_DEVICE_MEMORY`
  at `VulkanDescriptorPool` creation was reported on PS4 Fat FW 13.52 /
  GoldHEN 2.4b19.3. Reproduced on the test PS4 after removing the stale
  `-Xmx768M` from `/data/tessel/jvm_extra.txt` (GC init showed `Heap Max
  Capacity: 1G`): at ~250 frames `mesa.log` reported `orbis-drm: out of 32-bit
  VA for 262144 bytes (used 287 of 207 MiB in 106 ranges)` because the 1024M
  heap shifts the Vulkan arena so only 207 MiB of the 32-bit window remains,
  then the game crashed in `VulkanDescriptorPool`/`GuiRenderer`. Reverted the
  default profile heap to hardware-validated **768M** (`PROFILE_RAM_DEFAULT`);
  the 1024M regression is documented in `src/mc_launch.cpp`.

> Repository note added during the docs cleanup: the original HANDOFF entry called this an "unreleased branch `fix-issues`". In the repository, commits `9794661` and `2514344` are ancestors of `main` (merged after tag `v1.14` and before `v1.15`), and the `fix-issues` branch still points at `2514344`.
