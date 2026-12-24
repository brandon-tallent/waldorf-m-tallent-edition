# Waldorf M Tallent Edition: the patch and the installer page (README.md, "Building from source").
#   make            build/waldorf-m.wmpatch
#   make check      M_FIRMWARE=/path/to/M_FW_1_11.zip: apply the patch with both patchers and compare
#   make release    the same, then dist/ and patcher.html
PREFIX ?= arm-none-eabi-
OUT := build
VERSION := $(shell cat VERSION)
LIB := lib
CXXFLAGS := -mcpu=cortex-m4 -mthumb -mfloat-abi=soft -Os -ffunction-sections -fdata-sections -fno-common \
	-std=gnu++17 -fno-exceptions -fno-rtti -fno-threadsafe-statics -DWM_PATCH -DWM_VERSION='"$(VERSION)"' -Iinclude -Isrc -I$(LIB)/config \
	-I$(LIB)/mcu_stm32l4xx -I$(LIB)/littlefs-2.1.0 -I$(LIB)/fatfs-R0.14 -I$(LIB)/freertos-10.1.1/include \
	-I$(LIB)/freertos-10.1.1/portable/GCC/ARM_CM4F
SRC := $(sort $(wildcard src/*.cpp))
OBJ := $(SRC:src/%.cpp=$(OUT)/%.o)
LAYOUT := src/patch_layout.json
TOOL := python3 tools/make_patch.py --prefix $(PREFIX)
LIBGCC = $(shell $(PREFIX)g++ -mcpu=cortex-m4 -mthumb -mfloat-abi=soft -print-libgcc-file-name)
LINK = $(PREFIX)ld --gc-sections -T $(1) -Map=$(basename $(2)).map -o $(2) $(OBJ) $(OUT)/hooks.o $(LIBGCC)

.PHONY: all check release firmware clean
.DELETE_ON_ERROR:

all: $(OUT)/waldorf-m.wmpatch

$(OUT)/%.o: src/%.cpp Makefile
	@mkdir -p $(OUT)
	$(PREFIX)g++ $(CXXFLAGS) -MMD -MP -c -o $@ $<

$(OUT)/version.o: VERSION

$(OUT)/hooks.S: $(LAYOUT) tools/make_patch.py
	@mkdir -p $(OUT)
	$(TOOL) hooks $(LAYOUT) $@

$(OUT)/hooks.o: $(OUT)/hooks.S
	$(PREFIX)as -o $@ $<

# A first link finds the sections nothing uses; the second puts the others in their places.
$(OUT)/dropped.txt: $(LAYOUT) $(OBJ) $(OUT)/hooks.o
	$(TOOL) script $(LAYOUT) $(OUT)/loose.ld $(OBJ) $(OUT)/hooks.o
	$(call LINK,$(OUT)/loose.ld,$(OUT)/loose.elf) --print-gc-sections 2> $@

$(OUT)/patch.ld: $(OUT)/dropped.txt
	$(TOOL) script $(LAYOUT) $@ $(OBJ) $(OUT)/hooks.o --first $(OUT)/loose.map $<

$(OUT)/patch.elf: $(OUT)/patch.ld
	$(call LINK,$<,$@)

$(OUT)/waldorf-m.wmpatch: $(OUT)/patch.elf VERSION
	$(TOOL) patch $(LAYOUT) $< $@ --version $(VERSION)

firmware:
	@test -n "$(M_FIRMWARE)" || { echo "Set M_FIRMWARE to Waldorf's M_FW_1_11.zip" >&2; exit 1; }

check: all firmware
	python3 tools/check_patch.py "$(M_FIRMWARE)"

release: check
	python3 tools/package_release.py "$(M_FIRMWARE)"

clean:
	rm -rf $(OUT) dist

-include $(OBJ:.o=.d)
