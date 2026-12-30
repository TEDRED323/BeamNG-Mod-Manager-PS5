PS5_PAYLOAD_SDK ?= /opt/ps5-payload-sdk
include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk

.PHONY: all clean
all: beamng_manager.elf tile_installer.elf

beamng_manager.elf: main.c page.html
	$(CC) -Wall -O2 -o $@ main.c -lkernel_sys -lpthread

tile_installer.elf: tile_installer.c icon0.png param.json
	$(CC) -Wall -O2 -o $@ tile_installer.c -lkernel_sys -lSceIpmi -lSceAppInstUtil -lSceUserService -lSceSystemService

clean:
	rm -f beamng_manager.elf tile_installer.elf bmgr_smoke.elf beamng_manager_notile.elf
