# Makefile for FINCORE Banking System

CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2 -I./include

# Directories
SRC_DIR = src
BUILD_DIR = build
BIN_DIR = .dist

# Platform-specific link flags (Windows has no pthread; needs winsock for the HTTP server)
ifeq ($(OS),Windows_NT)
    LDFLAGS =
    SERVER_LDFLAGS = -lws2_32 -lwinmm
else
    LDFLAGS = -pthread
    SERVER_LDFLAGS = -pthread
endif

# Source files
SOURCES = $(SRC_DIR)/main.cpp $(SRC_DIR)/account.cpp $(SRC_DIR)/transaction.cpp \
          $(SRC_DIR)/frauddetection.cpp $(SRC_DIR)/server.cpp

# Object files
OBJECTS = $(BUILD_DIR)/main.o $(BUILD_DIR)/account.o $(BUILD_DIR)/transaction.o \
          $(BUILD_DIR)/frauddetection.o $(BUILD_DIR)/server.o

# HTTP server sources/objects (serves web/ frontend + JSON API; WinSock on
# Windows, BSD sockets + pthreads on Linux/macOS)
SERVER_SOURCES = $(SRC_DIR)/server_main.cpp $(SRC_DIR)/httpserver.cpp $(SRC_DIR)/account.cpp \
                  $(SRC_DIR)/transaction.cpp $(SRC_DIR)/frauddetection.cpp $(SRC_DIR)/server.cpp
SERVER_OBJECTS = $(BUILD_DIR)/server_main.o $(BUILD_DIR)/httpserver.o $(BUILD_DIR)/account.o \
                  $(BUILD_DIR)/transaction.o $(BUILD_DIR)/frauddetection.o $(BUILD_DIR)/server.o

# Target executables
TARGET = $(BIN_DIR)/fincore
SERVER_TARGET = $(BIN_DIR)/fincore_server

# Default target
all: directories $(TARGET)

# HTTP API server + web frontend
server: directories $(SERVER_TARGET)
	@echo "Starting FINCORE HTTP server..."
	@./$(SERVER_TARGET)

# Create necessary directories
directories:
	@mkdir -p $(BUILD_DIR)
	@mkdir -p $(BIN_DIR)
	@mkdir -p database
	@mkdir -p logs

# Link executable
$(TARGET): $(OBJECTS)
	@echo "Linking $@..."
	$(CXX) $(OBJECTS) $(LDFLAGS) -o $@
	@echo "✓ Build successful! Run with: $(TARGET)"

# Compile source files
$(BUILD_DIR)/main.o: $(SRC_DIR)/main.cpp include/server.h
	@echo "Compiling main.cpp..."
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/account.o: $(SRC_DIR)/account.cpp include/account.h include/logger.h include/utils.h
	@echo "Compiling account.cpp..."
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/transaction.o: $(SRC_DIR)/transaction.cpp include/transaction.h include/logger.h include/utils.h
	@echo "Compiling transaction.cpp..."
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/frauddetection.o: $(SRC_DIR)/frauddetection.cpp include/frauddetection.h include/logger.h include/utils.h
	@echo "Compiling frauddetection.cpp..."
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/server.o: $(SRC_DIR)/server.cpp include/server.h include/logger.h include/utils.h
	@echo "Compiling server.cpp..."
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Link HTTP server executable
$(SERVER_TARGET): $(SERVER_OBJECTS)
	@echo "Linking $@..."
	$(CXX) $(SERVER_OBJECTS) $(SERVER_LDFLAGS) -o $@
	@echo "✓ Build successful! Run with: $(SERVER_TARGET)"

$(BUILD_DIR)/server_main.o: $(SRC_DIR)/server_main.cpp include/httpserver.h
	@echo "Compiling server_main.cpp..."
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/httpserver.o: $(SRC_DIR)/httpserver.cpp include/httpserver.h include/lock.h include/server.h include/logger.h
	@echo "Compiling httpserver.cpp..."
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Run the application
run: $(TARGET)
	@echo "Starting FINCORE Banking System..."
	@./$(TARGET)

# Clean build artifacts
clean:
	@echo "Cleaning build artifacts..."
	@rm -rf $(BUILD_DIR)
	@rm -f $(BIN_DIR)/fincore
	@rm -f $(BIN_DIR)/fincore_server
	@echo "✓ Clean complete"

# Full clean (including data)
distclean: clean
	@echo "Removing database and logs..."
	@rm -rf database/*.dat
	@rm -rf logs/*.log
	@echo "✓ Distribution clean complete"

# Rebuild
rebuild: clean all

# Help target
help:
	@echo "FINCORE Banking System - Makefile Targets"
	@echo "==========================================="
	@echo "make all      - Build the project"
	@echo "make run      - Build and run the application"
	@echo "make clean    - Remove build artifacts"
	@echo "make distclean - Clean everything including data"
	@echo "make rebuild  - Clean and rebuild"
	@echo "make server   - Build and run the HTTP API server + web frontend"
	@echo "make help     - Show this help message"

.PHONY: all server directories run clean distclean rebuild help
