ifeq ($(strip $(DEVKITPRO)),)
$(error DEVKITPRO non defini)
endif
include $(DEVKITPRO)/wups/share/wups_rules
WUT_ROOT := $(DEVKITPRO)/wut
CXXFLAGS := -O2 -Wall -ffunction-sections $(MACHDEP) -D__WIIU__ -D__WUT__ -D__WUPS__ -I$(DEVKITPRO)/wups/include -I$(WUT_ROOT)/include
LDFLAGS := $(ARCH) $(RPXSPECS) $(WUPSSPECS)
all: botwmp_vie.wps
botwmp_vie.elf: src/main.cpp
	$(CXX) $(CXXFLAGS) $< $(LDFLAGS) -o $@ -L$(DEVKITPRO)/wups/lib -L$(WUT_ROOT)/lib -lwups -lwut
