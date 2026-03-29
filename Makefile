# ============================================================================
#  MiniDocker — Lightweight Container Runtime
#  Makefile
# ============================================================================
#
#  Targets:
#    make          — Build the minidocker binary
#    make clean    — Remove built files
#    make setup    — Download Alpine Linux rootfs
#    make help     — Show available targets
#
# ============================================================================

CC       = gcc
CFLAGS   = -Wall -Wextra -Werror -std=gnu11 -Iinclude -g
LDFLAGS  =

SRC_DIR  = src
INC_DIR  = include
TARGET   = minidocker

# Source files (order matters: dependencies first)
SRCS     = $(SRC_DIR)/main.c       \
           $(SRC_DIR)/namespace.c   \
           $(SRC_DIR)/cgroup.c      \
           $(SRC_DIR)/network.c     \
           $(SRC_DIR)/filesystem.c

# Object files
OBJS     = $(SRCS:.c=.o)

# Header files (for dependency tracking)
HDRS     = $(INC_DIR)/container.h   \
           $(INC_DIR)/namespace.h    \
           $(INC_DIR)/cgroup.h       \
           $(INC_DIR)/network.h      \
           $(INC_DIR)/filesystem.h

# ──────────────────────────────────────────────────────────────────────────────

.PHONY: all clean setup help

all: $(TARGET)
	@echo ""
	@echo "  ✔  Build successful! Binary: ./$(TARGET)"
	@echo ""
	@echo "  Next steps:"
	@echo "    1. Run 'make setup' to download Alpine Linux rootfs (if not done)"
	@echo "    2. Run 'sudo ./$(TARGET) run /bin/sh' to start a container"
	@echo ""

# Link all object files into the final binary
$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^

# Compile each .c into .o (all depend on all headers for simplicity)
$(SRC_DIR)/%.o: $(SRC_DIR)/%.c $(HDRS)
	$(CC) $(CFLAGS) -c -o $@ $<

# Download and extract Alpine Linux rootfs
setup:
	@echo "  ▶  Downloading Alpine Linux rootfs..."
	@bash setup_rootfs.sh
	@echo "  ✔  Rootfs ready!"

# Clean build artifacts
clean:
	rm -f $(TARGET) $(OBJS)
	@echo "  ✔  Clean complete"

# Help
help:
	@echo ""
	@echo "  MiniDocker — Build Targets"
	@echo "  ──────────────────────────────────────"
	@echo "  make          Build the minidocker binary"
	@echo "  make clean    Remove built files"
	@echo "  make setup    Download Alpine Linux rootfs"
	@echo "  make help     Show this help message"
	@echo ""
	@echo "  Usage:"
	@echo "    make && make setup"
	@echo "    sudo ./minidocker run /bin/sh"
	@echo ""
