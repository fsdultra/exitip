CC = gcc
VERSION ?= 1.1.0
CFLAGS = -Wall -Wextra -O2 -Iinclude -DEXITIP_VERSION=\"$(VERSION)\"

PREFIX ?= /usr/local
BINDIR ?= $(PREFIX)/bin

TARGET = exitip
SRCDIR = src
INCDIR = include
OBJDIR = build

SRCS = $(SRCDIR)/main.c $(SRCDIR)/server.c $(SRCDIR)/logger.c $(SRCDIR)/utils.c $(SRCDIR)/config.c
OBJS = $(OBJDIR)/main.o $(OBJDIR)/server.o $(OBJDIR)/logger.o $(OBJDIR)/utils.o $(OBJDIR)/config.o
HDRS = $(wildcard $(INCDIR)/*.h)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS)

$(OBJDIR)/%.o: $(SRCDIR)/%.c $(HDRS) | $(OBJDIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJDIR):
	mkdir -p $(OBJDIR)

install: $(TARGET)
	install -d $(DESTDIR)$(BINDIR)
	install -m 0755 $(TARGET) $(DESTDIR)$(BINDIR)

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/$(TARGET)

test: $(TARGET)
	python3 tests/test_exitip.py

clean:
	rm -rf $(OBJDIR) $(TARGET)

.PHONY: all test clean install uninstall
