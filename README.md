# GPIO Driver for PCIe Interface
	
## Overview

This driver provides support for controlling and interacting with GPIO pins over a PCIe interface, specifically designed for a system involving both x86 and Versal platforms. The driver is loaded on the x86 platform to access GPIO registers mapped via PCIe from the Versal side, facilitating control and monitoring of GPIO pins.

# Steps to Build and Install DKMS drivers on Target

```
  $ sudo apt install dkms
  $ sudo rm -r /usr/src/pcie_gpio_driver-1.0
  $ sudo mkdir -p /usr/src/pcie_gpio_driver-1.0
  $ git clone https://gitenterprise.xilinx.com/harshith/PCIE-GPIO
  $ sudo cp PCIE-GPIO/src/* /usr/src/pcie_gpio_driver-1.0
  $ sudo cp PCIE-GPIO/pcie_gpio_driver.dkms /usr/src/pcie_gpio_driver-1.0/dkms.conf
  $ sudo dkms add -m pcie_gpio_driver -v 1.0
  $ sudo dkms build -m pcie_gpio_driver -v 1.0
  $ sudo dkms install -m pcie_gpio_driver -v 1.0
```

# Verify Module Installation

```
$ modinfo pcie_gpio_driver
filename:       /lib/modules/5.15.0-106-generic/updates/dkms/pcie_gpio_driver.ko
description:    PCIe GPIO Platform Driver for Xilinx Device
author:         Xilinx, Inc.
license:        GPL
srcversion:     4051E62DB3D12EB532AF50B
depends:
retpoline:      Y
name:           pcie_gpio_driver
vermagic:       5.15.0-106-generic SMP mod_unload modversions
```

# License

(C) Copyright 2024 Advanced Micro Devices, Inc.\
SPDX-License-Identifier: GPL-2.0
