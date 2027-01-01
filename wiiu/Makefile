ifeq ($(strip $(DEVKITPRO)),)
$(error DEVKITPRO non défini)
endif
include $(DEVKITPRO)/wut/share/wut_rules
PKG := PKG_CONFIG_LIBDIR=$(DEVKITPRO)/portlibs/wiiu/lib/pkgconfig:$(DEVKITPRO)/portlibs/ppc/lib/pkgconfig pkg-config --static
SRC := ../common/ui.cpp ../common/network.cpp ../common/config.cpp ../common/mods.cpp source/platform_wiiu.cpp
CXXFLAGS := -std=gnu++17 -O2 -Wall $(MACHDEP) -D__WIIU__ -D__WUT__ -I../common -Ibuild -I$(WUT_ROOT)/include `$(PKG) --cflags sdl2 SDL2_ttf`
all: botwmp.rpx
build/font.h:
	mkdir -p build && python3 ../scripts/font.py ../assets/fonts/DejaVuSans.ttf $@
botwmp.elf: build/font.h $(SRC) ../common/*.hpp
	$(CXX) $(CXXFLAGS) $(SRC) $(RPXSPECS) $(MACHDEP) -o $@ -L$(WUT_ROOT)/lib `$(PKG) --libs SDL2_ttf sdl2` -lwut
botwmp.rpx: botwmp.elf
	elf2rpl --rpx $< $@
clean:
	rm -rf build botwmp.*
