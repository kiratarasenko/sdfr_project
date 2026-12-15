CC      ?= gcc
NASM    ?= nasm
CFLAGS  ?= -O2 -march=native
CFLAGS  += -std=c11 -D_DEFAULT_SOURCE -Wall -Wextra -Wpedantic -Isrc -MMD -MP
NASMFLAGS := -f elf64 -g -F dwarf
LDLIBS  := -lm
LDFLAGS += -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc

ifeq ($(SDL),1)
CFLAGS  += -DHAVE_SDL $(shell sdl2-config --cflags)
LDLIBS  += $(shell sdl2-config --libs)
endif

TARGET  := sdfr
BUILD   := build

SRC     := $(wildcard src/*.c src/*/*.c)
ASM     := $(wildcard asm/*.asm)
OBJ     := $(patsubst %.c,$(BUILD)/%.o,$(SRC)) $(patsubst %.asm,$(BUILD)/%.o,$(ASM))
DEP     := $(OBJ:.o=.d)

.PHONY: all clean run check bench video

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/%.o: %.asm
	@mkdir -p $(dir $@)
	$(NASM) $(NASMFLAGS) -MD $(BUILD)/$*.d -o $@ $<

run: $(TARGET)
	./$(TARGET)

check: $(TARGET)
	./$(TARGET) check

bench: $(TARGET)
	./$(TARGET) bench --runs 7 --csv bench.csv

video: $(TARGET)
	./$(TARGET) anim --anim grow --frames 150 -s 1280x720 -o frames/frame_%04d.png
	ffmpeg -y -framerate 30 -i frames/frame_%04d.png -c:v libx264 -pix_fmt yuv420p demo.mp4

clean:
	rm -rf $(BUILD) $(TARGET)

-include $(DEP)
