SHELL = /bin/sh
PYTHON ?= python3
HOSTCC ?= cc
ifneq ($(wildcard .tools/emulator/build/emucasiocalc),)
EMULATOR ?= $(CURDIR)/.tools/emulator/build/emucasiocalc
else
EMULATOR ?= emucasiocalc
endif
ifneq ($(wildcard .tools/local/bin/sh-elf-gcc),)
BIN := $(CURDIR)/.tools/local/bin/
export PATH := $(BIN):$(PATH)
endif
CC := $(BIN)sh-elf-gcc
COMMON := -std=c11 -Isrc -Igenerated -Wall -Wextra -Werror
CFLAGS := $(COMMON) -O2
CALCFLAGS := $(COMMON) -O3 -m4-nofpu -mb -Wa,--dsp -DFXCG50 -ffreestanding -fstrict-volatile-bitfields -fno-strict-aliasing -ffunction-sections -fdata-sections -nostdlib
LINK := -T"$$(fxsdk path lib)/fxcg50.ld" -Wl,--gc-sections,--start-group -lgint-cg -lc -lopenlibm -lgcc -Wl,--end-group
HEADERS := $(wildcard src/*.h)
TRACKS := src/race.c generated/courses.c
GRAPHICS := src/graphics.c src/car.c src/cockpit.c src/scene.c src/scenery.c src/landmarks.c generated/sky.c generated/fonts.c
MODEL := generated/car.inc generated/car_race.inc generated/car_chase.inc generated/car_ghost.inc \
         generated/car_gt.inc generated/car_gt_race.inc generated/car_gt_chase.inc generated/car_gt_ghost.inc

GAME := $(TRACKS) $(GRAPHICS) generated/rivals.c src/records.c src/clock.c src/game.c src/performance.c src/ui.c src/hud.c src/menus.c

.PHONY: all views drive gallery clean test sanitize check-g3a emulator-test history-test showcase-test rivals-test ultra-test rush-test verify play
all: DistHW/CasTrack.g3a
build generated DistHW:
	mkdir -p $@

generated/courses.c: tools/courses.py tools/rush.py | generated
	$(PYTHON) $<
build/rivals: tools/rivals.c $(TRACKS) src/race.h src/course.h | build
	$(HOSTCC) $(CFLAGS) $< $(TRACKS) -o $@
generated/rivals.c: build/rivals | generated
	$< > $@.tmp && mv $@.tmp $@
generated/car.inc: tools/car.py | generated
	$(PYTHON) $<
build/visibility: tools/visibility.c | build
	$(HOSTCC) $(CFLAGS) $< -lm -o $@
generated/car_race.inc: tools/car.py build/visibility | generated
	$(PYTHON) $< --race --visibility build/visibility
generated/car_chase.inc: tools/car.py build/visibility | generated
	$(PYTHON) $< --race --chase --visibility build/visibility
generated/car_ghost.inc: tools/car.py | generated
	$(PYTHON) $< --ghost
generated/car_gt.inc: tools/car.py | generated
	$(PYTHON) $< --gt
generated/car_gt_race.inc: tools/car.py build/visibility | generated
	$(PYTHON) $< --gt --race --visibility build/visibility
generated/car_gt_chase.inc: tools/car.py build/visibility | generated
	$(PYTHON) $< --gt --race --chase --visibility build/visibility
generated/car_gt_ghost.inc: tools/car.py | generated
	$(PYTHON) $< --gt --ghost
generated/sky.c: tools/art.py tools/skyline.py tools/horizons.py $(wildcard assets/fonts/*.ttf) | generated
	$(PYTHON) $<
generated/fonts.c: generated/sky.c
	@test -f $@ || $(PYTHON) tools/art.py

build/views: tests/views.c tests/screen.h tests/driver.h $(TRACKS) $(GRAPHICS) $(MODEL) $(HEADERS) | build
	$(HOSTCC) $(CFLAGS) tests/views.c $(TRACKS) $(GRAPHICS) -o $@
views: build/views
	$<
build/drive: tests/drive.c tests/driver.h $(TRACKS) $(HEADERS) | build
	$(HOSTCC) $(CFLAGS) tests/drive.c $(TRACKS) -o $@
drive: build/drive
	$<

generated/unselected.png: tools/icons.py | generated
	$(PYTHON) $<
generated/selected.png: generated/unselected.png
	@test -f $@ || $(PYTHON) tools/icons.py

build/gallery: tests/gallery.c tests/screen.h tests/driver.h $(GAME) $(MODEL) $(HEADERS) | build
	$(HOSTCC) $(CFLAGS) tests/gallery.c $(GAME) -o $@
gallery: build/gallery
	$<

build/CasTrack.elf: src/cg50.c $(GAME) $(MODEL) $(HEADERS) | build
	"$(CC)" $(CALCFLAGS) $< $(GAME) $(LINK) -Wl,-Map,build/CasTrack.map -o $@
	"$(BIN)sh-elf-size" $@
build/CasTrack.bin: build/CasTrack.elf
	"$(BIN)sh-elf-objcopy" -O binary -R .bss -R .gint.bss $< $@
DistHW/CasTrack.g3a: build/CasTrack.bin generated/unselected.png generated/selected.png | DistHW
	"$(BIN)fxgxa" --g3a -n CasTrack --internal=@CASTRK --version=01.00.0000 --icon-uns=generated/unselected.png --icon-sel=generated/selected.png $< -o $@

check-g3a: DistHW/CasTrack.g3a
	@"$(BIN)fxgxa" -d $< | awk '/^  OK / { n++ } NR<=16 { print } END { exit (n!=12) }'
emulator-test: check-g3a
	$(PYTHON) -u tests/emulator.py --emulator "$(EMULATOR)"
history-test: check-g3a
	$(PYTHON) -u tests/emulator.py --emulator "$(EMULATOR)" --history
showcase-test: check-g3a
	$(PYTHON) -u tests/emulator.py --emulator "$(EMULATOR)" --showcase
rivals-test: check-g3a
	$(PYTHON) -u tests/emulator.py --emulator "$(EMULATOR)" --rivals
ultra-test: check-g3a
	$(PYTHON) -u tests/emulator.py --emulator "$(EMULATOR)" --ultra
rush-test: check-g3a
	for i in 1 2 3; do $(PYTHON) -u tests/emulator.py --emulator "$(EMULATOR)" --rush $$i || exit 1; done

verify: test sanitize emulator-test

play: DistHW/CasTrack.g3a
	@mkdir -p .play/storage/fls0
	@cd .play && "$(EMULATOR)" --model cg50 --timing realistic ../$<

clean:
	rm -rf generated build

build/check: tests/check.c tests/driver.h $(GAME) $(MODEL) $(HEADERS) | build
	$(HOSTCC) $(CFLAGS) $< $(filter-out src/clock.c,$(GAME)) -o $@
test: build/check
	$<

SAN_FLAGS := -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all
build/check-san: tests/check.c tests/driver.h $(GAME) $(MODEL) $(HEADERS) | build
	$(HOSTCC) $(COMMON) $(SAN_FLAGS) $< $(filter-out src/clock.c,$(GAME)) -o $@
build/render-san: tests/render_check.c tests/driver.h $(TRACKS) $(GRAPHICS) $(MODEL) $(HEADERS) | build
	$(HOSTCC) $(COMMON) $(SAN_FLAGS) $< $(TRACKS) $(GRAPHICS) -o $@
sanitize: build/check-san build/render-san
	build/check-san
	build/render-san
