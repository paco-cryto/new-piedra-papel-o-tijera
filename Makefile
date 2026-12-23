CC := gcc
CXX := g++

CFLAGS := -std=c11 -O2 -Wall -Wextra -Wpedantic -Iinclude
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -Wpedantic -Iinclude

BUILD_DIR := build
TARGET := rps
TEST_TARGET := $(BUILD_DIR)/test_core

C_SRCS := src/rps_core.c
CPP_LIB_SRCS := src/ai.cpp src/save.cpp
CPP_APP_SRCS := src/game.cpp src/main.cpp

C_OBJS := $(BUILD_DIR)/rps_core.o
CPP_LIB_OBJS := $(BUILD_DIR)/ai.o $(BUILD_DIR)/save.o
CPP_APP_OBJS := $(BUILD_DIR)/game.o $(BUILD_DIR)/main.o
TEST_OBJ := $(BUILD_DIR)/test_core.o

.PHONY: all test run run-debug clean

all: $(TARGET)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/rps_core.o: src/rps_core.c include/rps_core.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/ai.o: src/ai.cpp include/ai.hpp include/rps_core.h | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/save.o: src/save.cpp include/save.hpp include/rps_core.h | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/game.o: src/game.cpp include/game.hpp include/ai.hpp include/save.hpp include/rps_core.h | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/main.o: src/main.cpp include/game.hpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/test_core.o: tests/test_core.cpp include/rps_core.h include/ai.hpp include/save.hpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(TARGET): $(C_OBJS) $(CPP_LIB_OBJS) $(CPP_APP_OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(TEST_TARGET): $(C_OBJS) $(CPP_LIB_OBJS) $(TEST_OBJ)
	$(CXX) $(CXXFLAGS) $^ -o $@

test: $(TEST_TARGET)
	./$(TEST_TARGET)

run: $(TARGET)
	./$(TARGET)

run-debug: $(TARGET)
	./$(TARGET) --debug

clean:
	rm -rf $(BUILD_DIR) $(TARGET)
