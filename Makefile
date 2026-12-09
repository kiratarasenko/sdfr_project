CC      ?= gcc
NASM    ?= nasm
CFLAGS  ?= -O2 -march=native
CFLAGS  += -std=c11 -D_DEFAULT_SOURCE -Wall -Wextra -Wpedantic -Isrc -MMD -MP
NASMFLAGS := -f elf64 -g -F dwarf
LDLIBS  := -lm
LDFLAGS += -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc

TARGET  := sdfr
BUILD   := build

SRC     := $(wildcard src/*.c src/*/*.c)
ASM     := $(wildcard asm/*.asm)
OBJ     := $(patsubst %.c,$(BUILD)/%.o,$(SRC)) $(patsubst %.asm,$(BUILD)/%.o,$(ASM))
DEP     := $(OBJ:.o=.d)

.PHONY: all clean run check bench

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

clean:
	rm -rf $(BUILD) $(TARGET)

-include $(DEP)
