ifeq ($(strip $(DEVKITPRO)),)
$(error DEVKITPRO non défini)
endif
include $(DEVKITPRO)/libnx/switch_rules
ARCH := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE
PKG := $(PORTLIBS)/bin/aarch64-none-elf-pkg-config
SRC := ../common/ui.cpp ../common/network.cpp ../common/config.cpp ../common/mods.cpp source/platform_switch.cpp
CXXFLAGS := -std=gnu++17 -O2 -Wall -ffunction-sections $(ARCH) -D__SWITCH__ -I../common -Ibuild -I$(LIBNX)/include `$(PKG) --cflags sdl2 SDL2_ttf`
all: botwmp.nro
build/font.h:
	mkdir -p build && python3 ../scripts/font.py ../assets/fonts/DejaVuSans.ttf $@
botwmp.elf: build/font.h $(SRC) ../common/*.hpp
	$(CXX) $(CXXFLAGS) $(SRC) -specs=$(LIBNX)/switch.specs $(ARCH) -o $@ -L$(LIBNX)/lib `$(PKG) --libs SDL2_ttf sdl2` -lnx
botwmp.nro: botwmp.elf
	nacptool --create "BOTW Multiplayer" "BOTWMP" "1.0.0" botwmp.nacp
	elf2nro $< $@ --nacp=botwmp.nacp --icon=$(LIBNX)/default_icon.jpg
clean:
	rm -rf build botwmp.*
