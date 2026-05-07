CC := gcc
CFLAGS := -Wall -Wextra -pthread -std=c11
INCLUDES := -Iinclude
BIN_DIR := bin
SRC_DIR := src

ADMISSIONS_SRC := $(SRC_DIR)/admissions.c \
	$(SRC_DIR)/allocator.c \
	$(SRC_DIR)/queue.c \
	$(SRC_DIR)/ipc.c \
	$(SRC_DIR)/utils.c \
	$(SRC_DIR)/scheduler.c

PATIENT_SRC := $(SRC_DIR)/patient_simulator.c \
	$(SRC_DIR)/ipc.c \
	$(SRC_DIR)/utils.c

all: $(BIN_DIR)/admissions $(BIN_DIR)/patient_simulator

$(BIN_DIR):
	mkdir -p $(BIN_DIR)

$(BIN_DIR)/admissions: $(ADMISSIONS_SRC) | $(BIN_DIR)
	$(CC) $(CFLAGS) $(INCLUDES) $^ -o $@

$(BIN_DIR)/patient_simulator: $(PATIENT_SRC) | $(BIN_DIR)
	$(CC) $(CFLAGS) $(INCLUDES) $^ -o $@

run: all
	./scripts/start_hospital.sh

test: all
	./scripts/stress_test.sh

clean:
	rm -f $(BIN_DIR)/*

.PHONY: all run test clean
