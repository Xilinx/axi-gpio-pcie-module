# SPDX-License-Identifier: GPL-2.0
# Copyright (C) 2025 Advanced Micro Devices, Inc. All rights reserved.

# Makefile for building the PCIE GPIO driver

# The name of the kernel module (driver)
obj-m += axi-gpio-pcie-module.o

# Path to the kernel build directory
KDIR := /lib/modules/$(shell uname -r)/build

# Path to the current directory (where this Makefile and source are located)
PWD := $(shell pwd)

# Default target (builds the module)
all:
	make -C $(KDIR) M=$(PWD) modules

# Clean target (removes the built module)
clean:
	make -C $(KDIR) M=$(PWD) clean
