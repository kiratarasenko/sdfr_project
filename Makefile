CC        ?= gcc
NASM      ?= nasm

CFLAGS    ?= -O2 -march=native
LDFLAGS   ?=
NASMFLAGS ?= -g -F dwarf

BASE_CFLAGS := -std=c11 -D_DEFAULT_SOURCE -Wall -Wextra -Wpedantic -Isrc -MMD -MP
WRAP_FLAGS  := -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc
LDLIBS      := -lm

ifeq ($(SDL),1)
BASE_CFLAGS += -DHAVE_SDL $(shell sdl2-config --cflags)
LDLIBS      += $(shell sdl2-config --libs)
endif

TARGET  := sdfr
BUILD   := build

SRC     := $(wildcard src/*.c src/*/*.c)
ASM     := $(wildcard src/asm/*.asm)
OBJ     := $(patsubst %.c,$(BUILD)/%.o,$(SRC)) $(patsubst %.asm,$(BUILD)/%.o,$(ASM))
DEP     := $(OBJ:.o=.d)

SANITIZE := -O1 -g -march=native -fno-omit-frame-pointer -fsanitize=address,undefined

.PHONY: all clean run check test bench gallery video debug help

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) $(LDFLAGS) $(WRAP_FLAGS) -o $@ $^ $(LDLIBS)

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(BASE_CFLAGS) $(CFLAGS) -c -o $@ $<

$(BUILD)/%.o: %.asm
	@mkdir -p $(dir $@)
	$(NASM) -f elf64 $(NASMFLAGS) -MD $(BUILD)/$*.d -o $@ $<

run: $(TARGET)
	./$(TARGET)

check: $(TARGET)
	./$(TARGET) check

test: $(TARGET)
	bash tests/limits.sh

bench: $(TARGET)
	./$(TARGET) bench --runs 7 --csv bench.csv

gallery: $(TARGET)
	bash examples/gallery.sh

video: $(TARGET)
	./$(TARGET) anim --anim grow --frames 150 -s 1280x720 -o frames/frame_%04d.png
	ffmpeg -y -framerate 30 -i frames/frame_%04d.png -c:v libx264 -pix_fmt yuv420p demo.mp4

debug:
	$(MAKE) clean
	$(MAKE) CFLAGS="$(SANITIZE)" LDFLAGS="-fsanitize=address,undefined"

help:
	@echo "make            — сборка (оптимизированная, -O2 -march=native)"
	@echo "make SDL=1      — сборка с окном SDL2 (команда sdfr view)"
	@echo "make debug      — сборка с AddressSanitizer и UBSan"
	@echo "make check      — самопроверка ASM против C"
	@echo "make test       — проверка границ параметров (tests/limits.sh)"
	@echo "make bench      — бенчмарк, результаты дописываются в bench.csv"
	@echo "make gallery    — примеры сцен и крайние значения в gallery/"
	@echo "make video      — 150 кадров роста здания и demo.mp4 (нужен ffmpeg)"
	@echo "make clean      — удалить build/ и sdfr"

clean:
	rm -rf $(BUILD) $(TARGET)

-include $(DEP)
