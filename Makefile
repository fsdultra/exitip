CC = gcc
CFLAGS = -Wall -Wextra -O2 -Iinclude

PREFIX ?= /usr/local
BINDIR ?= $(PREFIX)/bin

TARGET = pw
SRCDIR = src
OBJDIR = build

SRCS = $(SRCDIR)/main.c $(SRCDIR)/server.c $(SRCDIR)/logger.c $(SRCDIR)/utils.c $(SRCDIR)/config.c
OBJS = $(OBJDIR)/main.o $(OBJDIR)/server.o $(OBJDIR)/logger.o $(OBJDIR)/utils.o $(OBJDIR)/config.o

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS)

$(OBJDIR)/%.o: $(SRCDIR)/%.c | $(OBJDIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJDIR):
	mkdir -p $(OBJDIR)

install: $(TARGET)
	install -d $(DESTDIR)$(BINDIR)
	install -m 0755 $(TARGET) $(DESTDIR)$(BINDIR)

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/$(TARGET)

clean:
	rm -rf $(OBJDIR) $(TARGET)

.PHONY: all clean install uninstall
