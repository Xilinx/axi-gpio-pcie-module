# GPIO Driver for PCIe Interface

## Overview

This driver provides support for controlling and interacting with GPIO pins over a PCIe interface, specifically designed for a system involving both x86 and Versal platforms. The driver is loaded on the x86 platform to access GPIO registers that are mapped via PCIe from the Versal side, facilitating control and monitoring of GPIO pins.

## Prerequisites

### Hardware Setup

Please refer to the [Board Setup Guide](https://cdn.sapphiretech.global/assets/documents/FPGA/FPGA-Software-Installation-and-Firmware-Update-Instructions-RAVE_2.0-AMR.pdf) for detailed instructions on the initial hardware, firmware, and software setup.
The RAVE platform comes with a default OSPI image preloaded, which may not be compatible with the AMR flow that this tutorial uses. The linked guide covers how to update the OSPI. Once the board is programmed with the OSPI image and the AMI library, driver, and tool installed, proceed with the instructions below.

### Platform Preparation

After completing the hardware setup and ensuring the board is booted, proceed with platform preparation:

1. **Download the partial PDI package**
   - Partial PDI `amr-bram_gpio-dma-test-ve2302_2.0.deb`: [Download here](https://www.sapphiretech.com/en/commercial/edge-plus-vpr_4616#Reference)

2. **Install the package**
   ```bash
   sudo dpkg -i <partial_pdi_package>.deb
   ```
   - The `.pdi` file will be installed at:
     ```
     /opt/xilinx/firmware/emb_plus/ve2302_xdma_base/base/test/bram_gpio_partial.pdi
     ```

3. **Program the partial PDI using AMI driver**
   ```bash
   sudo ami_tool pdi_program -d 1 -y -i /opt/xilinx/firmware/emb_plus/ve2302_xdma_base/base/test/bram_gpio_partial.pdi
   ```

   **Note:** The static/ base PDI compatible with the partial PDI is included in the OSPI image and is programmed upon boot.
Refer to the [AMR Documentation](https://github.com/Xilinx/amr) for additional details on using ami_tool.

## Driver Installation

Install the GPIO PCIe driver using the prebuilt axi-gpio-pcie-module_1.0-0xlnx1_amd64.deb package available under the [Releases](https://github.com/Xilinx/axi-gpio-pcie-module/releases) section of this repository:

   ```bash
   sudo dpkg -i axi-gpio-pcie-module_1.0-0xlnx1_amd64.deb
   ```
The .deb is provided as a release asset. This method automatically installs the driver into the system.

### Verify Module Installation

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
## Usage Instructions

### PCIe Device Information

Before loading the GPIO PCIe driver, identify the correct parameters for your system.

1. **Get Vendor/Device ID**
   ```bash
   lspci -s 01:00.1 -nn
   ```
   Example output:
   ```
   01:00.1 Processing accelerators [1200]: Xilinx Corporation Device [10ee:5711]
   ```
   - **Vendor ID**: `0x10ee`
   - **Device ID**: `0x5711`

2. **Get BAR information**
   ```bash
   lspci -s 01:00.1 -vvnn
   ```

   Example output:
   ```
   01:00.1 Processing accelerators [1200]: Xilinx Corporation Device [10ee:5711]
        Subsystem: Xilinx Corporation Device [10ee:000e]
        Physical Slot: 0
        Control: I/O- Mem- BusMaster- SpecCycle- MemWINV- VGASnoop- ParErr- Stepping- SERR- FastB2B- DisINTx-
        Status: Cap+ 66MHz- UDF- FastB2B- ParErr- DEVSEL=fast >TAbort- <TAbort- <MAbort- >SERR- <PERR- INTx-
        IOMMU group: 19
        Region 0: Memory at e2000000 (64-bit, non-prefetchable) [disabled] [size=16M]
        Region 2: Memory at 1fe0010000 (64-bit, prefetchable) [disabled] [size=64K]
        Region 4: Memory at 1fd0000000 (64-bit, prefetchable) [disabled] [size=256M]
        Capabilities: <access denied>
        Kernel modules: ami
   ```
   In the current reference design, **Region 4** is where GPIO is mapped, with base address `0x1fd0000000`.

   - **BAR index**: `4` (from Region 4)
   - **GPIO offset**: `0x10000` (design-specific, not visible in lspci output)
   - **Effective address**: `0x1fd0000000 + 0x10000 = 0x1fd0010000`

   > **Note:** The offset shown is for the current reference design. It may differ if the hardware design is modified.

For BRAM functionality, see [BRAM Support](#bram-support).

### GPIO Control Test Example

The Python script interacts with GPIO pins through a **GPIO PCIe driver**. It allows the user to write a 32-bit hexadecimal value to **GPIO Channel 2** (output) and read values from **GPIO Channel 1** (input) to verify the loopback design.

#### Prerequisites

1. **Load the GPIO PCIe driver with the required module parameters**:

   ```bash
   sudo modprobe axi-gpio-pcie-module vendor_id=0x<vendor_id> device_id=0x<device_id> bar_index=<bar_index> gpio_offset=0x<offset>
   ```
   Replace <vendor_id>, <device_id>, <bar_index>, and <gpio_offset> with the appropriate values for your PCIe device.

   Example Usage:
   ```bash
   sudo modprobe axi-gpio-pcie-module vendor_id=0x10ee device_id=0x5711 bar_index=4 gpio_offset=0x10000
   ```
   Ensure the driver is loaded and a corresponding `/dev/gpiochipx` device is created.

   > **Note:**
   > - Use the BAR index (`bar_index`) that maps to the memory region containing the GPIO IP, and provide the correct offset (`gpio_offset`) corresponding to the GPIO IP's location within the BAR.
   > - The driver assumes that the given address points to a valid GPIO block. If incorrect values are provided, the driver may still load, but GPIO access may not work as expected.
   > - If the PCIe device is already bound to another driver, make sure to remove or unbind that driver first; otherwise, the probe will fail when loading the GPIO driver.


2. **Install the dependencies**:
   ```bash
   sudo apt update
   sudo apt install python3-periphery
   ```

#### Running the Script
   ```bash
   cd axi-gpio-pcie-module/test
   sudo python3 gpio_control.py
   ```

## Manual Build

To manually build and install the driver, refer to the steps below:

```
  $ sudo apt install dkms
  $ sudo rm -r /usr/src/axi-gpio-pcie-module-1.0  // Clean up old installation if it exists
  $ sudo mkdir -p /usr/src/axi-gpio-pcie-module-1.0
  $ git clone https://github.com/Xilinx/axi-gpio-pcie-module.git
  $ sudo cp axi-gpio-pcie-module/src/* /usr/src/axi-gpio-pcie-module-1.0
  $ sudo cp axi-gpio-pcie-module/debian/axi-gpio-pcie-module.dkms /usr/src/axi-gpio-pcie-module-1.0/dkms.conf
  $ sudo dkms add -m axi-gpio-pcie-module -v 1.0
  $ sudo dkms build -m axi-gpio-pcie-module -v 1.0
  $ sudo dkms install -m axi-gpio-pcie-module -v 1.0
```

## BRAM Support

The design also includes **BRAM functionality**, which is mapped into the same PCIe BAR region (Region 4) as GPIO but at a different offset.

   - **BRAM offset**: `0x30000` (design-specific, not visible in lspci output) on PF1, BAR/Region 4
   - **Effective address**: `0x1fd0000000 + 0x30000 = 0x1fd0030000`

   > **Note:** The offset shown is for the current reference design. It may differ if the hardware design is modified.

BRAM functionality can be verified using the XDMA driver. For detailed steps, see the [XDMA Test Guide](./README.xdma.md).

## License

(C) Copyright 2025 Advanced Micro Devices, Inc.\
SPDX-License-Identifier: GPL-2.0
