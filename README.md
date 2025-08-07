# GPIO Driver for PCIe Interface

## Platform Preparation

After booting the board from OSPI, load the partial PDI using the AMI driver:

```bash
sudo modprobe ami
sudo ami_tool pdi_program -d 1 -y -i <path/to/partial_pdi>
```
Refer to the [AMR Documentation](https://github.com/Xilinx/amr) for additional details on using ami_tool.

## Overview

This driver provides support for controlling and interacting with GPIO pins over a PCIe interface, specifically designed for a system involving both x86 and Versal platforms. The driver is loaded on the x86 platform to access GPIO registers mapped via PCIe from the Versal side, facilitating control and monitoring of GPIO pins.

# Steps to Build and Install DKMS drivers on Target

```
  $ sudo apt install dkms
  $ sudo rm -r /usr/src/axi-gpio-pcie-module-1.0
  $ sudo mkdir -p /usr/src/axi-gpio-pcie-module-1.0
  $ git clone https://gitenterprise.xilinx.com/harshith/PCIE-GPIO
  $ sudo cp axi-gpio-pcie-module/src/* /usr/src/axi-gpio-pcie-module-1.0
  $ sudo cp axi-gpio-pcie-module/axi-gpio-pcie-module.dkms /usr/src/axi-gpio-pcie-module-1.0/dkms.conf
  $ sudo dkms add -m axi-gpio-pcie-module -v 1.0
  $ sudo dkms build -m axi-gpio-pcie-module -v 1.0
  $ sudo dkms install -m axi-gpio-pcie-module -v 1.0
```

# Verify Module Installation

```
$ modinfo axi-gpio-pcie-module
filename:       /lib/modules/5.15.0-106-generic/updates/dkms/axi-gpio-pcie-module.ko
description:    GPIO PCIe Platform Driver for Xilinx Device
author:         Xilinx, Inc.
license:        GPL
srcversion:     4051E62DB3D12EB532AF50B
depends:
retpoline:      Y
name:           axi-gpio-pcie-module
vermagic:       5.15.0-106-generic SMP mod_unload modversions
```

# GPIO Control Test Example

The Python script interacts with GPIO pins through a **GPIO PCIe driver**. It allows the user to write a 32-bit hexadecimal value to **GPIO Channel 2** (output) and reading values from **GPIO Channel 1** (input) to verify loopback design.

## Prerequisites

1. **Load the GPIO PCIe driver with the required module parameters**:

   ```bash
   sudo modprobe axi-gpio-pcie-module vendor_id=0x<vendor_id> device_id=0x<device_id> bar_index=<bar_index> gpio_offset=0x<offset>
   ```
   Replace <vendor_id>, <device_id>, <bar_index>, and <gpio_offset> with the appropriate values for your PCIe device.

   Example Usage:
   ```bash
   sudo modprobe axi-gpio-pcie-module vendor_id=0x10ee device_id=0x5711 bar_index=4 gpio_offset=0x10000
   ```
   - Ensure the driver is loaded and a corresponding `/dev/gpiochipx` device is created.

> **Note:** Use the BAR index (`bar_index`) that maps to the memory region containing the GPIO IP, and provide the correct offset (`gpio_offset`) corresponding to the GPIO IP's location within the BAR.
The driver assumes the given address points to a valid GPIO block. If incorrect values are provided, the driver may still load, but GPIO access may not work as expected.


2. **Install the dependencies**:
   ```bash
   sudo apt update
   sudo apt install python3-periphery
   ```

## Running the Script
   ```bash
   cd test
   sudo python3 gpio_control.py
   ```
   
# License

(C) Copyright 2025 Advanced Micro Devices, Inc.\
SPDX-License-Identifier: GPL-2.0
