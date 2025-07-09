# SPDX-License-Identifier: GPL-2.0
# Copyright (C) 2025 Advanced Micro Devices, Inc. All rights reserved.

"""
AMD GPIO control test application.
"""

from periphery import GPIO
import time

def gpio_write(chip, offset, value):
    """
    Writes a value ('0' or '1') to the given GPIO pin at a specific offset in Channel 2.

    Args:
            chip: The GPIO chip device path
            offset: The GPIO pin number
            value: The value to be written
    """
    try:
        gpio_out = GPIO(chip, offset, "out")
        gpio_out.write(bool(value))
        gpio_out.close()
    except Exception as e:
        print(f"Error writing to pin {offset}: {e}")

def gpio_read(chip, offset):
    """
    Reads the value of a given GPIO pin at a specific offset in Channel 1.

    Args:
            chip: The GPIO chip device path 
            offset: The GPIO pin number

    Returns:
            int: The value read from the GPIO pin ('0' or '1')
    """
    try:
        gpio_in = GPIO(chip, offset, "in")
        read_val = int(gpio_in.read())
        gpio_in.close()
        return read_val
    except Exception as e:
        print(f"Error reading from pin {offset}: {e}")
        return -1 

def write_hex_input_to_channel2(hex_value, chip):
    """
    Applies a 32-bit hexadecimal input value to Channel 2 by setting the corresponding GPIO pins.

    Args:
            hex_value: The 32-bit hexadecimal value to be applied to Channel 2
            chip: The GPIO chip device path 
    """

    if hex_value < 0 or hex_value > 0xFFFFFFFF:
        print("Please enter a valid 32-bit hexadecimal value (between 0x0 and 0xFFFFFFFF).")
        return

    for i in range(32):
        bit_value = (hex_value >> i) & 1  # Extract each bit from the 32-bit value
        gpio_write(chip, 32 + i, bit_value)  # Write the bit to the corresponding pin in Channel 2

def read_gpio_channels(chip):
    """
    Reads the current values of Channel 1 and Channel 2 and prints them in hexadecimal format.

    Args:
            chip: The GPIO chip device path

    Returns:
            tuple: Channel 1 and Channel 2 values as 32-bit integers
    """
    channel1_value = 0
    for i in range(32):
        value = gpio_read(chip, i)
        if value == 1:
            channel1_value |= (1 << i)  # Set the corresponding bit in the value

    channel2_value = 0
    for i in range(32):
        value = gpio_read(chip, 32 + i)
        if value == 1:
            channel2_value |= (1 << i)  # Set the corresponding bit in the value

    print(f"\nChannel 1 (input pins 0-31) state:  {hex(channel1_value)}")
    print(f"Channel 2 (output pins 32-63) state: {hex(channel2_value)}")
    
    return channel1_value, channel2_value

def main():
    """
    Main function to interact with the GPIO pins. It allows the user to input a 32-bit
    hexadecimal value and apply/write it to Channel 2 or read the current states of Channel 1 and Channel 2.
    """
    GPIO_CHIP = '/dev/gpiochip1'  # PCIE GPIO chip device path
    
    print("GPIO Setup: ")
    print("Channel 1: Configured as input pins (pins 0-31)")
    print("Channel 2: Configured as output pins (pins 32-63)")
    print("Channel 1 and Channel 2 are connected in a loopback configuration.")
    
    while True:
        user_input = input("\nEnter a 32-bit hex value (excluding 0x00000000 and 0xFFFFFFFF, e.g., 0x12345678) or 'q' to quit: ")

        if user_input.lower() == 'q':
            print("Exiting application.")
            break

        try:
            value = int(user_input, 16)

            # Reject all 0x00000000 or 0xFFFFFFFF inputs explicitly
            if value == 0x00000000 or value == 0xFFFFFFFF:
                print("Error: 0xFFFFFFFF and 0x00000000 are reserved/test-invalid values.")
                continue

            write_hex_input_to_channel2(value, GPIO_CHIP)  # Apply the input value to Channel 2

            # Read and display the new values from Channel 1 and Channel 2
            channel1_value, channel2_value = read_gpio_channels(GPIO_CHIP)
            
            # Check for Invalid readback
            if channel1_value == 0xFFFFFFFF or channel1_value == 0x00000000:
                print(f"Loopback failed! Invalid readback value from Channel 1: {hex(channel1_value)}")
                print(f"Written value: {hex(value)}")
                print("Exiting test due to invalid readback")
                break

            # Verify loopback success - check if Channel 1 reads the same value as Channel 2
            if channel1_value != channel2_value:
                print(f"Loopback failed: {hex(channel1_value)} does not match {hex(channel2_value)}")
            else:               
                print(f"Loopback verified successfully!")

        except ValueError:
            print("Invalid input. Please enter a valid 32-bit hexadecimal value.")

if __name__ == "__main__":
    main()