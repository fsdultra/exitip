CC = gcc
CFLAGS = -Wall -Wextra -O2 -Iinclude

TARGET = pw
SRCDIR = src
OBJDIR = build

SRCS = $(SRCDIR)/main.c $(SRCDIR)/server.c $(SRCDIR)/logger.c $(SRCDIR)/utils.c
OBJS = $(OBJDIR)/main.o $(OBJDIR)/server.o $(OBJDIR)/logger.o $(OBJDIR)/utils.o

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS)

$(OBJDIR)/%.o: $(SRCDIR)/%.c | $(OBJDIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJDIR):
	mkdir -p $(OBJDIR)

clean:
	rm -rf $(OBJDIR) $(TARGET)

.PHONY: all clean
