# make setup   download Renode and the Python packages into .tools/
# make         build the bootloader and the signed images into build/
# make test    run every test in Renode
# make demo    watch one update in the terminal
# make clean   delete build/ (your private key in keys/ stays)

# The compiler. If it is not in your PATH, give the start of its full path:
#   make CROSS=/some/folder/bin/arm-none-eabi-
CROSS  ?= arm-none-eabi-
CC      = $(CROSS)gcc
OBJCOPY = $(CROSS)objcopy
PYTHON  = .tools/venv/bin/python

# Your private key. The first build makes it, and git ignores the folder keys/.
KEY       = keys/signing_key.pem
# The key of an attacker. Only the test with the wrong key uses it.
WRONG_KEY = build/wrong_key.pem

# The chip: Cortex-M4 with Thumb instructions, no floating point unit.
CFLAGS  = -mcpu=cortex-m4 -mthumb -mfloat-abi=soft
# The language, the optimization, debug information, and all useful warnings.
# GitHub runs "make WERROR=-Werror": there a warning stops the build. For you it
# does not, because a newer compiler may know new warnings.
CFLAGS += -std=c11 -O2 -g -Wall -Wextra $(WERROR)
# One section per function, so that the linker can drop what nobody uses.
CFLAGS += -ffunction-sections -fdata-sections
CFLAGS += -Icommon -Ibuild -Ithird_party/monocypher
# No startup code from the compiler, because we have our own.
LDFLAGS = -nostartfiles --specs=nano.specs -Wl,--gc-sections

COMMON     = common/startup.c common/board.c
BOOTLOADER = $(wildcard bootloader/*.c) $(COMMON) $(wildcard third_party/monocypher/*.c)
APP        = app/main.c $(COMMON)
HEADERS    = $(wildcard common/*.h bootloader/*.h third_party/monocypher/*.h)

IMAGES = build/signed_v1.bin build/signed_v2.bin build/signed_v3.bin build/wrong_key_v2.bin

.PHONY: all setup test demo clean
.DELETE_ON_ERROR:  # a half written file must not look finished
.SECONDARY:        # keep the .elf files, a debugger needs them

all: .tools/ready build/bootloader.elf $(IMAGES)

setup:
	bash tools/setup.sh

.tools/ready:
	@echo 'The tools are missing. Please run "make setup" first.'; exit 1

# ---- keys: made once, never overwritten ----

$(KEY) $(WRONG_KEY):
	$(PYTHON) tools/sign.py keygen $@

build/public_key.h: $(KEY)
	@mkdir -p build
	$(PYTHON) tools/sign.py pubkey $< $@

# ---- the bootloader ----

build/bootloader.ld: common/firmware.ld common/memory_map.h
	@mkdir -p build
	$(CC) -E -P -x c -DBUILD_BOOTLOADER $< -o $@

build/bootloader.elf: $(BOOTLOADER) $(HEADERS) build/public_key.h build/bootloader.ld
	$(CC) $(CFLAGS) $(BOOTLOADER) -T build/bootloader.ld $(LDFLAGS) -o $@
	$(CROSS)size $@

# ---- the app: % stands for the version number, and $* repeats it ----

build/app.ld: common/firmware.ld common/memory_map.h
	@mkdir -p build
	$(CC) -E -P -x c $< -o $@

build/app_v%.elf: $(APP) $(HEADERS) build/app.ld
	$(CC) $(CFLAGS) -DAPP_VERSION=$* $(APP) -T build/app.ld $(LDFLAGS) -o $@

build/app_v%.bin: build/app_v%.elf
	$(OBJCOPY) -O binary $< $@

build/signed_v%.bin: build/app_v%.bin $(KEY) tools/sign.py
	$(PYTHON) tools/sign.py sign $(KEY) $< $@ --version $*

build/wrong_key_v%.bin: build/app_v%.bin $(WRONG_KEY) tools/sign.py
	$(PYTHON) tools/sign.py sign $(WRONG_KEY) $< $@ --version $*

# ---- run it ----

# This starts Renode's own test runner. The short way, renode-test, does the same,
# but it fails if the path of this folder contains a space.
RENODE_DIR = $(CURDIR)/.tools/renode
test: all
	$(PYTHON) tests/check_registers.py
	$(PYTHON) .tools/renode/tests/run_tests.py \
		--robot-framework-remote-server-full-directory="$(RENODE_DIR)" \
		--robot-framework-remote-server-name=renode \
		--css-file="$(RENODE_DIR)/tests/robot.css" \
		--results-dir build/test_results tests/bootloader.robot

demo: all
	.tools/renode/renode --disable-gui --console --plain -e "include @tests/demo.resc"

clean:
	rm -rf build
