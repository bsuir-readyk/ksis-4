ROOT := $(CURDIR)
BIN_DIR := $(ROOT)/bin
SERVER_DIR := server
CLIENT_DIR := client
SERVER_BIN := $(BIN_DIR)/lab2-server
CLIENT_BIN := $(BIN_DIR)/lab2-client

.PHONY: all build build-server build-client run server client clean

all: run

build: build-server build-client

build-server: $(BIN_DIR)
	cd $(SERVER_DIR) && go build -o $(SERVER_BIN) .

build-client: $(BIN_DIR)
	cd $(CLIENT_DIR) && go build -o $(CLIENT_BIN) .

run: server

server: build
	cd $(SERVER_DIR) && $(SERVER_BIN)

client: build-client
	cd $(CLIENT_DIR) && $(CLIENT_BIN)

$(BIN_DIR):
	mkdir -p $(BIN_DIR)

clean:
	rm -rf $(BIN_DIR)
