# GPIO Driver for PCIe Interface

## Overview

This driver enables control and interaction with GPIO pins over a PCIe interface, designed for systems involving both x86 and Versal platforms. It runs on the x86 side and accesses GPIO registers mapped via PCIe from the Versal platform.

## Prerequisites

### Hardware Setup

Refer to the [Board Setup Guide](https://cdn.sapphiretech.global/assets/documents/FPGA/FPGA-Software-Installation-and-Firmware-Update-Instructions_RAVE-3.1-AMR_20261123.pdf?_gl=1*5tqqmp*_ga*MTM2MjYwNDU1MC4xNzI1NTczMTE1*_ga_55GHCJRS6Y*czE3OTY4NDI3MTIkbzMyJGcwJHQxNzk2ODQyNzEyJGo2MCRsMCRoMA..) for instructions on the initial hardware, firmware, and software setup.

> **Note:** The default OSPI image on the RAVE platform may not be compatible with the AMR flow used in this tutorial. Follow the above guide to update the OSPI image.

Once the board is programmed and the AMI library, driver, and tools are installed, proceed with the steps below.

### Platform Preparation

After completing the hardware setup and ensuring the board is booted, proceed with platform preparation:

1. **Download the partial PDI package**
   - Partial PDI for the design: **amr-bram_gpio-dma-test-ve2302_3.1.deb** [Download here](https://account.amd.com/en/forms/downloads/xef.html?filename=amr-bram_gpio-dma-test-ve2302_3.1.deb)

2. **Install the package**
   ```bash
   sudo dpkg -i amr-bram_gpio-dma-test-ve2302_3.1.deb
   ```
   - The `.pdi` file will be installed at `/opt/xilinx/firmware/emb_plus/ve2302_xdma_base/base/test/bram_gpio_partial.pdi`

3. **Program the partial PDI using AMI driver**
   ```bash
   sudo ami_tool pdi_program -d 1 -y -i /opt/xilinx/firmware/emb_plus/ve2302_xdma_base/base/test/bram_gpio_partial.pdi
   ```

> **Note:** The static/ base PDI compatible with the partial PDI is included in the OSPI image and is programmed upon boot.
Refer to the [AMR Documentation](https://github.com/Xilinx/amr) for additional details on using ami_tool.

## Driver Installation

Install the GPIO PCIe driver and the test script in the repo using the prebuilt debian package available under the [Releases](https://github.com/Xilinx/axi-gpio-pcie-module/releases) section of this repository:

   ```bash
   sudo apt install ./axi-gpio-pcie-module_<version>_amd64.deb
   ```
This will install the driver, test script, and their dependencies. The following dependencies will be installed:
- dkms
- python3
- python3-periphery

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

### Identify PCIe Device Parameters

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
   In the reference design, AXI GPIO is mapped to **Region 4**
   - Base Address **0x1fd0000000**
   - BAR index: **4** (from Region 4)
   - GPIO offset: **0x10000** (design-specific, not visible in lspci output)
   - Effective address: `0x1fd0000000 + 0x10000 = 0x1fd0010000`

   > **Note:** These values may vary depending on your hardware design.

For BRAM functionality, see [BRAM Support](#bram-support).

### GPIO Control Test Example

The Python script interacts with the GPIO pins through the **GPIO PCIe driver**. It allows users to write a 32-bit hexadecimal value to **GPIO Channel 2** (output) and read values from **GPIO Channel 1** (input) to verify the loopback design.

1. **Load the GPIO PCIe driver with the required module parameters**:

   ```bash
   sudo modprobe axi-gpio-pcie-module vendor_id=0x10ee device_id=0x5711 bar_index=4 gpio_offset=0x10000
   ```
   > **Debug Note:**
   > - Use appropriate vendor_id, device_id, bar_index, and gpio_offset for your specific PCIe device and hardware design.
   > - The BAR index must map to the memory region containing the GPIO IP.
   > - The gpio_offset must correspond to the GPIO IP's location within the BAR.
   > - The driver may load with incorrect values but will not function as expected.
   > - If the PCIe device is already bound to another driver, make sure to remove or unbind that driver first; otherwise, the probe will fail when loading the GPIO driver.

Ensure the driver is loaded and a corresponding `/dev/gpiochipx` device is created.

2. **Running the Script**

   ```bash
   sudo python3 /opt/xilinx/bram_gpio_test/gpio_control.py
   ```

## Manual Build Instructions

To manually build and install the driver, refer to the steps below:

1. Remove any previous installation

```
sudo rm -r /usr/src/axi-gpio-pcie-module-*
```

2. Install dkms tool to build driver
```
sudo apt install dkms
```

3. Fetch and copy sources
```
sudo mkdir -p /usr/src/axi-gpio-pcie-module-1.0
git clone https://github.com/Xilinx/axi-gpio-pcie-module.git
sudo cp axi-gpio-pcie-module/src/* /usr/src/axi-gpio-pcie-module-1.0
sudo cp axi-gpio-pcie-module/debian/axi-gpio-pcie-module.dkms /usr/src/axi-gpio-pcie-module-1.0/dkms.conf
```

4. Build and install the driver
```
sudo dkms add -m axi-gpio-pcie-module -v 1.0
sudo dkms build -m axi-gpio-pcie-module -v 1.0
sudo dkms install -m axi-gpio-pcie-module -v 1.0
```

5. Copy the test script and install its dependencies
```
sudo apt install -y python3 python3-periphery
sudo mkdir -p /opt/xilinx/bram_gpio_test/
sudo cp axi-gpio-pcie-module/test/gpio_control.py /opt/xilinx/bram_gpio_test/
```

## BRAM Support

The design also includes **BRAM functionality**, which is mapped into the same PCIe BAR region (Region 4) as GPIO but at a different offset.

   - **BRAM offset**: `0x30000` (design-specific, not visible in lspci output) on PF1, BAR/Region 4
   - **Effective address**: `0x1fd0000000 + 0x30000 = 0x1fd0030000`

   > **Note:** The offset may differ for different or modified hardware design.

BRAM functionality can be verified using the XDMA driver. For detailed steps, see the [XDMA Test Guide](./README.xdma.md).

## License

(C) Copyright 2025-2026 Advanced Micro Devices, Inc.\
SPDX-License-Identifier: GPL-2.0
