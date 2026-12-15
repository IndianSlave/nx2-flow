# SPDX-License-Identifier: GPL-2.0-or-later
#
# nx2-flow's stand-in for the homebrew menu (experimental, docs/plugins.md): out/hbmenu-standin.nro, put on the card as
# sdmc:/hbmenu.nro with the homebrew menu itself moved to sdmc:/nx2-flow/hbmenu.nro.
#
#   make        (ounce-devkit)

ifeq ($(strip $(DEVKITPRO)),)
$(error "Please set DEVKITPRO in your environment. export DEVKITPRO=<path to>/devkitpro")
endif
include $(DEVKITPRO)/libounce/switch2_rules

TARGET  := hbmenu-standin
VERSION := 0.1.0
OUT     := out
ARCH    := $(SWITCH2_CPU) -mtp=soft -fPIE
CFLAGS  := -g -O2 -Wall -Wextra -ffunction-sections $(ARCH) -D__SWITCH__ -D__SWITCH2__ -I$(LIBNX)/include -std=gnu11
LDFLAGS := -specs=$(LIBNX)/switch.specs -g $(ARCH)
TOOLS   := $(DEVKITPRO)/tools/bin

.PHONY: all clean
all: $(OUT)/$(TARGET).nro

$(OUT):
	mkdir -p $@

$(OUT)/main.o: source/main.c | $(OUT)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/$(TARGET).elf: $(OUT)/main.o
	$(CC) $(LDFLAGS) $^ -L$(LIBNX)/lib -lnx -o $@

$(OUT)/$(TARGET).nacp: Makefile | $(OUT)
	$(TOOLS)/nacptool --create "hbmenu (nx2-flow stand-in)" "Olmectron" "$(VERSION)" $@

$(OUT)/$(TARGET).nro: $(OUT)/$(TARGET).elf $(OUT)/$(TARGET).nacp
	$(TOOLS)/elf2nro $< $@ --nacp=$(OUT)/$(TARGET).nacp

clean:
	rm -rf $(OUT)
