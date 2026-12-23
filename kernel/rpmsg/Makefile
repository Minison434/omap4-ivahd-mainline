# SPDX-License-Identifier: GPL-2.0
# Copyright 2026 Minison434. Made with Claude, an AI model by Anthropic.
# Usage: make KDIR=/path/to/linux-7.1.5-build [ARCH=arm CROSS_COMPILE=... LLVM=1]
KDIR ?= $(error KDIR must be set to the kernel build directory)

all: modules

modules:
	$(MAKE) -C $(KDIR) M=$(CURDIR) modules

clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) clean

.PHONY: all modules clean
