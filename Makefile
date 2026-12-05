SRC_DIR     := src
BUILD_DIR   := build
INCLUDE_DIR := include
BIN_DIR     := bin

.SUFFIXES:

.PHONY: all clean

PROJECT_CPPFLAGS := -I$(INCLUDE_DIR) -D_GNU_SOURCE -MMD -MP
PROJECT_CFLAGS   := -std=c17

WARNINGS := -Wall -Wextra -Wpedantic \
        -Wshadow -Wformat=2 -Wstrict-prototypes -Wmissing-prototypes \
        -Wold-style-definition -Wwrite-strings -Wcast-qual -Wundef \
        -Wvla -Wpointer-arith

CFLAGS ?= -O2 -g

OBJS_metadump  := main.o common.o statx-wrapper.o
OBJS_parse     := parse.o common.o
OBJS_draw_tree := draw_tree.o common.o

BINS := metadump parse draw_tree
OBJS := $(sort $(OBJS_metadump) $(OBJS_parse) $(OBJS_draw_tree))

$(BIN_DIR)/metadump: LDLIBS += -lcrypto

all: $(addprefix $(BIN_DIR)/,$(BINS))

$(addprefix $(BIN_DIR)/,$(BINS)): | $(BIN_DIR)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(BIN_DIR)/metadump:  $(addprefix $(BUILD_DIR)/,$(OBJS_metadump))
$(BIN_DIR)/parse:     $(addprefix $(BUILD_DIR)/,$(OBJS_parse))
$(BIN_DIR)/draw_tree: $(addprefix $(BUILD_DIR)/,$(OBJS_draw_tree))

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	$(CC) $(PROJECT_CPPFLAGS) $(CPPFLAGS) $(WARNINGS) $(PROJECT_CFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD_DIR) $(BIN_DIR):
	mkdir -p $@

clean:
	rm -rf $(BUILD_DIR) $(BIN_DIR)

.DELETE_ON_ERROR:

-include $(wildcard $(BUILD_DIR)/*.d)
