// SPDX-License-Identifier: GPL
/*
 * Xilinx pcie gpio driver for rave axi_gpio IP.
 *
 * Copyright 2023 - 2024 Xilinx, Inc.
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/io.h>
#include <linux/gpio.h>
#include <linux/platform_device.h>
#include <linux/pci.h>
#include <linux/moduleparam.h>

/* PCIE Device and Vendor ID Definitions */
#define PCIE_DEVICE_ID_XILINX 0x5700
#define VENDOR_ID_XILINX 0x10ee

/* GPIO Register Offset Defintions */
#define GPIO_DATA_OFFSET 0x00000000
#define GPIO_TRI_OFFSET  0x00000004
#define GPIO_CHANNEL0_OFFSET 0x0
#define GPIO_CHANNEL1_OFFSET 0x8

#define GPIO_MAX_PINS 64

/* Module Parameters: User-defined Offset & Size */
static int gpio_offset = 0x0; // Default offset
static int gpio_size = 0x1000; // Default size (4KB)

module_param(gpio_offset, int, 0644);
MODULE_PARM_DESC(gpio_offset, "User-defined GPIO offset value");

module_param(gpio_size, int, 0644);
MODULE_PARM_DESC(gpio_size, "User-defined GPIO memory size");

static void __iomem *gpio_base;
static struct gpio_chip pcie_gpio_chip;
static u64 bar0_start;
static struct platform_device *gpio_platform_device;

/**
 * pcie_gpio_choffset - Calculates the channel offset for a given GPIO pin.
 * @gpio_pin: The GPIO pin number.
 * 
 * This function determines whether the GPIO pin belongs to channel 0 or 1.
 * It returns the appropriate offset for the corresponding channel.
 * 
 * Return:
 * The offset corresponding to the channel of the GPIO pin.
 */
static inline int pcie_gpio_choffset(int gpio_pin)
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
    return readl(base + pcie_gpio_choffset(gpio_pin) + offset);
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
    writel(value, base + pcie_gpio_choffset(gpio_pin) + offset);
}

/**
 * fetch_bar0_address - Fetches the BAR0 address and maps it into memory.
 * @pdev: The platform device structure for the PCIe device.
 *
 * This function retrieves the BAR0 address for the specified PCIe device
 * and maps it into the kernel's virtual address space.
 *
 * Return:
 * 0 on success, negative error code on failure.
 */
static int fetch_bar0_address(void)
{
    struct pci_dev *pdev = pci_get_device(VENDOR_ID_XILINX, PCIE_DEVICE_ID_XILINX, NULL);
    if (!pdev) {
        dev_err(&pdev->dev, "PCIe device not found\n");
        return -ENODEV;
    }
    bar0_start = pci_resource_start(pdev, 0);
    gpio_base = ioremap(bar0_start + gpio_offset, gpio_size);
    if (!gpio_base) {
        dev_err(&pdev->dev, "Failed to map GPIO memory\n");
        return -ENOMEM;
    }
    return 0;
}

/**
 * pcie_gpio_get - Reads the value of a GPIO pin.
 * @chip: The GPIO chip structure.
 * @gpio_pin: The GPIO pin number.
 *
 * This function reads the value of the specified GPIO pin. It accesses
 * the GPIO data register and returns the pin's state.
 *
 * Return:
 * The current value (0 or 1) of the GPIO pin.
 */
static int pcie_gpio_get(struct gpio_chip *chip, unsigned gpio_pin)
{
    u32 reg_val;
    
    // Read the value from the GPIO data register
    reg_val = gpio_readreg(gpio_base, gpio_pin, GPIO_DATA_OFFSET);
    
    // Extract the bit corresponding to the GPIO pin
    return (reg_val >> (gpio_pin % 32)) & 0x1;
}

/**
 * pcie_gpio_set - Sets the value of a GPIO pin.
 * @chip: The GPIO chip structure.
 * @gpio_pin: The GPIO pin number.
 * @value: The value to write to the pin (0 or 1).
 *
 * This function writes the specified value to the GPIO pin. It writes the
 * value to the GPIO data register.
 */
static void pcie_gpio_set(struct gpio_chip *chip, unsigned gpio_pin, int value)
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
 * pcie_gpio_direction_input - Sets the direction of a GPIO pin to input.
 * @chip: The GPIO chip structure.
 * @gpio_pin: The GPIO pin number.
 *
 * This function configures the specified GPIO pin as an input.
 * It updates the direction register accordingly.
 *
 * Return:
 * 0 on success.
 */
static int pcie_gpio_direction_input(struct gpio_chip *chip, unsigned gpio_pin)
{
    u32 reg_val;

    // Set GPIO direction as input
    reg_val = gpio_readreg(gpio_base, gpio_pin, GPIO_TRI_OFFSET);
    reg_val |= (1 << (gpio_pin % 32));  // Set bit for input
    gpio_writereg(gpio_base, gpio_pin, GPIO_TRI_OFFSET, reg_val);

    return 0;
}

/**
 * pcie_gpio_direction_output - Sets the direction of a GPIO pin to output.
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
static int pcie_gpio_direction_output(struct gpio_chip *chip, unsigned gpio_pin, int value)
{
    u32 reg_val;

    // Set GPIO direction as output
    reg_val = gpio_readreg(gpio_base, gpio_pin, GPIO_TRI_OFFSET);
    reg_val &= ~(1 << (gpio_pin % 32));  // Clear bit to set as output
    gpio_writereg(gpio_base, gpio_pin, GPIO_TRI_OFFSET, reg_val);

    // Set the value of the GPIO pin
    pcie_gpio_set(chip, gpio_pin, value);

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
    int ret = fetch_bar0_address();
    if (ret) return ret;

    pcie_gpio_chip.label = "pcie_gpio";
    pcie_gpio_chip.owner = THIS_MODULE;
    pcie_gpio_chip.get = pcie_gpio_get;
    pcie_gpio_chip.set = pcie_gpio_set;
    pcie_gpio_chip.direction_input = pcie_gpio_direction_input;
    pcie_gpio_chip.direction_output = pcie_gpio_direction_output;
    pcie_gpio_chip.base = -1;
    pcie_gpio_chip.ngpio = GPIO_MAX_PINS;

    return gpiochip_add(&pcie_gpio_chip);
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
    gpiochip_remove(&pcie_gpio_chip);
    if (gpio_base) iounmap(gpio_base);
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
 * pcie_gpio_driver_init - Initializes the GPIO platform driver.
 *
 * This function is called during module initialization. It registers the
 * GPIO platform driver and allocates a platform device.
 *
 * Return:
 * 0 on success, negative error code on failure.
 */
static int __init pcie_gpio_driver_init(void)
{
    gpio_platform_device = platform_device_alloc("gpio_platform_device", -1);
    if (!gpio_platform_device) return -ENOMEM;
    platform_device_add(gpio_platform_device);
    return platform_driver_register(&gpio_platform_driver);
}

/**
 * pcie_gpio_driver_exit - Unregisters the GPIO platform driver.
 *
 * This function is called during module exit. It unregisters the platform
 * driver and removes the platform device.
 */
static void __exit pcie_gpio_driver_exit(void)
{
    platform_driver_unregister(&gpio_platform_driver);
    platform_device_unregister(gpio_platform_device);
}

module_init(pcie_gpio_driver_init);
module_exit(pcie_gpio_driver_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Xilinx, Inc.");
MODULE_DESCRIPTION("PCIe GPIO Platform Driver for Xilinx Device");
