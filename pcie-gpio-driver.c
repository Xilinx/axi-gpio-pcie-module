#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/pci.h>
#include <linux/io.h>
#include <linux/gpio.h>

#define VENDOR_ID_XILINX  0x10ee 
#define DEVICE_ID_XILINX  0x5700

// Define the GPIO register offsets
#define GPIO1_DATA_OFFSET  0x00000000  
#define GPIO1_TRI_OFFSET   0x00000004  
#define GPIO2_DATA_OFFSET  0x00000008  
#define GPIO2_TRI_OFFSET   0x0000000C 

static void __iomem *gpio_base;  // Shared base address for GPIO region
static struct gpio_chip pcie_gpio_chip;
static struct pci_dev *pdev;

// This function reads the specified signal of the GPIO device.
static int pcie_gpio_get(struct gpio_chip *chip, unsigned offset)
{
    u32 value = 0;

    if (offset < 32) { 
        value = readl(gpio_base + GPIO1_DATA_OFFSET);
    } else {
        value = readl(gpio_base + GPIO2_DATA_OFFSET);
    }

    pr_info("GPIO %d read value: %d\n", offset, value);
    return (value >> (offset % 32)) & 0x1; 
}

// This function sets the specified signal of the GPIO device.
static void pcie_gpio_set(struct gpio_chip *chip, unsigned offset, int value)
{
    u32 reg_value = 0;

    if (offset < 32) {
        reg_value = readl(gpio_base + GPIO1_DATA_OFFSET);
        if (value)
            reg_value |= (1 << (offset % 32)); 
        else
            reg_value &= ~(1 << (offset % 32));
        writel(reg_value, gpio_base + GPIO1_DATA_OFFSET);  
    } else { 
        reg_value = readl(gpio_base + GPIO2_DATA_OFFSET);
        if (value)
            reg_value |= (1 << (offset % 32));
        else
            reg_value &= ~(1 << (offset % 32)); 
        writel(reg_value, gpio_base + GPIO2_DATA_OFFSET);
    }

    wmb();  // For syncing memory after writing
    pr_info("GPIO %d set value: %d\n", offset, value);
}

// This function sets the specified signal direction to input 
static int pcie_gpio_direction_input(struct gpio_chip *chip, unsigned offset)
{
    u32 reg_value = 0;

    if (offset < 32) {
        reg_value = readl(gpio_base + GPIO1_TRI_OFFSET);
        reg_value |= (1 << (offset % 32));  // Set the bit in GPIO_TRI register to configure as input
        writel(reg_value, gpio_base + GPIO1_TRI_OFFSET);
    } else {
        reg_value = readl(gpio_base + GPIO2_TRI_OFFSET);
        reg_value |= (1 << (offset % 32));  // Set the bit in GPIO2_TRI register to configure as input
        writel(reg_value, gpio_base + GPIO2_TRI_OFFSET);
    }

    wmb();  // For syncing memory after writing
    pr_info("GPIO %d set to input\n", offset);
    return 0;
}

// This function sets the specified signal direction to output
static int pcie_gpio_direction_output(struct gpio_chip *chip, unsigned offset, int value)
{
    u32 reg_value = 0;
    value = 0 //Planning to use this later

    if (offset < 32) {
        reg_value = readl(gpio_base + GPIO1_TRI_OFFSET);
        reg_value &= ~(1 << (offset % 32));  // Clear the bit in GPIO_TRI register to configure as output
        writel(reg_value, gpio_base + GPIO1_TRI_OFFSET);
    } else {
        reg_value = readl(gpio_base + GPIO2_TRI_OFFSET);
        reg_value &= ~(1 << (offset % 32));  // Clear the bit in GPIO2_TRI register to configure as output
        writel(reg_value, gpio_base + GPIO2_TRI_OFFSET);
    }

    wmb();  // For syncing memory after writing
    pr_info("GPIO %d set to output\n", offset);
    return 0;
}

// Probe function is called when the PCIe device is detected
static int pcie_gpio_probe(struct pci_dev *pdev, const struct pci_device_id *id)
{
    u32 bar0_start, bar0_len;
    void __iomem *mem_base;

    pr_info("PCIE GPIO Driver Probe function called\n");

    // Enable PCI device - kernel func
    if (pci_enable_device(pdev)) {
        pr_err("Failed to enable PCI device\n");
        return -EIO;
    }

    // Dynamically obtain base address of BAR0 where GPIO regs are mapped on x86
    bar0_start = pci_resource_start(pdev, 0);
    bar0_len = pci_resource_len(pdev, 0);

    pr_info("BAR0 Start (Physical Address): 0x%lx, Length: 0x%lx\n", bar0_start, bar0_len);

    // Mapping the memory region to kernel space
    mem_base = ioremap(bar0_start, 0x100000);  // Map the BAR0 region, currently only mapping 1MB sufficient for GPIO verification
    if (!mem_base) {
        pr_err("Failed to map memory\n");
        return -ENOMEM;
    }

    pr_info("Memory mapped at virtual address: 0x%p\n", mem_base);

    gpio_base = mem_base;  // base address for GPIO registers

    // Set up the GPIO chip
    pcie_gpio_chip.label = "pcie_gpio";
    pcie_gpio_chip.owner = THIS_MODULE;
    pcie_gpio_chip.get = pcie_gpio_get;
    pcie_gpio_chip.set = pcie_gpio_set;
    pcie_gpio_chip.direction_input = pcie_gpio_direction_input;
    pcie_gpio_chip.direction_output = pcie_gpio_direction_output;
    pcie_gpio_chip.base = -1;  // To obtain base dynamically
    pcie_gpio_chip.ngpio = 64; // 64 GPIO pins (32 per GPIO channel)

    // Register the GPIO chip
    if (gpiochip_add(&pcie_gpio_chip)) {
        pr_err("Failed to add GPIO chip\n");
        iounmap(mem_base);
        return -EINVAL;
    }

    pr_info("GPIO chip registered successfully\n");
    return 0;
}

// Remove function
static void pcie_gpio_remove(struct pci_dev *pdev)
{
    pr_info("PCIE GPIO Driver Remove function called\n");

    // Remove chip registered
    gpiochip_remove(&pcie_gpio_chip);

    // Unmap memory
    if (gpio_base) {
        iounmap(gpio_base);
        gpio_base = NULL;
    }

    // Disable the PCIe device
    pci_disable_device(pdev);
}

static const struct pci_device_id pcie_gpio_ids[] = {
    { PCI_DEVICE(VENDOR_ID_XILINX, DEVICE_ID_XILINX) },
    { 0, }
};

static struct pci_driver pcie_gpio_driver = {
    .name = "pcie_gpio_driver",
    .id_table = pcie_gpio_ids,
    .probe = pcie_gpio_probe,
    .remove = pcie_gpio_remove,
};

static int __init pcie_gpio_driver_init(void)
{
    pr_info("PCIE GPIO Driver Initialized\n");
    return pci_register_driver(&pcie_gpio_driver);
}

static void __exit pcie_gpio_driver_exit(void)
{
    pr_info("PCIE GPIO Driver Exited\n");
    pci_unregister_driver(&pcie_gpio_driver);
}

module_init(pcie_gpio_driver_init);
module_exit(pcie_gpio_driver_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Xilinx, Inc.");
MODULE_DESCRIPTION("PCIe GPIO Driver for Xilinx Device");
