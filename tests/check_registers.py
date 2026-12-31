#!/usr/bin/env python3
"""
Compare every register in common/stm32f407.h with the SVD file of the chip.

An SVD file is the register part of the reference manual in a form that programs
can read. It comes from ST, and debuggers use it to show registers by name. This
test makes "never invent a register name" a rule that the computer checks.
"""

import re
import sys
import xml.etree.ElementTree as ElementTree

HEADER = "common/stm32f407.h"
SVD = ".tools/STM32F407.svd"

# The three kinds of lines in our header, for example:
#   #define USART2_SR            REG32(0x40004400)      a register
#   #define USART_SR_TXE         (1u << 7)              one bit of a register
#   #define FLASH_CR_SNB_Pos     3                      the lowest bit of a field
REGISTER = re.compile(r"#define (\w+)\s+REG32\((0x\w+)\)")
BIT = re.compile(r"#define (\w+)\s+\(1u << (\d+)\)")
POSITION = re.compile(r"#define (\w+)_Pos\s+(\d+)")

NOT_REGISTERS = {"STM32F407_H", "REG32"}


def number(element, tag):
    return int(element.findtext(tag), 0)


def read_svd(path):
    """Return {"USART2_SR": address} and {"USART2_SR_TXE": lowest bit}."""
    peripherals = {p.findtext("name"): p for p in ElementTree.parse(path).iter("peripheral")}
    registers, fields = {}, {}
    for name, peripheral in peripherals.items():
        base = number(peripheral, "baseAddress")
        # GPIOD has the same registers as GPIOI. The SVD file lists them only once.
        original = peripherals[peripheral.get("derivedFrom", name)]
        for register in original.iter("register"):
            full_name = f"{name}_{register.findtext('name')}"
            registers[full_name] = base + number(register, "addressOffset")
            for field in register.iter("field"):
                fields[f"{full_name}_{field.findtext('name')}"] = number(field, "bitOffset")
    return registers, fields


def family_name(name):
    """
    All GPIO ports have the same bits, and so do all USARTs. That is why ST names
    a bit without the port: USART2_SR_TXE is written USART_SR_TXE.
    """
    return re.sub(r"^(GPIO|USART)[A-K0-9]_", r"\1_", name)


def main():
    registers, fields = read_svd(SVD)
    family_fields = {family_name(name): bit for name, bit in fields.items()}

    checked, errors = 0, []
    for line in open(HEADER, encoding="utf-8"):
        if not line.startswith("#define") or line.split()[1].split("(")[0] in NOT_REGISTERS:
            continue
        if match := REGISTER.match(line):
            official = registers.get(match[1])
        elif match := POSITION.match(line) or BIT.match(line):
            official = family_fields.get(match[1])
        else:
            errors.append(f"cannot understand: {line.strip()}")
            continue
        checked += 1
        if official is None:
            errors.append(f"{match[1]} does not exist in the SVD file")
        elif official != int(match[2], 0):
            errors.append(f"{match[1]} is {match[2]} here, but {official} ({official:#x}) in the SVD file")

    if errors or checked == 0:
        sys.exit("\n".join([f"{HEADER} is wrong:"] + errors))
    print(f"{HEADER}: all {checked} names and numbers match the SVD file")


if __name__ == "__main__":
    main()
