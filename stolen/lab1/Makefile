APP := lab1
ROOT := $(CURDIR)
BIN_DIR := $(ROOT)/bin
BIN := $(BIN_DIR)/$(APP)

.PHONY: all build run clean

all: run

build: $(BIN_DIR)
	go build -o $(BIN) .

run: build
	$(BIN)

$(BIN_DIR):
	mkdir -p $(BIN_DIR)

clean:
	rm -rf $(BIN_DIR)
