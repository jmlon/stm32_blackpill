# Build and flash sketches for the STM32F411CE "Black Pill" via ST-Link or the
# built-in USB DFU bootloader.
#
# Each sketch is a directory holding a like-named .ino, per Arduino convention:
#
#     blink/blink.ino
#     serial-echo/serial-echo.ino
#     audio/fmsynth/fmsynth.ino
#
# New directories are picked up automatically, at the repo root or inside a
# group directory in SKETCH_GROUPS -- a new group is the only edit needed.
#
#     make                        build every sketch
#     make blink                  build one
#     make flash-blink            build, verify and flash one (via ST-Link by default)
#     make UPLOAD=dfu flash-blink build, verify and flash one via USB DFU (BOOT0 + NRST)
#     make flash                  flash $(SKETCH) (default: $(SKETCH))
#     make list                   show discovered sketches
#     make probe                  identify the attached ST-Link (or DFU devices with UPLOAD=dfu)
#     make clean                  remove all build output

# Upload method for sketches:
#   stlink - flash at 0x08000000 via ST-Link (default)
#   dfu    - flash at 0x08000000 over USB via the built-in ST ROM DFU bootloader
UPLOAD ?= stlink

# usb=CDCgen routes the generic `Serial` over the USB-C port (/dev/ttyACM0)
# instead of a U(S)ART.
FQBN       := STMicroelectronics:stm32:GenF4:pnum=BLACKPILL_F411CE,usb=CDCgen
BUILD_DIR  := build
FLASH_ADDR := 0x08000000

ifeq ($(UPLOAD),stlink)
  flash_cmd = st-flash --reset write $(1) $(FLASH_ADDR)
  probe_cmd = st-info --probe
else ifeq ($(UPLOAD),dfu)
  flash_cmd = dfu-util -d 0483:df11 -a 0 -s $(FLASH_ADDR):leave -D $(1)
  probe_cmd = dfu-util -l
else
  $(error Unknown UPLOAD='$(UPLOAD)' (expected stlink or dfu))
endif

# Initial stack pointer expected in the vector table: top of the F411CE's
# 128 KB SRAM. Guards against flashing an image built for another MCU.
EXPECTED_SP := 20020000

# A directory is a sketch only if it contains <dir>/<dir>.ino.
# Sketches may live at the repo root or one level under a group directory
# listed in SKETCH_GROUPS.  Sketch names must be unique across all of them.
SKETCH_GROUPS := modules audio
dirname  = $(notdir $(patsubst %/,%,$1))
SKETCH_DIRS := $(sort $(foreach d,$(wildcard */) $(foreach g,$(SKETCH_GROUPS),$(wildcard $(g)/*/)), \
                 $(if $(wildcard $(d)$(call dirname,$(d)).ino),$(d))))
SKETCHES := $(foreach d,$(SKETCH_DIRS),$(call dirname,$(d)))
sketchdir = $(filter $(1)/ %/$(1)/,$(SKETCH_DIRS))

# Sketch used by the bare `flash` and `check` targets.
SKETCH ?= $(firstword $(SKETCHES))

.PHONY: all list probe clean flash check

all: $(SKETCHES)

# A sketch may ship a build-flags.txt with extra compiler flags (e.g. library
# configuration macros normally set via a global header, or -O2), a
# compat.h force-included ahead of every translation unit (e.g. to patch
# missing declarations in a third-party library without editing it), and/or
# a compat_includes/ directory added to the include search path (e.g. to
# shim a missing/case-mismatched header a library expects).  They apply to
# every C and C++ translation unit, libraries included, since many libraries
# (AMY, for one) are written in C.
extra_flags = $(strip \
  $(if $(wildcard $(call sketchdir,$(1))build-flags.txt),$(file <$(call sketchdir,$(1))build-flags.txt)) \
  $(if $(wildcard $(call sketchdir,$(1))compat.h),-include $(abspath $(call sketchdir,$(1))compat.h)) \
  $(if $(wildcard $(call sketchdir,$(1))compat_includes/),-I$(abspath $(call sketchdir,$(1))compat_includes)))

# Per-sketch build, check and flash targets.
define SKETCH_RULES
$(BUILD_DIR)/$(1)/$(1).ino.bin: $(wildcard $(call sketchdir,$(1))*.ino $(call sketchdir,$(1))*.h $(call sketchdir,$(1))*.cpp $(call sketchdir,$(1))*.c $(call sketchdir,$(1))build-flags.txt)
	arduino-cli compile -b "$(FQBN)" --output-dir $(BUILD_DIR)/$(1) $(if $(call extra_flags,$(1)),--build-property "compiler.c.extra_flags=$(call extra_flags,$(1))" --build-property "compiler.cpp.extra_flags=$(call extra_flags,$(1))") $(call sketchdir,$(1))

.PHONY: $(1) check-$(1) flash-$(1)

$(1): $(BUILD_DIR)/$(1)/$(1).ino.bin

check-$(1): $(BUILD_DIR)/$(1)/$(1).ino.bin
	@./tools/check-sp.sh $$< $(EXPECTED_SP)

flash-$(1): check-$(1)
	$(call flash_cmd,$(BUILD_DIR)/$(1)/$(1).ino.bin)
endef

$(foreach s,$(SKETCHES),$(eval $(call SKETCH_RULES,$(s))))

# Convenience aliases for the default sketch.
check: check-$(SKETCH)
flash: flash-$(SKETCH)

list:
	@printf '%s\n' $(SKETCHES) | sed 's/^/  /'
	@echo "default (SKETCH): $(SKETCH)"
	@echo "upload (UPLOAD): $(UPLOAD)"

probe:
	$(probe_cmd)

clean:
	rm -rf $(BUILD_DIR)
