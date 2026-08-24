CXX ?= g++
CPPFLAGS ?= -Isrc
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Wpedantic -O2

BUILD_DIR := build
SERVER := $(BUILD_DIR)/at-tty-server
TEST := $(BUILD_DIR)/pattern_matcher_test

SERVER_SOURCES := \
	src/main.cpp \
	src/pattern_matcher.cpp \
	src/expectations.cpp

TEST_SOURCES := \
	tests/pattern_matcher_test.cpp \
	src/pattern_matcher.cpp \
	src/expectations.cpp

.PHONY: all test clean

all: $(SERVER)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(SERVER): $(SERVER_SOURCES) | $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -o $@ $(SERVER_SOURCES)

$(TEST): $(TEST_SOURCES) | $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -o $@ $(TEST_SOURCES)

test: $(TEST)
	$(TEST)

clean:
	rm -rf $(BUILD_DIR)

