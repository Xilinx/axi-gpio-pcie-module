// SPDX-License-Identifier: GPL-2.0
/*
 * GPIO PCIe Platform Driver for AMD axi_gpio IP
 *
 * Copyright (C) 2025-2026 Advanced Micro Devices, Inc. All rights reserved.
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/io.h>
#include <linux/gpio.h>
#include <linux/platform_device.h>
#include <linux/pci.h>
#include <linux/moduleparam.h>


/* GPIO Register Offset Defintions */
#define GPIO_DATA_OFFSET 0x00000000
#define GPIO_TRI_OFFSET  0x00000004
#define GPIO_CHANNEL0_OFFSET 0x0
#define GPIO_CHANNEL1_OFFSET 0x8

#define GPIO_MAX_PINS 64
#define GPIO_SIZE 0x1000 // Default size (4KB)

/* Module Parameters: Must be provided at load time */
static unsigned int vendor_id = 0; // PCIE Vendor ID
static unsigned int device_id = 0; // PCIE Device ID
static int bar_index = -1; // PCIE Bar number
static int gpio_offset = -1; // GPIO offset in hex

module_param(vendor_id, int, 0644);
module_param(device_id, int, 0644);
module_param(bar_index, int, 0644);
module_param(gpio_offset, int, 0644);


MODULE_PARM_DESC(vendor_id, "PCIE Vendor ID (hex format, e.g, 0x10ee)");
MODULE_PARM_DESC(device_id, "PCIE Device ID (hex format, e.g, 0x5711)");
MODULE_PARM_DESC(bar_index, "PCIE Bar index");
MODULE_PARM_DESC(gpio_offset, "User-defined GPIO offset value (hex format, e.g, 0x10000)");

static void __iomem *gpio_base;
static struct gpio_chip axi_gpio_pcie_chip;
static u64 bar_start;
static struct platform_device *gpio_platform_device;

/**
 * axi_gpio_pcie_choffset - Calculates the channel offset for a given GPIO pin.
 * @gpio_pin: The GPIO pin number.
 * 
 * This function determines whether the GPIO pin belongs to channel 0 or 1.
 * It returns the appropriate offset for the corresponding channel.
 * 
 * Return:
 * The offset corresponding to the channel of the GPIO pin.
 */
static inline int axi_gpio_pcie_choffset(int gpio_pin)
{
    return (gpio_pin < 32) ? GPIO_CHANNEL0_OFFSET : GPIO_CHANNEL1_OFFSET;
}

/**
 * gpio_readreg - Reads a value from a GPIO register.
 * @base: The base address for the GPIO registers.
 * @gpio_pin: The GPIO pin number.
 * @offset: The GPIO register offset.
 *
 * This function reads a 32-bit value from the specified GPIO register
 * for the given pin.
 *
 * Return:
 * The 32-bit value read from the register.
 */
static inline u32 gpio_readreg(void __iomem *base, int gpio_pin, int offset)
{
    return readl(base + axi_gpio_pcie_choffset(gpio_pin) + offset);
}

/**
 * gpio_writereg - Writes a value to a GPIO register.
 * @base: The base address for the GPIO registers.
 * @gpio_pin: The GPIO pin number.
 * @offset: The GPIO register offset
 * @value: The value to write to the register.
 *
 * This function writes a 32-bit value to the specified GPIO register
 * for the given pin.
 */
static inline void gpio_writereg(void __iomem *base, int gpio_pin, int offset, u32 value)
{
    writel(value, base + axi_gpio_pcie_choffset(gpio_pin) + offset);
}

/**
 * fetch_bar_address - Fetches the BAR address and maps it into memory.
 * @pdev: The platform device structure for the PCIe device.
 *
 * This function retrieves the BAR address for the specified PCIe device
 * and maps it into the kernel's virtual address space.
 *
 * Return:
 * 0 on success, negative error code on failure.
 */
static int fetch_bar_address(void)
{
    struct pci_dev *pdev;
    int err;

    pdev = pci_get_device(vendor_id, device_id, NULL);
    if (!pdev) {
        pr_err("axi_gpio_pcie: PCIe device not found\n");
        return -ENODEV;
    }

    err = pci_enable_device(pdev);
    if (err) {
        pr_err("axi_gpio_pcie: pci_enable_device() failed: %d\n", err);
        pci_dev_put(pdev);
        return err;
    }

    err = pci_request_regions(pdev, "axi_gpio_pcie");
    if (err) {
        pr_err("axi_gpio_pcie: pci_request_regions() failed: %d\n", err);
        pci_disable_device(pdev);
        pci_dev_put(pdev);
        return err;
    }
    bar_start = pci_resource_start(pdev, bar_index);
    if (!bar_start) {
        pr_err("axi_gpio_pcie: BAR%d not available or not enabled\n", bar_index);
        pci_release_regions(pdev);
        pci_disable_device(pdev);
        pci_dev_put(pdev);
        return -ENODEV;
    }

    gpio_base = ioremap(bar_start + gpio_offset, GPIO_SIZE);
    if (!gpio_base) {
        dev_err(&pdev->dev, "axi_gpio_pcie: Failed to map GPIO memory\n");
        pci_release_regions(pdev);
        pci_disable_device(pdev);
        pci_dev_put(pdev);
        return -ENOMEM;
    }
    pci_dev_put(pdev);
    return 0;
}

/**
 * axi_gpio_pcie_get - Reads the value of a GPIO pin.
 * @chip: The GPIO chip structure.
 * @gpio_pin: The GPIO pin number.
 *
 * This function reads the value of the specified GPIO pin. It accesses
 * the GPIO data register and returns the pin's state.
 *
 * Return:
 * The current value (0 or 1) of the GPIO pin.
 */
static int axi_gpio_pcie_get(struct gpio_chip *chip, unsigned gpio_pin)
{
    u32 reg_val;

    // Read the value from the GPIO data register
    reg_val = gpio_readreg(gpio_base, gpio_pin, GPIO_DATA_OFFSET);

    // Extract the bit corresponding to the GPIO pin
    return (reg_val >> (gpio_pin % 32)) & 0x1;
}

/**
 * axi_gpio_pcie_set - Sets the value of a GPIO pin.
 * @chip: The GPIO chip structure.
 * @gpio_pin: The GPIO pin number.
 * @value: The value to write to the pin (0 or 1).
 *
 * This function writes the specified value to the GPIO pin. It writes the
 * value to the GPIO data register.
 */
static void axi_gpio_pcie_set(struct gpio_chip *chip, unsigned gpio_pin, int value)
{
    u32 reg_val;

    // Set the value of the GPIO pin
    reg_val = gpio_readreg(gpio_base, gpio_pin, GPIO_DATA_OFFSET);
    if (value) {
        reg_val |= (1 << (gpio_pin % 32));  // Set the pin high
    } else {
        reg_val &= ~(1 << (gpio_pin % 32));  // Set the pin low
    }
    gpio_writereg(gpio_base, gpio_pin, GPIO_DATA_OFFSET, reg_val);
}

/**
 * axi_gpio_pcie_direction_input - Sets the direction of a GPIO pin to input.
 * @chip: The GPIO chip structure.
 * @gpio_pin: The GPIO pin number.
 *
 * This function configures the specified GPIO pin as an input.
 * It updates the direction register accordingly.
 *
 * Return:
 * 0 on success.
 */
static int axi_gpio_pcie_direction_input(struct gpio_chip *chip, unsigned gpio_pin)
{
    u32 reg_val;

    // Set GPIO direction as input
    reg_val = gpio_readreg(gpio_base, gpio_pin, GPIO_TRI_OFFSET);
    reg_val |= (1 << (gpio_pin % 32));  // Set bit for input
    gpio_writereg(gpio_base, gpio_pin, GPIO_TRI_OFFSET, reg_val);

    return 0;
}

/**
 * axi_gpio_pcie_direction_output - Sets the direction of a GPIO pin to output.
 * @chip: The GPIO chip structure.
 * @gpio_pin: The GPIO pin number.
 * @value: The value to write to the pin (0 or 1).
 *
 * This function configures the specified GPIO pin as an output.
 * It then writes the specified value to the pin's data register.
 *
 * Return:
 * 0 on success.
 */
static int axi_gpio_pcie_direction_output(struct gpio_chip *chip, unsigned gpio_pin, int value)
{
    u32 reg_val;

    // Set GPIO direction as output
    reg_val = gpio_readreg(gpio_base, gpio_pin, GPIO_TRI_OFFSET);
    reg_val &= ~(1 << (gpio_pin % 32));  // Clear bit to set as output
    gpio_writereg(gpio_base, gpio_pin, GPIO_TRI_OFFSET, reg_val);

    // Set the value of the GPIO pin
    axi_gpio_pcie_set(chip, gpio_pin, value);

    return 0;
}

/**
 * gpio_platform_probe - Initializes the GPIO platform driver and adds the GPIO chip.
 * @pdev: The platform device structure.
 *
 * This function is called during the probe phase of the platform driver.
 * It initializes the GPIO platform device and adds the GPIO chip to the system.
 *
 * Return:
 * 0 on success, negative error code on failure.
 */
static int gpio_platform_probe(struct platform_device *pdev)
{
    struct pci_dev *pcidev;
    int ret = fetch_bar_address();
    if (ret) return ret;

    axi_gpio_pcie_chip.label = "axi_gpio_pcie";
    axi_gpio_pcie_chip.owner = THIS_MODULE;
    axi_gpio_pcie_chip.get = axi_gpio_pcie_get;
    axi_gpio_pcie_chip.set = axi_gpio_pcie_set;
    axi_gpio_pcie_chip.direction_input = axi_gpio_pcie_direction_input;
    axi_gpio_pcie_chip.direction_output = axi_gpio_pcie_direction_output;
    axi_gpio_pcie_chip.base = -1;
    axi_gpio_pcie_chip.ngpio = GPIO_MAX_PINS;

    ret = gpiochip_add(&axi_gpio_pcie_chip);
    if (ret) {
        pr_err("axi_gpio_pcie: Failed to register gpiochip\n");

        if (gpio_base) iounmap(gpio_base);
        pcidev = pci_get_device(vendor_id, device_id, NULL);
        if (pcidev) {
            pci_release_regions(pcidev);
            pci_disable_device(pcidev);
            pci_dev_put(pcidev);
        }

        return ret;
    }

    pr_info("axi_gpio_pcie: GPIO driver probed\n");
    return 0;
}

/**
 * gpio_platform_remove - Removes the GPIO platform driver and cleans up resources.
 * @pdev: The platform device structure.
 *
 * This function is called during the remove phase of the platform driver.
 * It removes the GPIO chip and frees any resources associated with the platform device.
 *
 * Return:
 * 0 on success.
 */
static int gpio_platform_remove(struct platform_device *pdev)
{
    struct pci_dev *pcidev;
    gpiochip_remove(&axi_gpio_pcie_chip);
    if (gpio_base) iounmap(gpio_base);

    pcidev = pci_get_device(vendor_id, device_id, NULL);
    if (pcidev) {
        pci_release_regions(pcidev);
        pci_disable_device(pcidev);
        pci_dev_put(pcidev);
    }

    pr_info("axi_gpio_pcie: Driver removed\n");
    return 0;
}

static struct platform_driver gpio_platform_driver = {
    .probe = gpio_platform_probe,
    .remove = gpio_platform_remove,
    .driver = {
        .name = "gpio_platform_device",
        .owner = THIS_MODULE,
    },
};

/**
 * axi_gpio_pcie_driver_init - Initializes the GPIO platform driver.
 *
 * This function is called during module initialization. It registers the
 * GPIO platform driver and allocates a platform device.
 *
 * Return:
 * 0 on success, negative error code on failure.
 */
static int __init axi_gpio_pcie_driver_init(void)
{
    int ret;

    if (vendor_id == 0 || device_id == 0 || bar_index < 0 || gpio_offset < 0) {
        pr_err("axi_gpio_pcie: Invalid or missing module parameters\n");
        pr_err("axi_gpio_pcie: Usage: modprobe axi-gpio-pcie-module vendor_id=0x<vendor> device_id=0x<device> bar_index=<bar(bar_index)> gpio_offset=0x<offset>\n");
        return -EINVAL;
    }

    gpio_platform_device = platform_device_alloc("gpio_platform_device", -1);
    if (!gpio_platform_device)
        return -ENOMEM;

    ret = platform_device_add(gpio_platform_device);
    if(ret) {
        platform_device_put(gpio_platform_device);
        pr_err("axi_gpio_pcie: Failed to add platform device\n");
        return ret;
    }
    ret = platform_driver_register(&gpio_platform_driver);
    if(ret) {
        pr_err("axi_gpio_pcie: Failed to register platform driver\n");
        platform_device_unregister(gpio_platform_device);
        return ret;
    }

    return 0;
}

/**
 * axi_gpio_pcie_driver_exit - Unregisters the GPIO platform driver.
 *
 * This function is called during module exit. It unregisters the platform
 * driver and removes the platform device.
 */
static void __exit axi_gpio_pcie_driver_exit(void)
{
    platform_driver_unregister(&gpio_platform_driver);
    platform_device_unregister(gpio_platform_device);
}

module_init(axi_gpio_pcie_driver_init);
module_exit(axi_gpio_pcie_driver_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Advanced Micro Devices, Inc.");
MODULE_DESCRIPTION("GPIO PCIe Platform Driver for AMD Device");
