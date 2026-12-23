#!/bin/sh
# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Minison434. Made with Claude, an AI model by Anthropic.
#
# Build the rpmsg modules and the patched omap_remoteproc as external modules.
#
# Usage: build-kernel-modules.sh KDIR KSRC OUT [make variables...]
#   KDIR  configured and built kernel tree (must contain Module.symvers)
#   KSRC  kernel source tree (for drivers/remoteproc), may be equal to KDIR
#   OUT   work and output directory (created)
#   make variables, for example: ARCH=arm LLVM=1
#                            or: ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
# Nothing is installed.
set -eu

[ $# -ge 3 ] || { sed -n '5,14p' "$0"; exit 1; }
KDIR=$(cd "$1" && pwd)
KSRC=$(cd "$2" && pwd)
mkdir -p "$3"
OUT=$(cd "$3" && pwd)
shift 3
REPO=$(cd "$(dirname "$0")/.." && pwd)

rm -rf "$OUT/rpmsg" "$OUT/remoteproc"
cp -r "$REPO/kernel/rpmsg" "$OUT/rpmsg"
make -C "$KDIR" M="$OUT/rpmsg" "$@" modules

mkdir "$OUT/remoteproc"
for f in omap_remoteproc.c omap_remoteproc.h remoteproc_internal.h; do
	cp "$KSRC/drivers/remoteproc/$f" "$OUT/remoteproc/"
done
patch -d "$OUT/remoteproc" -p3 < "$REPO/kernel/remoteproc/0001-omap-remoteproc-vring-carveouts.patch"
echo 'obj-m := omap_remoteproc.o' > "$OUT/remoteproc/Kbuild"
make -C "$KDIR" M="$OUT/remoteproc" "$@" modules

ls -l "$OUT"/rpmsg/*.ko "$OUT"/remoteproc/*.ko
