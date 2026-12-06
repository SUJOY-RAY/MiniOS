# Makefile — MiniOS hosted runtime manager / launcher (Windows)
#
# Target: hosted Windows (MinGW-w64). Compiles runtime_manager.c,
# format_detector.c, application_launcher.c and the launcher test driver.
#
# NOTE: The native kernel (Milestone 2+) will use a separate x86_64-elf
# cross-compiler and Limine — that is not part of this Makefile.

CC      ?= gcc
CFLAGS  ?= -Wall -Wextra -std=c11 -O2 -g
LDFLAGS ?=

INCLUDES = -Isystem/abi -Isystem/runtime/manager

SRCS = system/runtime/manager/format_detector.c \
       system/runtime/manager/runtime_manager.c \
       system/runtime/manager/application_launcher.c \
       runtime-tests/launcher.c

OBJS = $(SRCS:.c=.o)

TARGET = launcher.exe

.PHONY: all clean run-java run-node

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) $(INCLUDES) -o $@ $(OBJS) $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

run-java: $(TARGET)
	./$(TARGET) runtime-tests/java/Hello.java

run-node: $(TARGET)
	./$(TARGET) runtime-tests/node/hello.js

clean:
	del /Q $(OBJS) $(TARGET) 2>nul || true
