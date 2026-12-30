PS5_PAYLOAD_SDK ?= /opt/ps5-payload-sdk
include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk

.PHONY: all clean
all: beamng_manager.elf

beamng_manager.elf: main.c page.html icon0.png param.json
	$(CC) -Wall -O2 -o $@ main.c -lkernel_sys -lSceIpmi -lSceAppInstUtil -lSceUserService -lSceSystemService -lpthread

clean:
	rm -f beamng_manager.elf tile_installer.elf
