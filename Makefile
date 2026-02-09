CC ?= gcc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -pedantic
INCLUDES = -Iinclude

BIN_DIR = bin
OBJ_DIR = build

SOURCES = src/ObjectManager.c
OBJECTS = $(OBJ_DIR)/ObjectManager.o

DEMO_SRC = examples/object_manager_demo.c
DEMO_BIN = $(BIN_DIR)/object_manager_demo

all: $(DEMO_BIN)

$(OBJ_DIR):
	mkdir -p $(OBJ_DIR)

$(BIN_DIR):
	mkdir -p $(BIN_DIR)

$(OBJ_DIR)/ObjectManager.o: src/ObjectManager.c include/ObjectManager.h | $(OBJ_DIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(DEMO_BIN): $(OBJECTS) $(DEMO_SRC) | $(BIN_DIR)
	$(CC) $(CFLAGS) $(INCLUDES) $(DEMO_SRC) $(OBJECTS) -o $@

clean:
	rm -rf $(BIN_DIR) $(OBJ_DIR)

.PHONY: all clean
