# PCIE-GPIO


	• Identified and enabled the PCIe device with the xilinx vendor and device IDs for the accelerator.
	• Mapped the device GPIO memory region BAR0 into kernel space for register access.
	• Set up GPIO functionalities like input/output direction and read/write operations using the mapped memory region and relevant control registers.
	• Registered the GPIO chip to manage the functionality through user space interface like sysfs and gpiod.
        • Added remove/cleanup functions
  
