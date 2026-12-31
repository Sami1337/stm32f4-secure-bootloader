"""
Makes the simulated flash as strict as the real one, and cuts the power.

This file runs inside Renode, not on your computer. Renode brings its own Python,
an old one (version 2.7), and lets a script add commands to its Monitor.

Why we need it: the flash model of Renode 1.17.1 accepts every write. The real
chip refuses a write if FLASH_CR is not in program mode, and it cannot turn a 0
back into a 1 without an erase. A driver with such a bug would pass in Renode and
fail on the board. So this file listens to the bus, like a logic analyzer, and
checks every flash operation against RM0090, section 3.6.

New Monitor commands:
    power_cycle                 switch the board off and on, count from zero
    cut_power_in_operation N    the power fails in the middle of operation N
    wear_out_operation N        one bit of the word in operation N goes wrong
    flash_operations            print how many operations ran, or a broken rule
"""

import random

from Antmicro.Renode.Logging.Profiling import MemoryOperation
from System import Array, BitConverter, Byte, UInt32

FLASH, FLASH_SIZE = 0x08000000, 1024 * 1024
COUNTER, COUNTER_SIZE = 0x08008000, 16 * 1024
SLOT_A, SLOT_A_SECTOR, SLOT_SIZE = 0x08040000, 6, 128 * 1024
ERASED = 0xFFFFFFFF

# FLASH_CR and its bits, from RM0090 section 3.9.7.
FLASH_CR = 0x40023C10
PG, SER, STRT, LOCK = 1 << 0, 1 << 1, 1 << 16, 1 << 31


class StrictFlash:
    def __init__(self, machine):
        self.machine = machine
        self.cpu = machine["sysbus.cpu"]
        self.flash = machine["sysbus.flash"]
        self.controller = machine["sysbus.flash_controller"]

        # Listening costs time, so do it only while the bootloader works with the
        # flash. The signature check reads a lot, but it never writes to flash.
        def at(function, action):
            address = machine.SystemBus.GetSymbolAddress(function)
            self.cpu.AddHook(address, lambda cpu, pc: action())

        self.listening = False
        at("flash_erase_sector", lambda: self.listen(True))
        at("version_counter_raise", lambda: self.listen(True))
        at("crypto_ed25519_check", lambda: self.listen(False))

        self.damage = None
        self.power_on()

    def listen(self, on):
        if on != self.listening:
            self.listening = on
            self.cpu.SetHookAtMemoryAccess(self.on_access if on else None)

    # ---- power ----

    def power_cycle(self):
        if self.damage is not None:
            self.damage()
        # Without power, flash keeps its content. RAM wakes up with random bits.
        self.machine["sysbus.sram"].InitWithRandomData()
        self.listen(False)
        self.machine.Reset()
        self.power_on()

    def power_on(self):
        self.content = self.flash.ReadBytes(0, FLASH_SIZE)  # our own copy
        self.control = 0         # the last value that the CPU wrote to FLASH_CR
        self.operations = 0
        self.broken_rule = None
        self.cut_at = None       # cut the power in this operation
        self.damage = None       # what the cut leaves behind
        self.worn_out_at = None  # one bit goes wrong in this operation

    # ---- the bus: Renode calls on_access right after every memory access ----

    def on_access(self, pc, operation, virtual_address, address, width, value):
        if operation in (MemoryOperation.MemoryWrite, MemoryOperation.MemoryIOWrite):
            address, value = int(address), int(value)
            if address == FLASH_CR:
                self.on_control(value)
            elif FLASH <= address < FLASH + FLASH_SIZE:
                self.on_program(address, value, int(width))

    def on_control(self, value):
        self.control = value
        if value & STRT:
            self.rule(not self.is_locked(), "erase while FLASH_CR is locked")
            self.rule(value & SER, "erase without the sector erase bit")
            self.rule((value >> 3) & 0xF == SLOT_A_SECTOR, "erase of a wrong sector")
            old = self.content
            self.content = self.flash.ReadBytes(0, FLASH_SIZE)
            self.operation_done(lambda: self.half_erase(old))

    def on_program(self, address, value, width):
        offset = address - FLASH
        old = BitConverter.ToUInt32(self.content, offset)
        in_slot_a = SLOT_A <= address < SLOT_A + SLOT_SIZE
        in_counter = COUNTER <= address < COUNTER + COUNTER_SIZE
        self.rule(in_slot_a or in_counter, "write outside slot A and the counter")
        self.rule(not self.is_locked(), "write while FLASH_CR is locked")
        self.rule(self.control & PG, "write without the program bit")
        self.rule(width == 4 and (self.control >> 8) & 3 == 2, "PSIZE does not match")
        self.rule(old == ERASED, "write to 0x%08X, which is not erased" % address)
        BitConverter.GetBytes(UInt32(value)).CopyTo(self.content, offset)
        self.operation_done(lambda: self.half_program(offset, value))
        if self.operations == self.worn_out_at:
            self.flash.WriteDoubleWord(offset, value ^ 1)

    def is_locked(self):
        return self.controller.ReadDoubleWord(FLASH_CR & 0xFF) & LOCK != 0

    def rule(self, kept, text):
        if not kept and self.broken_rule is None:
            self.broken_rule = "BROKEN RULE in operation %d: %s" % (self.operations + 1, text)

    def operation_done(self, damage):
        self.operations += 1
        if self.operations == self.cut_at:
            self.damage = damage
            self.cpu.IsHalted = True

    # ---- what a power cut in the middle of an operation leaves behind ----

    def half_erase(self, old):
        """An erase turns bits into 1. Only some of them got there."""
        start = SLOT_A - FLASH
        half = [byte | random.getrandbits(8) for byte in old[start:start + SLOT_SIZE]]
        self.flash.WriteBytes(start, Array[Byte](half))

    def half_program(self, offset, value):
        """Programming turns bits into 0. Only some of them got there."""
        self.flash.WriteDoubleWord(offset, value | random.getrandbits(32))


random.seed(1)  # the same "random" damage in every run
strict_flash = StrictFlash(self.Machine)


def mc_power_cycle():
    strict_flash.power_cycle()


def mc_cut_power_in_operation(number):
    strict_flash.cut_at = int(number)


def mc_wear_out_operation(number):
    strict_flash.worn_out_at = int(number)


def mc_flash_operations():
    print strict_flash.broken_rule or strict_flash.operations
