PS5_PAYLOAD_SDK ?= /opt/ps5-payload-sdk
include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk

beamng_manager.elf: main.c page.html icon0.png param.json
	$(CC) -Wall -O2 -o $@ main.c -lkernel_sys -lSceIpmi -lSceAppInstUtil -lSceUserService -lSceSystemService -lpthread

beamng_manager_notile.elf: main.c page.html icon0.png param.json
	$(CC) -Wall -O2 -DBMGR_NO_TILE -o $@ main.c -lkernel_sys -lpthread
