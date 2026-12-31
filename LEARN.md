# LEARN: every file, explained

For every file you find three things here: what it does, why it exists, and 5 interview questions with answers. A `.c` file and its `.h` file are one module, so they share one section. The order is the best order to read the code.

**Where the numbers come from.** RM0090 is ST's reference manual of the chip (Rev 23). DS8626 is its datasheet. PM0214 is ST's manual of the Cortex-M4 core. UM1472 is the manual of the board. "Measured" means: measured in Renode or read from the built file, with GCC 13.2 from Ubuntu 24.04. Another compiler makes other sizes, and that is normal.

## Words you need first

| Word | Meaning |
|---|---|
| Flash | Memory that keeps its content without power. The program lives here. |
| RAM | Fast memory that forgets everything without power. |
| Sector | The smallest piece of flash that can be erased. On this chip 16, 64 or 128 KB. |
| Image | One file with a header and the firmware behind it. |
| Slot | A place in flash for one image. Here 128 KB, exactly one sector. |
| Bootloader | A small program that runs first after every reset and starts the real program. |
| Hash | A fingerprint of data. Change one bit, and the fingerprint is completely different. |
| Private key | A secret number that can sign. It stays on your computer. |
| Public key | A matching number that can only check. It is built into the bootloader. |
| Signature | 64 bytes that prove two things: the owner of the private key signed this data, and nobody changed it since. |
| Register | An address where every bit is a switch or a lamp of the hardware. |
| Vector table | A list at the start of a program: first the stack pointer, then the address of the function for every exception. |

## The whole story: one update, step by step

This is what happens when version 1 runs and version 2 waits in slot B.

1. The CPU reads two words at the start of flash: the stack pointer at `0x08000000`, and the address of `Reset_Handler` at `0x08000004`. It jumps there.
2. `startup.c` prepares the RAM and calls `main()` of the bootloader.
3. `main()` reads the version counter. It says 1, so nothing older than version 1 may run.
4. It checks slot A at `0x08040000`: magic number, size, version, signature. The signature check takes 1.8 million instructions (measured). At 16 MHz that is about 0.1 seconds.
5. It checks slot B at `0x08060000` in the same way. The image there must be version 2 or higher. It is.
6. It erases slot A and copies 1556 bytes, which is 389 words of 4 bytes.
7. It checks slot A again, as if it had never seen it.
8. It adds a record "2" to the version counter. From now on version 1 is refused.
9. It points the register `SCB_VTOR` to the vector table of the app at `0x08040200`, loads the stack pointer of the app and jumps to it.

In step 6 and step 8 the power may fail at any moment. Then the story starts again at step 1, and it still ends well.

---

## 1. `README.md` and `LEARN.md`

**What they do.** The README is the first page that a visitor sees: what the project is, one diagram, three commands, the tests and the limits. This file is the long version for people who want to understand the code.

**Why they exist.** Most visitors decide in half a minute if they read on. The list of limits is there on purpose. In security, hiding a weakness is worse than having one.

**Interview questions**

1. **Explain the project in 30 seconds.**
   It is a bootloader for the STM32F407. It runs first after every reset. It starts the app only if the app has a correct Ed25519 signature and is not older than the newest version that ever ran. An update waits in a second slot, and the bootloader copies it over the first one. The tests run in a simulator. They cut the power in the middle of each of the 392 flash operations of an update, and the board always comes back.

2. **It says "built with Claude". What was your part?**
   Answer this one honestly, in your own words. The facts: you set the goals, the security rules and the attacks. Claude wrote the code, the tests and the documents. Your proof is that you can explain any line, and that you can change something live. Before an interview, change something yourself and know why it still works.

3. **What is the chain of trust in this project?**
   A chain of trust means: each program checks the next one before it runs. Here the bootloader checks the app. But nobody checks the bootloader. It is the root of trust, and the hardware must protect it. On a product that means write protection for its sectors and a closed debug port. This project does not set those yet.

4. **What is the biggest weakness of the design?**
   There is no way back. The new version replaces the old one. If version 2 has a correct signature but crashes, only a newer version can save the board. The open source bootloader MCUboot has a mode for this: it starts the new version as a test, and goes back if the new version does not confirm that it works.

5. **You had no board. How much is your result worth?**
   Renode runs the same machine code that would run on the chip, so the logic is really tested. It does not test time and electricity: how long an erase takes, or how the voltage falls during a power cut. The next step is the real board.

---

## 2. `common/memory_map.h`

**What it does.** It is one list of addresses: bootloader, version counter, slot A, slot B, header size and RAM.

**Why it exists.** Two different programs need these numbers. The C code jumps to an address, and the linker puts the app at that address. If the two disagree by one byte, the board crashes. So the numbers exist only once, and both include this file.

**Interview questions**

1. **Why is a slot exactly one sector?**
   Flash can be erased only in whole sectors. If a slot shared a sector with something else, erasing the slot would destroy that too. With one slot per sector, one erase command clears one slot and nothing more.

2. **The header needs 76 bytes. Why is it 512 bytes long?**
   Because of the firmware behind it. The firmware starts with its vector table, and the CPU wants that table at a multiple of 512 (PM0214, 4.4.4). The reason for 512: this chip has 16 core entries and 82 interrupts, so 98 entries of 4 bytes, together 392 bytes. The next power of two is 512. (An update also has 392 flash operations. That is only chance.)

3. **Why does the version counter have its own sector?**
   The counter must survive every update, and slot A is erased in every update. If they shared a sector, each update would also erase the counter.

4. **Sectors 4 and 5 are free, but you use 6 and 7. Why?**
   Renode 1.17.1 has a mistake there. It erases only 16 KB of sector 4, but the real sector has 64 KB. It erases 64 KB of sector 5, but the real one has 128 KB (RM0090, table 5). A test in those sectors would show something that the real chip does not do. So the project uses sectors where the simulator and the chip agree.

5. **The firmware grows to 200 KB. What do you change?**
   Each slot needs two sectors: 6 and 7 for slot A, 8 and 9 for slot B. So the addresses and `SLOT_SIZE` change here, and `install_update()` must erase two sectors. `sign.py` and the tests know the size too, because Python and Robot Framework cannot read a C header. The weak side of this design is exactly that: these files have to be changed by hand.

---

## 3. `common/stm32f407.h`

**What it does.** It gives names to 17 hardware registers and to 27 bits and fields inside them. Nothing more, because the project uses nothing more.

**Why it exists.** ST has an official header with more than 15000 lines. This one has 79, so you can explain every line. A test compares each name and number with the official SVD file of the chip.

**Interview questions**

1. **Explain `*(volatile uint32_t *)0x40023C10` piece by piece.**
   `0x40023C10` is only a number. `(volatile uint32_t *)` says: treat this number as the address of a 32 bit value that can change by itself. The `*` in front says: go to that address and use the value there. So the whole thing behaves like a variable that lives inside the hardware.

2. **What goes wrong without `volatile`?**
   Take `while (FLASH_SR & FLASH_SR_BSY) {}`. Nothing in the loop changes the value, so the compiler may read it once and never again. Then the loop ends at once or never. `volatile` forces a real read in every round.

3. **Why can C talk to hardware through an address?**
   This is called memory mapped I/O. The CPU has one bus for everything. An address in flash goes to the flash, and an address like `0x40004404` goes to the USART. For the CPU both are the same load and store instructions.

4. **Why `1u << 31` and not `1 << 31`?**
   A plain `1` is a signed 32 bit number, and bit 31 is its sign bit. Shifting a 1 into the sign bit is undefined behavior in C, so the compiler may do anything. `1u` is unsigned, and there the shift is fine.

5. **What does `_Pos` mean, and why do some names have it?**
   Some settings need more than one bit. `SNB` in `FLASH_CR` holds a sector number in 4 bits, starting at bit 3. `FLASH_CR_SNB_Pos` is that 3. So `6 << FLASH_CR_SNB_Pos` means sector 6. ST uses the same names.

---

## 4. `common/board.h` and `common/board.c`

**What they do.** They turn on the clocks, set up the serial port on pin PA2 and the two LEDs, and offer a few small functions: print a text, print a number, toggle the green LED, turn on the red LED.

**Why they exist.** Both programs need messages. The tests read these messages to see what the board decided. The serial port only sends. The receiver stays off, so nobody can send data into the bootloader.

**Interview questions**

1. **Calculate the baud rate register for 115200 baud at 16 MHz.**
   BRR = clock / baud = 16000000 / 115200 = 138.9, so 139. The real speed is 16000000 / 139 = 115108 baud. The error is 0.08 percent, and a serial port can live with a few percent.

2. **You forget to turn on the clock of a GPIO port. What do you see?**
   Nothing, and that is the problem. Writes to the port are lost, reads give 0, and there is no error. When a peripheral does not react at all, check its clock bit in the RCC first.

3. **Why does the code read `GPIOA_MODER` before it writes it?**
   The register holds the mode of all 16 pins of port A. PA13 and PA14 are the debug pins. A plain write would change them too, and the debugger would lose the chip. Reading, changing 2 bits and writing back keeps the other 30 bits.

4. **What is the difference between the flags TXE and TC?**
   TXE means: there is room for the next byte. The byte before may still be on its way out. TC means: the last bit has left the pin. `print()` waits for TXE, which is faster. Before the jump the bootloader waits for TC, because the app sets up the same port again and could cut the last letter.

5. **Why no interrupts and no DMA for printing?**
   A line of 50 letters takes 50 * 10 bits / 115200 = 4.3 ms. For a few lines at the start that is fine. And a bootloader that never turns on an interrupt does not have to turn one off before the jump. Simple code is easier to trust.

---

## 5. `common/startup.c`

**What it does.** It holds the vector table and `Reset_Handler`, the first function after a reset. `Reset_Handler` copies the start values of global variables from flash to RAM, sets all other globals to zero and calls `main()`.

**Why it exists.** C makes promises: a global with a start value has that value, and every other global is 0. Without power RAM keeps nothing, so somebody has to prepare it before `main()` runs. The bootloader and the app both need this, so they share the file.

**Interview questions**

1. **What does a Cortex-M4 do in the first moment after reset?**
   It loads the word at address 0 into the stack pointer and the word at address 4 into the program counter. On the STM32 the flash at `0x08000000` also appears at address 0, if the pin BOOT0 is low. So these two words are the start of the bootloader. No code runs before that.

2. **Why must `.data` be copied?**
   A global like `next_report = 4` needs two homes. Its start value must survive without power, so it is stored in flash. But the program changes it, so it must live in RAM. The copy at the start connects the two.

3. **RAM is often 0 after power on. Why clear `.bss` anyway?**
   "Often" is not a promise. Real RAM wakes up with random bits. The tests fill it with random data at every power cycle. Remove the loop that clears `.bss`, and the test "The App Works After The Jump" fails.

4. **What does `weak` do in this file?**
   The file has a weak `SysTick_Handler` that ends in `Fault_Handler`. Weak means: use this one only if nobody else has a function with the same name. The app has its own, so the linker takes that one. The bootloader has none, so an unexpected interrupt stops it safely.

5. **`Fault_Handler` is an endless loop. Is that good enough?**
   For this project yes: standing still means that no unchecked code runs, and a debugger shows where it happened. A product would also start a watchdog. That is a timer that resets the chip if the program stops answering.

---

## 6. `common/firmware.ld`

**What it does.** It is the linker script. It tells the linker which addresses are flash, which are RAM, and in which order the parts of the program go there.

**Why it exists.** The compiler does not know where the program will live. The bootloader must start at `0x08000000` and the app at `0x08040200`. One script serves both, because the Makefile sends it through the C preprocessor first.

**Interview questions**

1. **What does the linker do that the compiler does not?**
   The compiler turns each `.c` file into machine code with holes: it does not know the final addresses. The linker puts all pieces together, gives every function and variable an address, and fills the holes.

2. **What does `> RAM AT > FLASH` mean?**
   This section has two addresses. The program uses it in RAM (the run address), but its content is stored in flash (the load address). `LOADADDR(.data)` gives the second one, and `startup.c` copies from there.

3. **Why is `KEEP` around the vector table?**
   The linker removes everything that nobody uses. No C code calls the vector table, because only the hardware reads it. Without `KEEP` the linker could throw it away, and the chip would not start.

4. **Why does `startup.c` say `extern uint32_t _data_start[]`, an array without a size?**
   A symbol from the linker script is only a name for an address. There is no variable behind it. In C, the name of an array stands for its address, so `_data_start` gives exactly what we need. Without the `[]` the compiler would believe that there is one single word. It may then assume that we never go past it, and a loop over many words could break.

5. **The bootloader grows to 33 KB. What happens?**
   The linker stops with the error "region FLASH overflowed", because `LENGTH` says 32 KB. Without this limit, the end of the code would silently land in the sector of the version counter, and nobody would notice until something strange happens. Today the bootloader has 13.7 KB (measured).

---

## 7. `bootloader/main.c`

**What it does.** It is the brain. It checks slot A, looks for something newer in slot B, copies it if it is good, checks again, raises the counter and starts the app. If nothing is good, it stops with the red LED on.

**Why it exists.** All decisions are in one short function, so you can read the whole security logic on one screen. The other files only answer questions for it.

**Interview questions**

1. **The power fails in the middle of the copy. What happens next?**
   Slot A is now half old and half new. After the reset the bootloader checks it, and the signature is wrong. So it looks at slot B. That one is still complete, because the bootloader never writes to it. It erases slot A and copies again. The rule behind this: at every moment, at least one slot holds a complete and good image.

2. **Why is there no flag "update in progress"?**
   A flag is one more thing in flash that a power cut can break. Then you need code for the broken flag. This bootloader decides only from the content of the slots, and it decides again after every reset. A step that can be repeated without harm is called idempotent.

3. **Why copy? Why not run the new version directly from slot B?**
   The app is built for one fixed address, `0x08040200`. Machine code contains such addresses, for example in the vector table. To run from slot B, every version would have to be built twice, once for each slot. That works too and saves the copy, but then somebody must choose the right file for each board.

4. **What must happen before a bootloader jumps to the app?**
   Four things. Finish running work, here the last letters of the serial port. Turn off interrupts, here none were on. Point `SCB_VTOR` to the vector table of the app. Load the stack pointer from word 0 of that table and jump to the address in word 1. If you forget `SCB_VTOR`, the app starts, but its first interrupt lands in the bootloader.

5. **Why is slot A checked again after the copy?**
   A copy can go wrong even with stable power, for example in a worn out flash cell. The test "A Worn Out Flash Cell Is Noticed" flips one bit during the copy. The bootloader notices it, stops, and at the next start it copies again.

---

## 8. `bootloader/image.h` and `bootloader/image.c`

**What they do.** The header file defines the format of an image. `image_check()` looks at one slot and gives one of five answers: good, no image, impossible size, too old, or wrong signature.

**Why they exist.** This is the door of the whole system. Everything that comes from outside passes here. This is the start of a real image of version 2, byte by byte:

```
offset 64:   53 46 57 31    the letters S F W 1 (magic number)
offset 68:   02 00 00 00    version 2, low byte first
offset 72:   14 04 00 00    0x414 = 1044 bytes of firmware
offset 76:   ff ff ff ff    filler up to offset 511
offset 512:  00 00 02 20    0x20020000, the first stack pointer of the app
offset 516:  c9 02 04 08    0x080402c9, the address of its Reset_Handler
```

**Interview questions**

1. **What does the signature cover, and why the header too?**
   It covers every byte after itself: the numbers of the header, the filler and the firmware. If the version were not covered, an attacker could take the old version 1, write a 9 into the header, and the counter would accept it. The test "a higher version" tries exactly this.

2. **You compare the size and the version before you check the signature. Is that not dangerous?**
   It would be, if these checks could accept something. They can only refuse. A fake number gets an attacker nothing: either the image is refused early, or it reaches the signature check and is refused there. The cheap checks save time: 1.8 million instructions for the signature.

3. **Why is the `size` field dangerous?**
   It is used before it is trusted. The bootloader must know how many bytes to check, so it has to believe the number for a moment. With a size of 16 MB the check would read far past the end of flash, and the CPU would crash. With `0xFFFFFFFF` something stranger happens: 448 + `0xFFFFFFFF` does not fit into 32 bits, so the sum becomes 447. That is an integer overflow. One check in front stops both: the size may be at most 130560, which is 128 KB minus the header.

4. **CRC, hash, signature: what is the difference?**

   | | Finds accidents | Finds an attacker |
   |---|---|---|
   | CRC | yes | no, it is easy to change the data and fix the CRC |
   | Hash (SHA-256) | yes | no, the attacker simply calculates a new hash |
   | Signature (Ed25519) | yes | yes, a new signature needs the private key |

5. **An attacker disturbs the supply voltage exactly at the `if`. What then?**
   That is fault injection. A short voltage drop can make the CPU skip one instruction, and one `if` decides everything here. This project does not protect against it. Usual answers: do the check twice, use results like `0x3CA5965A` in place of 0 and 1 so that one flipped bit is not enough, and use chips with voltage detectors.

---

## 9. `bootloader/flash.h` and `bootloader/flash.c`

**What they do.** Two functions: erase one sector, and write one word of 4 bytes. Each one opens the lock, does its work, waits, looks for errors and closes the lock again.

**Why they exist.** Flash is not like RAM. You cannot simply write to it. The steps come from RM0090, sections 3.6.1, 3.6.3 and 3.6.4. The rest of the bootloader does not need to know them.

**Interview questions**

1. **Why must flash be erased before you write to it?**
   Erasing sets all bits of a sector to 1. Programming can only turn a 1 into a 0. Example: a byte holds `0xF0`, and you write `0x0F` without an erase. The result is `0x00`, because only bits that are 1 in both stay 1.

2. **What are the two keys in `begin()`? Are they a secret?**
   No, they are printed in the manual: `0x45670123` and then `0xCDEF89AB`. They protect against accidents, not against attackers. A program that runs wild will hardly write exactly these two values in this order. A wrong order locks `FLASH_CR` until the next reset.

3. **How long does an update take on the real chip?**
   DS8626, table 40: erasing a 128 KB sector takes 1 second typically and 2 seconds at most. Writing one word takes 16 µs typically. So for our image: about 1 second for the erase, plus 389 * 16 µs = 6 ms for the words. Three signature checks add about 0.3 seconds. The erase is the slow part.

4. **This code runs from flash while it erases flash. How can that work?**
   The STM32F407 cannot read its flash during an erase. The next instruction has to wait, so the CPU stands still until the erase is done (RM0090, 3.6). It continues by itself. The price: during this second no interrupt is served. A program that must react all the time would run this code from RAM.

5. **What can go wrong in this file that the simulator does not show?**
   In Renode the busy bit is never 1 and the error bits never appear. So the waiting and the error check run, but they never see a bad case. Also the data cache of the chip is off after reset, and this code leaves it off. A program that turns it on must clear it after an erase, or it reads old data.

---

## 10. `bootloader/version_counter.h` and `bootloader/version_counter.c`

**What they do.** They keep a list of versions in one flash sector. Reading gives the highest number in the list. Raising adds a new record at the end.

**Why they exist.** A signature never expires. If version 1 had a security hole, its signature would still be perfect after version 2 fixed the hole. An attacker would install version 1 again to get the hole back. This is called a downgrade or rollback attack. The counter stops it.

**Interview questions**

1. **How does the bootloader notice a half written record?**
   Each record holds the version twice, the second time with all bits flipped. For version 2 these are `0x00000002` and `0xFFFFFFFD`. Writing only turns bits from 1 to 0, so a half written word has too many ones. Then the two words no longer fit together, and the record is ignored. The next start writes a new one.

2. **Why is the sector never erased?**
   An erased counter means 0, and 0 allows every old version. If the power failed between the erase and the first write, the protection would be gone. So the list only grows. It has room for 16384 / 8 = 2048 records. With one release per week that is 39 years.

3. **When is the counter raised, and why exactly then?**
   After slot A has passed its check, and right before the app starts. Earlier would be wrong: the counter would block the old version although the new one is not in place. Later would be wrong too: the app would run while the old version is still allowed.

4. **The list is full. What does the bootloader do?**
   It stops. This is called fail closed. If it started the app anyway, an old version could come back later, and nobody would notice that the protection is dead. The other choice, fail open, keeps the board running but gives up the protection. Which one is right depends on the product.

5. **How could an attacker beat this counter, and what is better?**
   Code that runs inside the app can erase the sector, because this chip lets any code use the flash controller. A debugger can do it too. Better on this chip: the 512 OTP bytes (RM0090, 3.8). OTP means one time programmable. Nothing can erase them, and with one bit per version they can count to 4096. The tests do not use them, because on a real chip a mistake there stays forever.

---

## 11. `app/main.c`

**What it does.** It prints its version, blinks the green LED every half second from an interrupt, and reports every fourth blink.

**Why it exists.** A bootloader needs something to start. This app looks simple, but it works only if the start was done right. The interrupt needs the correct vector table. The count needs prepared RAM. So a blinking LED is also a test.

**Interview questions**

1. **Why is `blinks` volatile and `next_report` not?**
   The interrupt changes `blinks` while `main()` reads it. The compiler does not see this connection, so it could keep an old copy in a CPU register. `volatile` forces a fresh read. `next_report` is used only in `main()`, so nothing can change it by surprise.

2. **Is `volatile` enough to share data with an interrupt?**
   Here yes. The variable has 32 bits, so one instruction reads it completely, and only the interrupt writes it. If `main()` also did `blinks++`, it would be wrong: that is read, add, write, and an interrupt in between would get lost. Then you need to turn the interrupt off for a moment.

3. **Why `STK_LOAD = 8000000 - 1`?**
   The timer counts down to 0, and 0 is one of the ticks. From 7999999 to 0 there are 8000000 ticks, and at 16 MHz that is half a second. The register has 24 bits, so the largest value is 16777215, a little more than one second.

4. **What does `wfi` do?**
   Wait for interrupt. The CPU sleeps and saves power until something happens. Without it, the loop would run 16 million useless cycles per second. In a device with a battery this makes a big difference.

5. **How does the app know its version? Can the code and the header disagree?**
   The Makefile gives the number to the compiler as `APP_VERSION`, and the same number to `sign.py`. Both come from the same `%` in the Makefile, so they cannot disagree. The bootloader only looks at the header, because the header is signed.

---

## 12. `third_party/monocypher/` (5 files)

**What they do.** Monocypher is a small crypto library in C. `monocypher.c` and `monocypher.h` hold the elliptic curve math. `monocypher-ed25519.c` and `monocypher-ed25519.h` add SHA-512 and the function we use: `crypto_ed25519_check()`. `LICENCE.md` is its license. The files are unchanged copies of version 4.0.3.

**Why they exist.** Nobody should write their own crypto for a product. This library is small, has no dependencies, and was reviewed in 2020 by the security company Cure53.

**Interview questions**

1. **Why not write the signature check yourself?**
   Crypto code can pass all normal tests and still be broken. A missing check for a strange input is enough, and an attacker sends exactly that input. A known library has been read and attacked by many people. The skill is to choose it well and to use it correctly.

2. **Why Ed25519 and not RSA or ECDSA?**

   | | Public key | Signature | Note |
   |---|---|---|---|
   | RSA-2048 | 256 bytes | 256 bytes | big keys, very fast check |
   | ECDSA P-256 | 64 bytes | 64 bytes | needs a good random number for every signature |
   | Ed25519 | 32 bytes | 64 bytes | needs no random number to sign |

   The random number is a real risk. Sony used the same one for every signature of the PlayStation 3, and in 2010 hackers calculated the private key from that.

3. **How does the check work, in simple words?**
   The signature has two parts, R and S. The bootloader calculates a SHA-512 hash h over R, the public key A and the signed bytes. Then it tests one equation on the curve: S * B must be equal to R + h * A, where B is a fixed point that everybody knows. Only the owner of the private key can find an S that fits. Change one bit of the firmware, and h changes, so the equation fails.

4. **Version 4.0.3 fixed a timing leak. Does it matter here?**
   The leak was in making signatures. There, the running time could tell something about the private key. The bootloader only checks signatures, and in a check nothing is secret. We still use the fixed version, because there is no reason to ship a known problem.

5. **The source has 119 KB. How much ends up in the chip?**
   About 11.6 KB (measured). The library can do much more, for example encryption and password hashing. The Makefile puts every function in its own section, and the linker drops the ones that nobody calls. Our own part of the bootloader has about 1.8 KB.

---

## 13. `tools/sign.py`

**What it does.** Three commands. `keygen` makes a private key. `pubkey` writes the matching public key as a C header. `sign` puts a signed header in front of a firmware file.

**Why it exists.** Signing happens on your computer, never on the board. The board has only the public key. So even somebody who opens the chip and reads all of its flash cannot sign anything.

**Interview questions**

1. **Where is the private key, and what if somebody steals it?**
   In `keys/signing_key.pem`. Only your user can read the file, and git ignores it. If it is stolen, the thief can sign any firmware, and every board accepts it. The public key is built into the bootloader, so you would have to replace the bootloader on every board. Companies keep such a key in an HSM, a device that signs but never gives the key out.

2. **Why does `keygen` refuse to overwrite a file?**
   The flag `O_EXCL` makes it fail if the file exists. If you lose the key, you can never again make an update for the boards that trust it. An error message is much cheaper than that.

3. **What does `struct.pack("<II", version, size)` do?**
   It writes two unsigned 32 bit numbers, low byte first. The `<` means little endian. Version 2 becomes the bytes `02 00 00 00`. The Cortex-M4 reads numbers in the same order, so the C code can read the header directly. On the C side, `_Static_assert` in `image.h` stops the build if the compiler ever puts gaps between the fields.

4. **Why is the firmware filled up to a multiple of 4 bytes?**
   The bootloader copies words of 4 bytes, so the end must fall on a full word. The filler is `0xFF`, because that is what erased flash contains. The filler is signed too, so nobody can hide something in it.

5. **Why is version `0xFFFFFFFF` forbidden?**
   The bootloader calculates "version in slot A plus 1". For `0xFFFFFFFF` that sum does not fit into 32 bits and becomes 0. Then an old version in slot B would look new enough and would overwrite the good one. The second check would still refuse it, so the board would stop and stay stopped. This is an integer overflow again. The tool makes sure that it cannot happen.

---

## 14. `tools/setup.sh`

**What it does.** It downloads Renode, four Python packages and the SVD file into the folder `.tools/`. It checks the fingerprints of Renode and of the SVD file.

**Why it exists.** Everybody should test with exactly the same tools: you, a visitor and the computer at GitHub. Nothing is installed in the system. To undo everything, delete `.tools/`.

**Interview questions**

1. **Why check a SHA-256 after a download from GitHub?**
   HTTPS protects the way, but not the server. If somebody replaced the file there, HTTPS would deliver the bad file safely. The fingerprint in this script is part of the project, so a changed file is noticed. Attacks through tools and libraries are called supply chain attacks.

2. **What does `set -euo pipefail` do?**
   `-e` stops at the first command that fails. `-u` makes an unknown variable an error, so a typing mistake does not become an empty text. `-o pipefail` also notices an error in the middle of `a | b`. Without these, a shell script runs on after a mistake.

3. **Why fixed versions, and not simply the newest?**
   A test must give the same answer tomorrow. With "the newest" a test can fail although you changed nothing. The price: you must update the versions yourself from time to time, also for security fixes. One gap is left here: the Python packages have a fixed version but no fingerprint. `pip` can check that too, with `--require-hashes`.

4. **What is a virtual environment (venv)?**
   A folder with its own Python packages. This project needs Robot Framework 6.1, because Renode's test runner asks for it. Another project may need version 7. With a venv both work on the same computer.

5. **A fingerprint and a signature both protect a download. When do you use which?**
   A fingerprint fits one exact file. You must know it before, from a place you trust. A signature fits all future files too: you trust one public key once, and it checks every new version. For firmware updates only a signature works, because the board cannot know the fingerprint of a version that does not exist yet.

---

## 15. `Makefile`

**What it does.** It knows how to build every file from other files: keys, linker scripts, the bootloader, the app in three versions, the signed images. It also starts the tests and the demo.

**Why it exists.** Without it you would have to type 17 commands in the right order. `make` also builds only what is out of date.

**Interview questions**

1. **How does make decide what to build again?**
   It compares times. A target is old if one of the files after the colon is newer. Change `memory_map.h`, and make builds both programs again. Change `sign.py`, and it only signs again.

2. **Explain the rule `build/app_v%.elf`.**
   It is a pattern. The `%` can be any text, here the version number. For `build/app_v2.elf` it is 2, and `$*` repeats it, so the compiler gets `-DAPP_VERSION=2`. `$@` is the target and `$<` is the first file after the colon.

3. **What do `-ffunction-sections` and `--gc-sections` do together?**
   The first one puts every function into its own section. The second one lets the linker drop sections that nobody uses. That is why a big crypto library costs only 11.6 KB here.

4. **The chip has a floating point unit. Why `-mfloat-abi=soft`?**
   The FPU is off after a reset. Code that uses it before it is turned on crashes. We have no floating point math at all, so the simplest correct answer is to tell the compiler not to use it.

5. **What is the difference between an `.elf` and a `.bin` file?**
   An `.elf` file has the code plus addresses, names and debug information. A `.bin` file has only the raw bytes, exactly as they lie in flash. A debugger wants the `.elf`. `sign.py` wants the `.bin`, because the signature must cover the bytes that are really in flash.

---

## 16. `.gitignore`

**What it does.** It tells git which files to leave out: the private keys, everything that can be built again, and the downloaded tools.

**Why it exists.** One line in it is a security rule: `keys/`. Programs search GitHub for private keys all day, and they can find a new one within minutes.

**Interview questions**

1. **Without a key in the repository, how can the tests run at GitHub?**
   `make` makes a new key if there is none. So every test run at GitHub has its own fresh key, builds a bootloader with it and signs with it. Afterwards the computer is deleted, and the key with it.

2. **You pushed a private key by mistake. What do you do?**
   Treat it as stolen, at once. Deleting the file in a new commit does not help, because git keeps the history, and somebody may have copied it already. Make a new key, and replace the public key on all boards.

3. **Does `.gitignore` remove a file that git already knows?**
   No. It only works for files that git does not follow yet. For the others you need `git rm --cached file`.

4. **Why not commit the finished `.bin` files?**
   They can be built again at any time. In the repository they get old, and nobody can see if they still fit the code. If you want to offer them, attach them to a release.

5. **Why is `*.pem` in the list, when `keys/` is there already?**
   A second line of defense. If somebody creates a key in another folder, this rule still catches it. In security this is called defense in depth: one mistake alone should not be enough.

---

## 17. `LICENSE`

**What it does.** It is the MIT license. It allows everybody to use, change and sell this code, as long as the license text stays with it.

**Why it exists.** Code without a license is not free to use, even if everybody can read it. A company would not touch it.

**Interview questions**

1. **What may others do with MIT code?**
   Almost everything: use it, change it, put it into a closed product and sell it. They must keep the copyright line and the license text. They get no guarantee.

2. **What if a repository has no license?**
   Then normal copyright is valid: all rights stay with the author. People can look at the code at GitHub, but they may not use it in their own work.

3. **What does "as is, without warranty" mean for a bootloader?**
   If a board dies because of this code, the author does not pay. For a real product somebody must take this responsibility, test on real hardware and support the customers.

4. **Can you combine it with Monocypher?**
   Yes. Monocypher lets you choose between the 2 clause BSD license and CC0. BSD asks you to keep its text, so the file `LICENCE.md` stays next to the code.

5. **What is special about GPL version 3 and secure boot?**
   GPL version 3 asks for more. If you sell a consumer device with such code, the user must be able to install a changed version. A bootloader that accepts only your signature prevents exactly that. So companies check the licenses of all their firmware parts before they turn on secure boot.

---

## 18. `.github/workflows/tests.yml`

**What it does.** After every push, GitHub starts a fresh Ubuntu computer. It installs the compiler, runs `make setup` and `make test`, and saves the report.

**Why it exists.** "It works on my computer" proves little. A fresh computer has nothing from yours: no forgotten file, no old build. These are also the commands from the README, so the README is tested too.

**Interview questions**

1. **What is CI, and what does it bring you?**
   Continuous integration: every change is built and tested automatically. You learn about a mistake minutes after you made it, when you still remember what you did. A visitor sees the green badge and knows that the code really runs.

2. **Why is there a long number after `actions/checkout@`?**
   It is the exact commit of that action. A tag like `v7` can be moved to other code later, also by an attacker who took over the account. This really happened to popular actions. A commit number cannot be moved.

3. **What does `permissions: contents: read` do?**
   The job gets a key for this repository. With this line the key can only read. If one of the tools in the job were bad, it could not change the code. The rule is called least privilege: give only the rights that are needed.

4. **Why `if: always()` at the last step?**
   Normally a job stops at the first failed step. But the report is most useful when a test failed. This line saves it in every case.

5. **A test is green on your computer and red at GitHub. What do you do?**
   Look for the difference. First read the report. Then compare the versions, above all the compiler: Ubuntu 24.04 has GCC 13.2. Then run `make clean` at home and test again, because an old file can hide a mistake. If the test is sometimes green and sometimes red, look for randomness or time in it.

---

## 19. `tests/board.resc`

**What it does.** It builds the virtual board: Renode's own description `stm32f4_discovery-kit` with three small changes, erased flash and our bootloader.

**Why it exists.** The tests and the demo need the same board. So the description exists only once.

**Interview questions**

1. **What is Renode, and how is it different from a unit test on your computer?**
   Renode simulates the whole chip: the CPU, the memory and the peripherals. It runs the same ARM machine code that you would write into the real flash. A unit test on the computer runs the C code on another CPU, without registers. It would never notice a wrong linker script or a missing `SCB_VTOR`.

2. **What are the three changes, and why?**
   First, the CPU starts at the beginning of flash, like the real chip with BOOT0 low. Second, the CPU and SysTick run at the speed of our 16 MHz clock. Third, one start command is left out, because it downloads a file from another server at every start. With it, the tests would fail whenever that server is down.

3. **Why is the flash filled with `0xFF` first?**
   A new chip has erased flash, and erased means all ones. Renode starts with zeros. For the bootloader that is a big difference: a counter sector full of zeros has no free place, so it is full.

4. **What can the simulator not tell you?**
   Real time, voltage and noise. It also does not know mistakes in the wiring, and its models can be wrong, like the two sector sizes in section 2. A green test in Renode means "the logic is right". It does not mean "the product is finished".

5. **You find a mistake in a simulator model. What do you do?**
   First prove it with the manual of the chip, here RM0090, table 5. Then find a way that does not depend on the mistake, here other sectors. Then report it to the authors, best with a small example. Renode is open source, so you can even send the fix yourself.

---

## 20. `tests/demo.resc`

**What it does.** It plays four starts in your terminal: version 1, an update to version 2, an attack with the old version, and an attack with a wrong key. Start it with `make demo`.

**Why it exists.** The tests only say "passed". In the demo you see the board talk. It is also the fastest way to show the project to somebody.

**Interview questions**

1. **What do `host` and `virt` mean in the output?**
   `host` is the time on your computer, `virt` is the time inside the simulated board. The board counts its own time by the instructions that it runs. So the result is the same on a slow and on a fast computer.

2. **How long does the board need to start?**
   In the demo about 0.11 seconds of virtual time for one signature check. That comes from 1.8 million instructions and a CPU that runs 16 million per second. The real chip will need a bit more, because some instructions take more than one tick. A product would first switch the clock to 168 MHz.

3. **Why does the bootloader check slot A at every start, and not only after an update?**
   Somebody could change the flash between two starts, with a debugger or through a bug in the app. A check at every start finds this. The price is the time of one check.

4. **`machine Reset` keeps the RAM. Is that like a real power cut?**
   No. It is like pressing the reset button. After a real power cut the RAM holds random bits. The tests do it right: `power_cycle` in `strict_flash.py` fills the RAM with random data first.

5. **How would you load these images on the real board?**
   Through the ST-LINK on the board, with the program STM32CubeProgrammer. The end of this file has the commands.

---

## 21. `tests/bootloader.robot`

**What it does.** It has 16 tests. Each one takes a new board, puts images into the slots, turns on the power and reads what the board prints.

**Why it exists.** This file is the list of promises of the project. The most important one is the test with the power cuts: it installs the same update 392 times, and each time the power fails in the middle of another flash operation.

**Interview questions**

1. **Why Robot Framework and not pytest?**
   Renode brings its own Robot Framework commands, for example "wait for this line on the serial port". The tests read like sentences, and the report shows every step. The weak side: real programming in it is clumsy. That is why the difficult part is in a Python file.

2. **How did you choose the values in "A Damaged Header Is Refused"?**
   At the borders, because that is where mistakes live. 130560 is the largest legal size and must get past the size check. 130561 is the first illegal one. Then come the extremes: 0 and `0xFFFFFFFF`. This is called boundary value analysis.

3. **How do you know that your tests can find a mistake at all?**
   By breaking the code on purpose. This is called mutation testing. While this project was built, that was done 28 times, for example with the signature check, the erase and the write to `SCB_VTOR`. Every time at least one test failed. Try it yourself: in `image.c`, write `&& 0` behind `header->version < minimum_version`, run `make test` and look which tests turn red. A test that can never fail proves nothing.

4. **Why does a test compare the number of flash operations with 392?**
   It tests the test. One update is 1 erase, 389 image words and 2 counter words. The test calculates this number from the size of the image file. If the script that watches the flash missed something, the two numbers would differ and the test would fail. Otherwise a power cut test that never cuts would be green forever.

5. **What is not tested?**
   Real time and real voltage, the real speed of the serial port, errors that the flash hardware reports, attacks with voltage glitches, and the way of the image into slot B. Know this list. An interviewer trusts people who can say where their proof ends.

---

## 22. `tests/strict_flash.py`

**What it does.** It runs inside Renode and listens to every write on the bus. It checks the rules of real flash, it can cut the power in the middle of an operation, and it can simulate a worn out cell.

**Why it exists.** Renode's flash is too friendly. It accepts a write without the program bit and without an erase. The real chip does not. A bug in the flash driver would pass in Renode and fail on the board.

**Interview questions**

1. **How do you simulate a write that was cut in the middle?**
   Programming turns bits from 1 to 0. If the power fails in between, some of these bits are still 1. So the script takes the value and turns a random part of its zeros back into ones: `value | random`. For an erase it is the same idea in the other direction: `old | random`.

2. **Is this the same as a real power cut?**
   No, it is a good approximation. RM0090 only says that the content is not guaranteed if a reset comes during a flash operation (3.6). In reality the voltage falls slowly, and a cell can end up weak: it reads as 1 today and as 0 tomorrow. Only a test with real hardware shows that, for example with a transistor that cuts the supply hundreds of times.

3. **Why does the script listen only part of the time?**
   Every memory access calls a Python function. One signature check makes 850000 accesses (measured). That would make the 392 power cuts very slow. The check never writes to flash, so the script turns itself off at its start and on again before the next flash operation.

4. **Why is there `random.seed(1)`?**
   It makes the same "random" damage in every run. If a test fails, you can repeat it and get exactly the same failure. The other side: you always test the same damage. A good addition is a second run with a new seed every night, and the seed in the log.

5. **Which rules does it check?**
   `FLASH_CR` must be open. The program bit must be on for a write, and the sector erase bit for an erase. The size of the write must fit the setting PSIZE. A word must be erased before it is written. And nothing outside slot A and the counter may be touched. The first broken rule appears in the test report with its text.

---

## 23. `tests/check_registers.py`

**What it does.** It reads `stm32f407.h` line by line and compares every register address and every bit number with the SVD file of the chip.

**Why it exists.** A rule of this project says: never invent a register name. A rule that a computer checks is better than a promise. With one wrong digit in an address, the code would compile without any warning and then write into a different register.

**Interview questions**

1. **What is an SVD file?**
   A list of all registers of a chip in XML, a format that programs can read: names, addresses, bits. The maker of the chip provides it. Debuggers use it to show you `FLASH_CR` by name and not as `0x40023C10`.

2. **Which mistakes does this test find, and which not?**
   It finds a wrong name, a wrong address and a wrong bit number. It does not find wrong use, for example a correct bit at the wrong moment or two steps in the wrong order. The tests in Renode are there for that.

3. **An SVD file can contain mistakes too. What then?**
   The reference manual decides. Two sources that agree are better than one. For this project the same 44 lines were also compared once with the C headers of ST and Arm, and all of them matched.

4. **What does the pattern `#define (\w+)\s+REG32\((0x\w+)\)` match?**
   It is a regular expression. `\w+` means one or more letters, digits or underscores, and `\s+` means spaces. The round brackets catch two parts: the name and the address. So from `#define FLASH_CR   REG32(0x40023C10)` it takes `FLASH_CR` and `0x40023C10`.

5. **Why is a line that the script cannot understand an error?**
   If it skipped such a line quietly, a wrong register could hide there while the test says "all fine". A check must be loud about the things that it did not check.

---

## Try it on the real board

This part is **not tested**. Everything above ran only in the simulator. You need the STM32F407G-DISC1, a USB cable, STM32CubeProgrammer and, to read the messages, a USB to serial adapter with 3.3 V.

```sh
STM32_Programmer_CLI -c port=SWD mode=UR -e all
STM32_Programmer_CLI -c port=SWD mode=UR -w build/bootloader.elf
STM32_Programmer_CLI -c port=SWD mode=UR -w build/signed_v1.bin 0x08040000 -rst
```

The first command erases the whole chip. `mode=UR` means: connect while the chip is held in reset. Our programs sleep most of the time (`wfi`), and a sleeping chip may not answer the ST-LINK. Connect PA2 (connector P1, pin 14) to the receive pin of the adapter, and ground to ground (UM1472, 7.3.3). Use 115200 baud. The green LED should blink. Then write `build/signed_v2.bin` to `0x08060000` with the same command as in line 3, and version 2 should start. For your own power cut test, pull the USB cable right after the reset.

## Ideas for the next version

1. Run it on the real board and measure the start time with a logic analyzer.
2. Start a new version as a test first, and go back to the old one if it does not confirm that it works.
3. Keep the version counter in the OTP bytes.
4. Set read protection and write protection, so that nobody can replace the bootloader.
5. Let the app receive an image over the serial port and write it to slot B.
