# Third-party code

## Included (as copies or patches)

| Part | Authors | Source and version | License | What we changed |
|---|---|---|---|---|
| `rpmsg_rpc_*` and `rpmsg_rpc.h` headers | Texas Instruments (Erik Rainey, Suman Anna) | patches in https://github.com/mobiaqua/yocto at `62073e0493961867d42d4d9fcc0003700308c640`, `meta-ti/recipes-kernel/linux/linux-ti_6.8/rpmsg-rpc` | GPL-2.0, BSD-3-Clause for some headers | ported to Linux 7.1 (dma-buf, rpmsg send and file APIs, casts), own `rproc_pa_to_da()`, `ioremap_wc()` for TILER pages; `rpmsg_rpc.c` renamed to `rpmsg_rpc_main.c` |
| `rpmsg_core.c`, `rpmsg_ns.c`, `virtio_rpmsg_bus.c`, `rpmsg_internal.h`, `rpmsg.h`, `virtio_rpmsg.h` | Linux kernel authors (Ohad Ben-Cohen, Brian Swetland, Google, Texas Instruments, STMicroelectronics and others) | Linux 7.1.5 plus the TI patches of the same series (0050, 0051, 0060) | GPL-2.0, BSD-3-Clause for some headers | one `const` in `virtio_rpmsg_desc_match()` |
| `rproc_pa_to_da()` in `rpmsg_rpc_main.c` | modeled on a TI patch by Subramaniam Chanderashekarapuram, Fernando Guzman Lugo, Suman Anna | same yocto tree, `remoteproc/0002-remoteproc-add-an-api-to-do-pa-to-da-conversion.patch` | GPL-2.0 | rewritten as a local function for mainline |
| `kernel/remoteproc` patch | patched file: Ohad Ben-Cohen, Brian Swetland, Fernando Guzman Lugo, Mark Grosen, Suman Anna, Hari Kanigeri, Texas Instruments, Google | Linux 7.1.5, `drivers/remoteproc/omap_remoteproc.c` | GPL-2.0-only | added `.prepare` with vring carveouts |
| `mpv-mini/patches` | mpv developers; OMAP parts by MobiAqua | https://github.com/mobiaqua/mpv-mini at `9304d7950f8cae67d764f9089b582bb7cd7e8bfe` | LGPL-2.1-or-later | buffer size, buffer leak, rotation, codec tag, low delay; `cx_fbpool.h` is new |
| TILER GEM structures in patch 0003 | Texas Instruments, Rob Clark | Linux `include/uapi/drm/omap_drm.h` | GPL-2.0 WITH Linux-syscall-note | minimal local copy of two structures and flags |
| `dts/omap4-ivahd.dtsi` | modeled on `omap4-panda-common.dtsi`, Texas Instruments | Linux 7.1.5 | GPL-2.0-only | own addresses, three regions, timer and regulator properties |

## Used, not included

| Part | Authors | Source and commit | License | Changes |
|---|---|---|---|---|
| libdce | Texas Instruments, MobiAqua | https://github.com/mobiaqua/ti-libdce `5edaf7e20e0bc04f61a2509ea5eafc4177bd13a5` | BSD-3-Clause | none |
| libmmrpc | Texas Instruments, MobiAqua | https://github.com/mobiaqua/ti-libmmrpc `f055cbf0e3644593a1034c6eb2b9d1126d447df2` | BSD-3-Clause | none |
| FFmpeg 7.1 | FFmpeg developers | https://github.com/FFmpeg/FFmpeg `c28527e3f44dabb04c45ca7101590c0106be9762` | LGPL / GPL, built here with `--enable-nonfree` | none |
| mpv-mini | mpv developers, MobiAqua | see above | GPL-2.0-or-later / LGPL-2.1-or-later | patches above |
| IPU firmware | Texas Instruments, MobiAqua | build script https://github.com/mobiaqua/ti-ducati-fw `91a828900807629dfb2734759f358b452cb9094f`, resource table in https://github.com/mobiaqua/ti-ipumm `3783a4c584641408323fb6b3ee80879274616aa9` | TI licenses; the prebuilt binary (TI Text File License) may be used only without modification; check it yourself | none published here; building from source: change `PHYS_MEM_IOBUFS`, not tested |

<!-- SPDX-License-Identifier: Apache-2.0 -->
