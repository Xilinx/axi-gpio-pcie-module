# **XDMA Driver Installation & Testing Guide**

## **1. Overview**

This document provides a step-by-step guide for installing the XDMA driver on the RAVE platform loaded with PCIE XDMA design, setting up the environment, and performing a DMA transfer test.

> **Note:** Make sure to complete the [Hardware Setup and Platform Preparation](https://github.com/Xilinx/axi-gpio-pcie-module#hardware-setup) steps from the GPIO Driver guide before proceeding with XDMA driver installation.

## **2. Installing the XDMA Driver**

### Download the latest Driver

```bash
git clone https://github.com/Xilinx/dma_ip_drivers.git 
```

More details: [GitHub Repository](https://github.com/Xilinx/dma_ip_drivers/tree/master/XDMA/linux-kernel)

### Add PCI Device ID

Before building the driver, add the PCIe identifier into the table at the end of the PF section in `XDMA/linux-kernel/xdma/xdma_mod.c`.

Find the device ID:

```bash
lspci -vd 10ee:
```

Example output:

```
01:00.1 Processing accelerators: Xilinx Corporation Device 5711
Subsystem: Xilinx Corporation Device 000e
...
Kernel driver in use: ami
```

> **Note:** In AMR-based designs, PF0 is reserved for platform management (AMR functionality), and should remain bound to its designated driver. The user application should bind to PF1, so ensure the XDMA driver targets PF1 accordingly.

Add the following line to `XDMA/linux-kernel/xdma/xdma_mod.c`:

```c
{ PCI_DEVICE(0x10ee, 0x<pf1_device_id>), },  // Replace with PF1 Device ID (e.g., 0x5711)
```

### Build and Install the Driver

```bash
cd XDMA/linux-kernel/xdma
sudo make clean
sudo make install
```
For additional details, refer to [Building and Installing the XDMA Driver](https://github.com/Xilinx/dma_ip_drivers/tree/master/XDMA/linux-kernel#readme).

### Build Tools

After installing the driver, compile the test tools provided in the repository:

```bash
cd XDMA/linux-kernel/tools
make
```
The tools built (dma-to-device, dma-from-device, etc.) are used to test DMA transfers with the XDMA design.

### Load XDMA Driver

```bash
sudo modprobe xdma
```
> **Note:** If the PCIe device is already bound to another driver, make sure to remove or unbind that driver first; otherwise, the probe will fail when loading the XDMA driver. For example, if the `axi-gpio-pcie-module` is already loaded and bound to the PF1 device (01:00.1), unbind it first using `sudo rmmod axi-gpio-pcie-module` before loading the XDMA driver.

Verify driver load:

```bash
lsmod | grep xdma
```

## **3. DMA Transfer Test Procedure**

This section verifies proper DMA operation with a Versal device using XDMA drivers. The test includes host-to-card (H2C) and card-to-host (C2H) transfers and compares the original and received files to confirm data integrity.


### Test Workflow

1. Generate a test file with a fixed byte pattern.
2. Transfer the file to Versal BRAM using H2C DMA transaction (`dma_to_device`).
3. Read back the data using C2H DMA transaction (`dma_from_device`).
4. Compare original and read-back files using `cmp`.


### 1. Generate a Test File with Pattern `0x35`

Create a **2KB** file filled with the byte `0x35` (ASCII `'5'`) using command:

```bash
dd if=<(printf '5%.0s' {1..2048}) bs=2048 count=1 status=none of=test_2kb_35s.bin
```

### Verify File Content (Optional)

To confirm the file is correctly filled with `0x35`, use:

```bash
hexdump -C test_2kb_35s.bin
```
You should see:

```
00000000  35 35 35 35 35 35 35 35  35 35 35 35 35 35 35 35  |5555555555555555|
*
00000800
```
This output confirms that all 2048 bytes are `0x35`.

> **Note:** The `0x35` data pattern is used as a simple example for convenience. Users may use any file or pattern suitable for the test case. Ensure that the file size does not exceed the available BRAM size at the specified address range on the device.

### 2. DMA Write (Host-to-Card)

Transfer the input file to BRAM at a specific offset using `dma_to_device`:

Run the following command from the `XDMA/linux-kernel/tools/` directory where `dma_to_device` is built.

```bash
sudo ./dma_to_device -d <h2c_device_node> -f <input_file> -s <size_in_bytes> -a <bram_versal_address> -vvv
```
Example Usage:

```bash
sudo ./dma_to_device -d /dev/xdma0_h2c_1 -f test_2kb_35s.bin -s 2048 -a 0x20200030000 -vvv
```

### 3. DMA Read (Card-to-Host)

Read the data back from BRAM into a new file using `dma_from_device`:

Run the following command from the `XDMA/linux-kernel/tools/` directory where `dma_from_device` is built.

```bash
sudo ./dma_from_device -d <c2h_device_node> -f <output_file> -s <size_in_bytes> -a <bram_address> -vvv
```
Example Usage:

```bash
sudo ./dma_from_device -d /dev/xdma0_c2h_0 -f test_2kb_35s_readback.bin -s 2048 -a 0x20200030000 -vvv
```

### Verify Readback File Content (Optional)

You can re-run `hexdump` to confirm the returned file matches the original pattern:

```bash
hexdump -C test_2kb_35s_readback.bin
```

Expected output is the same as the original file:
```
00000000  35 35 35 35 35 35 35 35  35 35 35 35 35 35 35 35  |5555555555555555|
*
00000800
```

### 4. Compare Files Using `cmp`

Use `cmp` to compare the original and read-back files:

The `cmp` command checks for differences between the original and read-back files.  
If there is no output, the files match, indicating a successful DMA transfer.

```bash
cmp test_2kb_35s.bin test_2kb_35s_readback.bin
```

#### Expected Result:
- **No output** → Files match exactly; DMA transfer is successful.

#### If there's a mismatch:
- `cmp` will print the byte offset and line number of the first difference.
