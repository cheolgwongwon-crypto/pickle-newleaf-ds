#---------------------------------------------------------------------------------
# PICKLE FOREST: NEW LEAF DS+ - 튀어나와요 피클의 숲 DS+ v1.1.0 (Nintendo DS / DSi, GX hardware 3D)
# Standard devkitARM + libnds v2 Makefile.
#
# Host-side targets (no devkitARM needed):
#   make preview      build ./preview (zig cc if available, else gcc)
#   make host-checks  ./preview checks + check_kr_font.py + main.c warning check
#   make host-fuzz    ./preview fuzz 20000
#   make host-shots   ./preview shots shots + ppm2png
#   make host         all of the above
#---------------------------------------------------------------------------------
.SUFFIXES:

HOST_GOALS := preview host host-checks host-fuzz host-shots clean-host

ifeq ($(filter $(HOST_GOALS),$(MAKECMDGOALS)),)

ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

GAME_TITLE     := PICKLE NEWLEAF
GAME_SUBTITLE1 := Pickle Forest: New Leaf DS - rolling-log life sim
GAME_SUBTITLE2 := v1.1.0 Korean Edition

include $(DEVKITARM)/ds_rules

TARGET   := pickle-newleaf-ds
BUILD    := build
SOURCES  := source
INCLUDES := source

ARCH := -march=armv5te -mtune=arm946e-s

CFLAGS   := -g -Wall -Wextra -Werror -O2 -ffunction-sections -fdata-sections \
            $(ARCH) $(INCLUDE) -DARM9
CXXFLAGS := $(CFLAGS) -fno-rtti -fno-exceptions
ASFLAGS  := -g $(ARCH)
LDFLAGS   = -specs=ds_arm9.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)

LIBS := -lfat -lnds9
LIBDIRS := $(LIBNDS) $(PORTLIBS)

ifneq ($(BUILD),$(notdir $(CURDIR)))

export OUTPUT := $(CURDIR)/$(TARGET)
export VPATH := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir))
export DEPSDIR := $(CURDIR)/$(BUILD)

CFILES   := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES   := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))

ifeq ($(strip $(CPPFILES)),)
  export LD := $(CC)
else
  export LD := $(CXX)
endif

export OFILES := $(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)

export INCLUDE  := $(foreach dir,$(INCLUDES),-iquote $(CURDIR)/$(dir)) \
                   $(foreach dir,$(LIBDIRS),-I$(dir)/include) \
                   -I$(CURDIR)/$(BUILD)
export LIBPATHS := $(foreach dir,$(LIBDIRS),-L$(dir)/lib)

.PHONY: $(BUILD) clean

$(BUILD):
	@mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

clean:
	@echo clean ...
	@rm -fr $(BUILD) $(TARGET).elf $(TARGET).nds $(TARGET).ds.gba

else

DEPENDS := $(OFILES:.o=.d)

$(OUTPUT).nds: $(OUTPUT).elf
$(OUTPUT).elf: $(OFILES)

-include $(DEPENDS)

endif

else
#---------------------------------------------------------------------------------
# host build + verification (no devkitARM required)
#---------------------------------------------------------------------------------
HOSTCC ?= $(shell command -v zig >/dev/null 2>&1 && echo zig\ cc || (command -v /workspace/.tools/ziglang/zig >/dev/null 2>&1 && echo /workspace/.tools/ziglang/zig\ cc || echo gcc))
HOSTCFLAGS := -O2 -std=c99 -Wall -Wextra -Werror

CORE_SRC := source/world.c source/systems.c source/play.c source/cutscene.c source/render.c source/ui.c source/gfx.c
PREVIEW_SRC := tools/preview.c $(CORE_SRC)
PREVIEW_HDR := source/game.h source/gfx.h source/font.h source/font_kr.h source/clock60.h

.PHONY: preview host host-checks host-fuzz host-shots clean-host

preview: $(PREVIEW_SRC) $(PREVIEW_HDR)
	$(HOSTCC) $(HOSTCFLAGS) -o preview $(PREVIEW_SRC)

host-checks: preview
	./preview checks
	python3 tools/check_kr_font.py
	$(HOSTCC) $(HOSTCFLAGS) -DARM9 -I tools/nds_stub -c source/main.c -o .main_check.o
	@rm -f .main_check.o
	@echo "host-checks ok (main.c compiles warning-free against nds_stub)"

host-fuzz: preview
	./preview fuzz 20000

host-shots: preview
	./preview shots shots
	python3 tools/ppm2png.py shots

host: host-checks host-fuzz host-shots

clean-host:
	@rm -f preview preview.exe preview_ubsan .main_check.o

endif
