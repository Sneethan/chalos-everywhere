# Invoked from the repository root.
ifndef DEVKITPRO
$(error Set DEVKITPRO or run make 3ds-docker)
endif
P = ports/3ds
OUT = build/3ds
NAME = $(OUT)/chalos
CTRU = $(DEVKITPRO)/libctru
ARM = $(DEVKITPRO)/devkitARM/bin/arm-none-eabi-gcc
TOOLS = $(DEVKITPRO)/tools/bin
FLAGS = -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft -D__3DS__ -std=gnu11 -Os -Wall -Wextra -Werror
SRC = $(P)/main.c $(P)/ui.c $(P)/pad.c $(P)/network.c $(P)/https.c $(P)/app.c $(P)/qr.c $(OUT)/qr-lib.o core/src/cart.c core/src/json.c core/src/responses.c
UI_PACK = $(firstword $(wildcard build/rodin/ui.bin) $(P)/art/ui.bin)
DATA = $(P)/amazon-root.pem $(UI_PACK) $(P)/art/font-license.txt $(P)/art/credits.txt
PORTLIBS = $(DEVKITPRO)/portlibs/3ds

.DEFAULT_GOAL := $(NAME).3dsx
.PHONY: refresh-pack
refresh-pack:

$(NAME).3dsx: $(NAME).elf $(DATA) refresh-pack
	mkdir -p $(OUT)/shop-romfs
	cp $(DATA) $(OUT)/shop-romfs/
	$(TOOLS)/smdhtool --create "Chalos Everywhere" "Live menu and Square checkout" "Chalos Everywhere" $(CTRU)/default_icon.png $(NAME).smdh
	$(TOOLS)/3dsxtool $< $@ --smdh=$(NAME).smdh --romfs=$(OUT)/shop-romfs

$(NAME).elf: $(SRC) $(wildcard $(P)/*.h $(P)/vendor/*.h core/include/*.h core/src/*.h) $(P)/native.mk
	mkdir -p $(OUT)
	$(ARM) $(FLAGS) -Icore/include -I$(P)/vendor -isystem $(PORTLIBS)/include -isystem $(CTRU)/include $(SRC) -specs=3dsx.specs -L$(CTRU)/lib -L$(PORTLIBS)/lib -lcurl -lmbedtls -lmbedx509 -lmbedcrypto -lz -lctru -lm -o $@

$(OUT)/qr-lib.o: $(P)/vendor/qrcodegen.c $(P)/vendor/qrcodegen.h $(P)/native.mk
	mkdir -p $(OUT)
	$(ARM) $(FLAGS) -DNDEBUG -c $< -o $@
