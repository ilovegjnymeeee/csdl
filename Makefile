# Makefile ho tro Linux / WSL (dung mysql_config)
CC      := gcc
CFLAGS  := -std=c11 -Wall -Wextra -Wpedantic -Iinclude $(shell mysql_config --cflags 2>/dev/null)
LDFLAGS := $(shell mysql_config --libs 2>/dev/null)

SRCS    := src/main.c src/db.c src/timetable.c src/conflict.c src/plan.c src/prereq.c src/reports.c
TARGET  := build/tkb_cli

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(SRCS)
	@mkdir -p build
	$(CC) $(CFLAGS) $(SRCS) -o $(TARGET) $(LDFLAGS)

clean:
	rm -rf build
