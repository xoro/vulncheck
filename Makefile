# SPDX-License-Identifier: BSD-2-Clause
# Copyright (c) 2026, Timo Pallach (timo@pallach.de)
#
# Makefile for vulncheck - Intentionally vulnerable HTTP server.
#
# This Makefile is written in portable POSIX make syntax so that it
# works with both GNU make and BSD make without modification.
#
# Targets:
#   all   (default)  Compile the vulncheck binary from main.c.
#   run              Build (if needed) and start the server on port 8080.
#   clean            Remove the compiled binary.
#
# The compiler defaults to "cc", which resolves to the system compiler
# on any POSIX system (clang on macOS, gcc on most Linux distros).
# Override with: make CC=gcc
#
# Examples:
#   make                  # build
#   make run              # build and run
#   make clean            # remove binary
#   make CC=gcc           # build with gcc explicitly
#   make CFLAGS="-g -O0"  # build with debug flags

CC = cc
CFLAGS = -Wall -Wextra -O2
TARGET = vulncheck

all: $(TARGET)

$(TARGET): main.c
	$(CC) $(CFLAGS) -o $(TARGET) main.c

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET)
