# H.264 hardware decoding (IVA-HD) on OMAP4 with mainline Linux 7.1

![Cover: H.264 hardware decoding (IVA-HD) on OMAP4 with mainline Linux](docs/cover.png)

Out-of-tree kernel modules, patches and build scripts that bring the OMAP4 video engine (IVA-HD) back to life on a current kernel.
For people who run postmarketOS or another mainline based system on an OMAP4 device and want 720p video without loading the CPU.
English | [Russian](README.ru.md)

## Warning: read before you start

- You have to **replace the boot image / device tree**. A mistake can leave the device unable to boot.
- Before flashing anything, save a copy of the boot partition that works now, and make sure you can flash it back from the device's download mode (we used `heimdall` from a PC). Do not start without that way back.
- postmarketOS: a package upgrade that touches udev rules or firmware runs `mkinitfs`, and with `flash_kernel_on_update=true` it writes the stock boot image over your custom one. Set it to `false` in `/etc/deviceinfo`, and do not rely on that alone: check the partition after upgrades.
- A crashing IPU firmware restarts in an endless loop and can hang the whole system. Do the first start by hand, with recovery disabled (see below).

## Tested on exactly one device

Samsung Galaxy Tab 2 10.1 (GT-P5110), OMAP4430, 1 GB RAM, Linux 7.1.5, postmarketOS / Alpine, armv7.
Other OMAP4 boards with IVA-HD: **maybe, not tested**. OMAP5 and AM57xx: not tested.

## How it works

```
mpv-mini (vd_omap_dce + vo_drm_omap)        needs DRM master
   |
libdce, libmmrpc                            userspace
   |  /dev/rpmsg-dce, /dev/dce-callback
rpmsg_rpc  (+ rpmsg_core, rpmsg_ns,         out-of-tree modules: kernel/rpmsg
   |          virtio_rpmsg_bus)
omap_remoteproc (patched)                   kernel/remoteproc
   |
IPU (two Cortex-M3) running TI firmware     not included
   |
IVA-HD  ->  NV12 frames  ->  omapdrm video plane
```

| Directory | Content |
|---|---|
| `kernel/rpmsg` | rpmsg stack and TI `rpmsg_rpc`, ported to 7.1 |
| `kernel/remoteproc` | patch for `omap_remoteproc` (vring carveouts) |
| `mpv-mini/patches` | five patches for the player, apply in numeric order |
| `mpv-mini/test` | test of the frame buffer accounting |
| `dts` | device tree fragment |
| `scripts` | build scripts |

## What works, what does not, what was not checked

Works on the test device:

- H.264 decoding on IVA-HD, 480p and 720p at 30 fps, local files and network streams.
- 720p60 local file: plays to the end, with dropped frames (numbers below).
- MPEG-TS / HLS (patch 0004).
- 180 degree rotation: `--drm-omap-rotate=180` (patch 0003).

Does not work or is limited:

- **The whole tablet hung twice when starting video from YouTube** (about 9 such starts at that point, none in about 30 starts of local files). About 110 further video starts did not reproduce it. Cause not found. We run a hardware watchdog.
- **Suspend is broken** on this device with this kernel: after wake-up Wi-Fi and the touchscreen are dead (`brcmfmac: brcmf_sdio_htclk: HT Avail request error: -110`, `rmi4_i2c 2-0020: PM: failed to resume async: error -110`), then the watchdog rebooted it.
- 720p60 from YouTube lost about 30% of frames. We limit YouTube to 30 fps.
- The player draws straight to DRM, so it does not run inside a Wayland compositor. We run it on a separate VT.
- One player instance at a time.

Not checked:

- Codecs other than H.264.
- Patch 0005 (`--omap-dce-low-delay`): builds, never checked on a screen.
- A full-length film in 720p. Picture and sound of the long run were not judged by eye or ear.
- `dts/omap4-ivahd.dtsi` in its readable form was never booted. We booted a decompiled DTB with the same properties edited in.
- `scripts/build-userspace.sh` was assembled from our working build commands and has not been run from scratch in this form. `scripts/build-kernel-modules.sh` was: five modules, no warnings, symbol versions equal to the modules we built before.

## Measurements

Conditions: GT-P5110, Linux 7.1.5, `mpv --no-config --vo=drm_omap`, 1280x800 panel, player on its own VT while the desktop is inactive. No audio unless stated.

| Content | Duration | Result |
|---|---|---|
| 480p30 H.264 High, file | 60 s | 30 fps, 0 dropped, mpv 16-17% CPU, shared memory 45 MB, 60 C |
| 720p30, file | 60 s | 30 fps, 0 dropped, mpv 16-17% CPU, shared memory 83 MB, 62 C |
| 720p30, rotated 180, ALSA 48 kHz audio | 5 min | 0-1 dropped, mpv about 31% CPU, up to 57 C, A/V offset below 0.5 ms |
| 720p60, file | 180 s | 111 of about 10800 frames dropped |
| 720p30 from YouTube over the network | 60 s | 30 fps, 0 dropped, mpv 17-21% CPU |
| 480p film, 96 min: YouTube over the network, with audio, started by our own wrapper (not included), not by `mpv --no-config` | 5753 s | 0 dropped, max A/V offset 2 ms, up to 58.5 C |

720p60 from YouTube, before patch 0002: 26 frames dropped in the first 20 s, then playback stopped at second 22 with `Failed get video buffer`.

## Requirements

- Kernel 7.1.x with `REMOTEPROC`, `OMAP_REMOTEPROC=m`, `OMAP_IOMMU`, OMAP mailbox, `VIRTIO`, `CMA`, `DMA_CMA`, omapdrm, and `MODULES`. Our kernel had `RPMSG` **not** enabled; if yours has it, these modules will collide with the built-in ones.
- The configured kernel build tree with `Module.symvers` (modules must match vermagic and symbol CRCs) and the kernel sources. We built with LLVM 22.1.8.
- About 155 MB of RAM is set aside: 90 MB of I/O buffers and 1 MB of vrings are removed from Linux, plus a 64 MB CMA pool.
- IPU firmware (see "Firmware").
- For userspace: an armv7 system or chroot with gcc (we used GCC 15), make, autoconf, automake, libtool, pkgconf, patch, and development files of libdrm, alsa-lib, libass, lua 5.1, zlib, openssl, and Linux headers. This list was not verified on a clean system.

## Installation

### 1. Kernel modules

```sh
scripts/build-kernel-modules.sh /path/to/kernel-build /path/to/kernel-source /path/to/out ARCH=arm LLVM=1
```

Install on the device:

- `omap_remoteproc.ko` into `/lib/modules/<version>/updates/`
- the four rpmsg modules into `/lib/modules/<version>/extra/`
- run `depmod`
- until the first successful start, blacklist the rpmsg modules in `/etc/modprobe.d/`

### 2. Device tree

Copy `dts/omap4-ivahd.dtsi` next to your board's `.dts`, `#include` it at the end, build the DTB and put it into your boot image the way your distribution does it. **See the warning at the top.**

- `ipu-vring@98800000` (1 MB, `no-map`): vrings and the vdev buffer. The patched `omap_remoteproc` takes it as the second entry of `memory-region`.
- `ipu-iobufs@b4000000` (90 MB, `no-map`): I/O buffers of the firmware. Must match the firmware resource table.
- `ipu-memory@9a000000` (64 MB, `shared-dma-pool`): CMA pool for firmware code and data.
- `&ipu`: enables the IPU, lists the three regions, `ti,timers` (timer3) and `ti,watchdog-timers` (timer9, timer11).
- `&timer3`: `ti,timer-alwon`.
- `&vio`: `regulator-always-on`, `regulator-boot-on`. Without it the kernel turns off the IVA-HD supply.

The addresses fit a 1 GB board whose boot framebuffer is at `0xbef00000`. On another board check them against your memory map.

### 3. Firmware

The firmware is **not included** and we do not link to a binary. The IPU loads `/lib/firmware/omap4-ipu-fw.xem3`.

In the stock resource table the I/O buffers (90 MB) sit at physical `0xba300000`. On this tablet that range overlaps the boot framebuffer at `0xbef00000`, so on our device the buffers were at `0xb4000000`, and the device tree fragment above expects that address.

The way to get such a firmware is to build it from source:

- Build script: `ti-ducati-fw` by MobiAqua (commit `91a8289`). It downloads TI tools and several source trees, including `ti-ipumm` (https://github.com/mobiaqua/ti-ipumm).
- In `ti-ipumm`, file `platform/ti/dce/baseimage/custom_rsc_table_omap4_ipu.h` (commit `3783a4c584641408323fb6b3ee80879274616aa9`), change the physical address constant `PHYS_MEM_IOBUFS` from `0xBA300000` to `0xB4000000`. Leave `IPU_MEM_IOBUFS` (`0x88000000`, the address as the IPU sees it) and `IPU_MEM_IOBUFS_SIZE` (90 MB) as they are.
- **We have not tested building the firmware from source.** The measurements above were made with firmware whose buffers are at `0xb4000000`. The unmodified prebuilt TI file has them at `0xba300000`, so with it this device tree will not match. The TI Text File License shipped with the prebuilt file (`ipu-fw.licenses`) allows the binary to be used only without modification.
- **Check the licenses yourself** before using or sharing any firmware.

### 4. First start

After booting with the new DTB, as root, with the firmware file not yet in `/lib/firmware`:

```sh
modprobe rpmsg_core && modprobe rpmsg_ns && modprobe virtio_rpmsg_bus && modprobe rpmsg_rpc
echo disabled > /sys/kernel/debug/remoteproc/remoteproc0/recovery
cp your-omap4-ipu-fw.xem3 /lib/firmware/omap4-ipu-fw.xem3
echo start > /sys/class/remoteproc/remoteproc0/state
```

During bring-up we removed the file from `/lib/firmware` again right after the start, so that a crashing setup would not load it on the next boot.

(A blacklist in `modprobe.d` does not stop an explicit `modprobe` by name. Check the number of your `remoteproc` instance.)

Success looks like this in `dmesg`, and `/dev/rpmsg-dce` and `/dev/dce-callback` appear:

```
remoteproc remoteproc0: remote processor 55020000.ipu is now up
rpmsg_rpc virtio0.rpmsg-rpc.-1.101: published functions = 4
rpmsg_rpc virtio0.rpmsg-rpc.-1.102: published functions = 9
```

Give the player access to the two device nodes (we used mode 0666 through udev). The rules file from our device, `/etc/udev/rules.d/91-dce.rules`:

```
KERNEL=="dce-callback", MODE="0666"
KERNEL=="rpmsg-dce", MODE="0666"
```

A service that starts the IPU at boot is not part of this repository. A crashed IPU did not come back without a reboot.

### 5. Userspace

```sh
mkdir src && cd src
git clone https://github.com/mobiaqua/ti-libmmrpc && git -C ti-libmmrpc checkout f055cbf0e3644593a1034c6eb2b9d1126d447df2
git clone https://github.com/mobiaqua/ti-libdce && git -C ti-libdce checkout 5edaf7e20e0bc04f61a2509ea5eafc4177bd13a5
git clone https://github.com/FFmpeg/FFmpeg ffmpeg && git -C ffmpeg checkout c28527e3f44dabb04c45ca7101590c0106be9762
git clone https://github.com/mobiaqua/mpv-mini && git -C mpv-mini checkout 9304d7950f8cae67d764f9089b582bb7cd7e8bfe
cd ..
scripts/build-userspace.sh src /opt/iva
```

The binaries are built with FFmpeg's `--enable-nonfree` and are for your own use only.

### 6. Play

From a root shell, on a free VT, while no compositor holds the display on that VT:

```sh
openvt -c 8 -f -s -w -- /opt/iva/bin/mpv --no-config --vo=drm_omap \
    --ao=alsa --audio-device=alsa/plughw:0,0 FILE
chvt 7    # back to your desktop VT
```

VT numbers and the audio device are those of our tablet. Add `--drm-omap-rotate=180` if your panel is mounted upside down.

## Rollback

- Boot image: flash your saved boot partition back from download mode.
- Modules: delete the installed `.ko` files (`updates/omap_remoteproc.ko`, the four rpmsg ones), run `depmod`.
- Firmware: delete `/lib/firmware/omap4-ipu-fw.xem3`.
- Userspace: delete the install prefix.

## Troubleshooting: every wall we hit, in order

Error texts are copied from our logs.

### 1. IPU firmware crashes right after start

```
omap-iommu 55082000.mmu: iommu fault: da 0xaa0f4080 flags 0x0
remoteproc remoteproc0: crash detected in 55020000.ipu: type mmufault
remoteproc remoteproc0: crash detected in 55020000.ipu: type fatal error
```

and then `handling crash #N` hundreds of times. Cause: the resource table asks for vrings with `da = ANY`, the core takes them from CMA (`0x9a0...`), and the IPU IOMMU does not map that. The firmware looks for the address inside its `devmem` physical ranges. Fix: `kernel/remoteproc` patch, which puts the vrings at physical `0x98800000` / `0x98804000` with `da == pa`. (Fault addresses vary; we also saw `da 0x8020b540` and `da 0x377060` while bringing it up, not all of them traced to this cause.)

### 2. Firmware runs, the first codec call hangs

The only hint in the kernel log, a few seconds after boot:

```
VIO: disabling
```

Cause: on this board the TWL6032 `VIO` rail feeds IVA-HD (VDD_IVA), and Linux switches it off as unused. The firmware hangs while booting IVA-HD. Fix: `&vio` in the device tree.

### 3. mpv crashes (built with GCC 15)

GCC 15 no longer zeroes a whole union for `{0}`. Fix: `-fzero-init-padding-bits=unions` (the build script adds it, together with `-DNDEBUG`). We did not keep the crash text.

### 4. Kernel oops on the first decoded frame

```
Unable to handle kernel paging request at virtual address bf5d3024 when read
PC is at rppc_xlate_buffers+0x32c/0x8c4 [rpmsg_rpc]
```

Cause: omapdrm exports DMM/TILER mapped buffers by TILER address, there is no `struct page` behind them, and `kmap` was used. Fix: `ioremap_wc()` for such pages (already in `kernel/rpmsg`). After an oops the module could not be unloaded and the dead player kept DRM master and about 330 MB of memory; reboot.

### 5. Fatal Error on the first frame, `could not remap`

```
omapdrm omapdrm.0: could not remap: -12 (3)
rpmsg-rpc rpmsg-dce: error from rproc_pa_to_da, rproc = c0861e29, pa = 0xae4bc000 ret = -22
rpmsg-rpc rpmsg-dce: failed to translate all pointers for remote core!
```

and in mpv: `VIDDEC3_process() Fatal Error`. Cause: the player created NV12 dumb buffers as `width=1, height=size`; omapdrm aligns the pitch to 8 bytes, so each buffer was 8 times too big and TILER space (about 128 MB) ran out. Fix: patch 0001. The same trap exists in other software that allocates `width=1` dumb buffers on omapdrm.

### 6. Playback stops with `Failed get video buffer`

Frames dropped before display were never returned to the pool. Fix: patch 0002.

### 7. `Unsupported codec id: 0000001b` on HLS / MPEG-TS

MPEG-TS puts the stream type into `codec_tag`. Fix: patch 0004.

## License

Different parts have different licenses, see [LICENSE](LICENSE), [NOTICE](NOTICE) and [THIRD-PARTY.md](THIRD-PARTY.md).
Kernel code: GPL-2.0. mpv patches: LGPL-2.1-or-later. Our scripts and documentation: Apache-2.0.

Copyright 2026 Minison434. Made with Claude, an AI model by Anthropic. Not affiliated with or endorsed by Anthropic.

<!-- SPDX-License-Identifier: Apache-2.0 -->
