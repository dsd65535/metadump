SRC_DIR := src
BUILD_DIR := build
INCLUDE_DIR := include
BIN_DIR := bin

.SUFFIXES:

.PHONY: all clean

LDLIBS += -lcrypto
CFLAGS += -I$(INCLUDE_DIR)
CFLAGS += -Wall -Wextra -Wpedantic

all: $(BIN_DIR)/metadump $(BIN_DIR)/parse $(BIN_DIR)/draw_tree

$(BIN_DIR)/metadump: $(BUILD_DIR)/main.o $(BUILD_DIR)/common.o $(BUILD_DIR)/statx-wrapper.o
	mkdir -p $(@D)
	$(CC) $(LDFLAGS) $^ $(LOADLIBES) $(LDLIBS) -o $@

$(BUILD_DIR)/main.o: $(SRC_DIR)/main.c
	mkdir -p $(@D)
	$(CC) -c $(CPPFLAGS) $(CFLAGS) $^ -o $@

$(BUILD_DIR)/statx-wrapper.o: $(SRC_DIR)/statx-wrapper.c
	mkdir -p $(@D)
	$(CC) -c $(CPPFLAGS) $(CFLAGS) $^ -o $@

$(BIN_DIR)/parse: $(BUILD_DIR)/parse.o $(BUILD_DIR)/common.o
	mkdir -p $(@D)
	$(CC) $(LDFLAGS) $^ $(LOADLIBES) $(LDLIBS) -o $@

$(BUILD_DIR)/parse.o: $(SRC_DIR)/parse.c
	mkdir -p $(@D)
	$(CC) -c $(CPPFLAGS) $(CFLAGS) $^ -o $@

$(BIN_DIR)/draw_tree: $(BUILD_DIR)/draw_tree.o $(BUILD_DIR)/common.o
	mkdir -p $(@D)
	$(CC) $(LDFLAGS) $^ $(LOADLIBES) $(LDLIBS) -o $@

$(BUILD_DIR)/draw_tree.o: $(SRC_DIR)/draw_tree.c
	mkdir -p $(@D)
	$(CC) -c $(CPPFLAGS) $(CFLAGS) $^ -o $@

$(BUILD_DIR)/common.o: $(SRC_DIR)/common.c
	mkdir -p $(@D)
	$(CC) -c $(CPPFLAGS) $(CFLAGS) $^ -o $@

clean:
	rm -rf $(BUILD_DIR) $(BIN_DIR)
