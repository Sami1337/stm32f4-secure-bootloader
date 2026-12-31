#!/usr/bin/env python3
"""
Make signing keys and sign firmware images.

  sign.py keygen KEY.pem                           make a new private key
  sign.py pubkey KEY.pem public_key.h              write its public key as C code
  sign.py sign KEY.pem app.bin app.img --version 2

The private key signs. Whoever has it can make firmware for every board, so it
never leaves this computer, and git ignores it. The public key can only check a
signature. It is built into the bootloader, and it is not a secret.
"""

import argparse
import os
import struct
import sys
from pathlib import Path

from cryptography.hazmat.primitives import serialization
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey

# The image format. bootloader/image.h and common/memory_map.h say the same.
MAGIC = b"SFW1"
SIGNATURE_SIZE = 64
HEADER_SIZE = 512
SLOT_SIZE = 128 * 1024
MAX_FIRMWARE_SIZE = SLOT_SIZE - HEADER_SIZE

# Erased flash reads as 0xFF, so 0xFF is the natural filler.
FILLER = b"\xff"

# The bootloader computes version + 1. This limit keeps that from wrapping to 0.
MAX_VERSION = 0xFFFFFFFE


def load_key(path):
    return serialization.load_pem_private_key(path.read_bytes(), password=None)


def keygen(args):
    pem = Ed25519PrivateKey.generate().private_bytes(
        serialization.Encoding.PEM,
        serialization.PrivateFormat.PKCS8,
        serialization.NoEncryption(),
    )
    args.key.parent.mkdir(parents=True, exist_ok=True)
    # O_EXCL: fail if the file exists, so a key is never overwritten by mistake.
    # 0o600: only you can read the file.
    descriptor = os.open(args.key, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
    with os.fdopen(descriptor, "wb") as file:
        file.write(pem)


def pubkey(args):
    raw = load_key(args.key).public_key().public_bytes(
        serialization.Encoding.Raw, serialization.PublicFormat.Raw
    )
    numbers = ", ".join(f"0x{byte:02x}" for byte in raw)
    args.header.write_text(
        "/* Made by tools/sign.py. Do not edit. */\n"
        "#include <stdint.h>\n"
        f"static const uint8_t PUBLIC_KEY[{len(raw)}] = {{ {numbers} }};\n"
    )


def build_image(key, firmware, version):
    """Return signature + header + firmware, ready to be written to a slot."""
    if not 1 <= version <= MAX_VERSION:
        raise ValueError(f"the version must be between 1 and {MAX_VERSION}")
    if not firmware:
        raise ValueError("the firmware file is empty")

    # The bootloader copies 4 bytes at a time, so fill up to a multiple of 4.
    firmware += FILLER * (-len(firmware) % 4)
    if len(firmware) > MAX_FIRMWARE_SIZE:
        raise ValueError(f"the firmware does not fit, the limit is {MAX_FIRMWARE_SIZE} bytes")

    # "<II" means two 32 bit numbers, low byte first, like the Cortex-M4.
    header = MAGIC + struct.pack("<II", version, len(firmware))
    header = header.ljust(HEADER_SIZE - SIGNATURE_SIZE, FILLER)

    signed_bytes = header + firmware
    return key.sign(signed_bytes) + signed_bytes


def sign(args):
    image = build_image(load_key(args.key), args.firmware.read_bytes(), args.version)
    args.image.write_bytes(image)
    print(f"{args.image}: version {args.version}, {len(image)} bytes")


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    commands = parser.add_subparsers(required=True)

    command = commands.add_parser("keygen", help="make a new private key")
    command.add_argument("key", type=Path)
    command.set_defaults(run=keygen)

    command = commands.add_parser("pubkey", help="write the public key as C code")
    command.add_argument("key", type=Path)
    command.add_argument("header", type=Path)
    command.set_defaults(run=pubkey)

    command = commands.add_parser("sign", help="sign a firmware file")
    command.add_argument("key", type=Path)
    command.add_argument("firmware", type=Path)
    command.add_argument("image", type=Path)
    command.add_argument("--version", type=int, required=True)
    command.set_defaults(run=sign)

    args = parser.parse_args()
    try:
        args.run(args)
    except (OSError, ValueError) as error:
        sys.exit(f"sign.py: {error}")


if __name__ == "__main__":
    main()
