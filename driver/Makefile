# SPDX-License-Identifier: GPL-2.0-only
ifneq ($(KERNELRELEASE),)
obj-m := gb3_ov02c10.o
else
KDIR ?= /lib/modules/$(shell uname -r)/build
.PHONY: all clean
all:
	$(MAKE) -C "$(KDIR)" M="$(CURDIR)" W=1 modules
clean:
	$(MAKE) -C "$(KDIR)" M="$(CURDIR)" clean
endif
