# ============================================================
# Makefile for UPS Project
# Builds both Process 1 (network) and Process 2 (control/UI)
#
# Author: Noridel Herron
# ============================================================

CC = gcc
CFLAGS = -Wall -Wextra -pthread -O2 -I../include
LDFLAGS = -pthread -lrt

# Process 1 (Network Controller)
TARGET1 = ups_process1
SRCS1 = main_process1.c \
        network.c \
        command.c \
        ipc.c \
        process1_utils.c
OBJS1 = $(SRCS1:.c=.o)

# Process 2 (Control and UI)
TARGET2 = ups_process2
SRCS2 = main_process2.c \
        ipc_rx_thread.c \
        logic_thread.c \
        lcd_thread.c \
        led_thread.c \
        process2_shared.c \
        process2_helpers.c \
        ipc.c
OBJS2 = $(SRCS2:.c=.o)

# WiringPi is needed for GPIO/LED control on Raspberry Pi
LDFLAGS_P2 = $(LDFLAGS) -lwiringPi

# Build both processes by default
all: $(TARGET1) $(TARGET2)

# Process 1 build
$(TARGET1): $(OBJS1)
	@echo "Linking Process 1..."
	$(CC) $(OBJS1) -o $(TARGET1) $(LDFLAGS)
	@echo "Process 1 built successfully: $(TARGET1)"

# Process 2 build
$(TARGET2): $(OBJS2)
	@echo "Linking Process 2..."
	$(CC) $(OBJS2) -o $(TARGET2) $(LDFLAGS_P2)
	@echo "Process 2 built successfully: $(TARGET2)"

# Generic object file rule
%.o: %.c
	@echo "Compiling $<..."
	$(CC) $(CFLAGS) -c $< -o $@

# Clean build artifacts
clean:
	@echo "Cleaning build artifacts..."
	rm -f $(OBJS1) $(OBJS2) $(TARGET1) $(TARGET2)
	@echo "Build artifacts cleaned"

# Clean IPC resources (shared memory and semaphores)
clean-ipc:
	@echo "Cleaning IPC resources..."
	rm -f /dev/shm/packet_shm
	rm -f /dev/shm/sem.packet_sem
	@echo "IPC resources cleaned"

# Full clean (build + IPC)
clean-all: clean clean-ipc
	@echo "Full clean completed"

# Install targets (optional - for deployment)
install: all
	@echo "Installing UPS processes..."
	sudo cp $(TARGET1) /usr/local/bin/
	sudo cp $(TARGET2) /usr/local/bin/
	@echo "Installation complete"

# Uninstall
uninstall:
	@echo "Uninstalling UPS processes..."
	sudo rm -f /usr/local/bin/$(TARGET1)
	sudo rm -f /usr/local/bin/$(TARGET2)
	@echo "Uninstallation complete"

# Run Process 1 (network controller)
run1: $(TARGET1) clean-ipc
	@echo "Starting Process 1..."
	./$(TARGET1)

# Run Process 2 (control/UI)
run2: $(TARGET2)
	@echo "Starting Process 2..."
	./$(TARGET2)

# Debug builds with symbols
debug: CFLAGS += -g -DDEBUG
debug: clean all
	@echo "Debug build complete"

# Help target
help:
	@echo "UPS Project Makefile"
	@echo "===================="
	@echo "Targets:"
	@echo "  all         - Build both processes (default)"
	@echo "  clean       - Remove build artifacts"
	@echo "  clean-ipc   - Remove shared memory/semaphores"
	@echo "  clean-all   - Clean everything"
	@echo "  install     - Install to /usr/local/bin (requires sudo)"
	@echo "  uninstall   - Remove from /usr/local/bin (requires sudo)"
	@echo "  run1        - Clean IPC and run Process 1"
	@echo "  run2        - Run Process 2"
	@echo "  debug       - Build with debug symbols"
	@echo "  help        - Show this help message"
	@echo ""
	@echo "Usage:"
	@echo "  make              # Build both processes"
	@echo "  make clean-all    # Clean everything"
	@echo "  make run1         # Start network controller"
	@echo "  make run2         # Start control/UI (in another terminal)"

.PHONY: all clean clean-ipc clean-all install uninstall run1 run2 debug help