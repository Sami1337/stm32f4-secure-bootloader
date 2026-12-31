# Secure bootloader for the STM32F4 Discovery

![tests](../../actions/workflows/tests.yml/badge.svg)

A bootloader in C that starts only firmware it can trust, and that survives a power cut at any moment of an update. Everything runs in the simulator [Renode](https://renode.io), so you need no hardware.

> **This project was built with Claude, the AI assistant from Anthropic.** I set the goals, the security rules and the list of attacks. Claude wrote the code, the tests and the documents. I publish it because I can explain every file: see [LEARN.md](LEARN.md).

## How it decides

```mermaid
flowchart TD
    reset([Reset]) --> checkA[Check slot A]
    checkA --> checkB{{Is slot B good and newer?}}
    checkB -- yes --> copy[Copy slot B to slot A]
    copy --> again[Check slot A again]
    again --> good{{Is slot A good?}}
    checkB -- no --> good
    good -- yes --> raise[Raise the version counter]
    raise --> app([Start the app])
    good -- no --> stop([Stop, red LED on])
    copy -. power cut .-> reset
```

A slot is good if its image has a correct signature and a version that is still allowed. If slot A is broken, slot B does not have to be newer.

* **Signature.** Every image carries an Ed25519 signature. The bootloader knows only the public key, and a public key can check but not sign.
* **Two slots.** Slot A holds the firmware that runs. Slot B holds the new firmware that waits.
* **Version counter.** A list in flash remembers the highest version that ever ran. An older version is refused, even if its signature is perfect.
* **Power cut.** The bootloader never changes slot B. If the power fails while it rewrites slot A, the next start makes the copy again.

## Run it

Three commands, in the folder of this project, on Ubuntu 24.04:

```sh
sudo apt install -y --no-install-recommends make curl python3-venv gcc-arm-none-eabi libnewlib-arm-none-eabi
make setup
make test
```

`make setup` downloads the portable Renode 1.17.1 into the folder `.tools/`. It installs nothing in your system. `make test` builds everything and runs all tests in about 4 minutes. To watch an update and two attacks in your terminal, run `make demo`.

On a Mac with Apple Silicon, the first command is `brew install --cask gcc-arm-embedded`. The setup script is ready for it, but this way is not tested yet.

## What the tests show

GitHub Actions runs all of them after every push.

| What goes wrong | What the board does |
|---|---|
| One bit of the new image is changed, at 43 different places | Refuses it. Version 1 keeps running. |
| The image is signed with a wrong key | Refuses it. Version 1 keeps running. |
| An old version with a perfect signature comes back | Refuses it. Version 2 keeps running. |
| The header is damaged in 10 different ways | Refuses it. Version 1 keeps running. |
| The power fails in the middle of a flash operation. An update has 392 of them, and the test cuts the power in every single one. | The next start finishes the update. Version 2 runs. |
| No slot holds an image that can be trusted | Stops, with the red LED on. |

Renode's flash model is more friendly than real flash. So [tests/strict_flash.py](tests/strict_flash.py) watches the bus and enforces the rules of the real chip. Another test compares every register name in the code with the official register list of the chip.

## Limits

* **No real board yet.** Everything here ran only in the simulator.
* **The chip is not locked.** A real product must also set the option bytes: read protection (RDP) closes the debug port, and write protection (nWRP) protects the bootloader itself.
* **The counter trusts the app.** If an attacker can run code inside the app, that code can erase the counter. The one time programmable (OTP) bytes of the chip would be stronger.
* **No way back.** The new version replaces the old one. If a signed version has a bug, you need a newer version to fix it.
* **No protection against voltage glitches, and the firmware is not encrypted.**
* **The transport is not included.** How an image reaches slot B (USB, radio, serial port) is a different project. The tests write it into flash directly.

## License

[MIT](LICENSE). The signature check comes from [Monocypher 4.0.3](https://monocypher.org), which has its [own license](third_party/monocypher/LICENCE.md).
