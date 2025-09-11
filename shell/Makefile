CC = gcc
CFLAGS = -std=c99 -D_POSIX_C_SOURCE=200809L -D_XOPEN_SOURCE=700 -Wall -Wextra -Werror -Wno-unused-parameter -fno-asm -Iinclude
TARGET = shell.out
SRCDIR = src
SOURCES = $(SRCDIR)/main.c $(SRCDIR)/prompt.c $(SRCDIR)/parser.c $(SRCDIR)/builtins.c $(SRCDIR)/execution.c $(SRCDIR)/jobs.c $(SRCDIR)/logs.c $(SRCDIR)/signals.c
OBJECTS = $(SOURCES:.c=.o)

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) -o $@ $^

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJECTS) $(TARGET)

.PHONY: all clean

