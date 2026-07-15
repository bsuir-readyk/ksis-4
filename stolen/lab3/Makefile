ROOT := $(CURDIR)
BIN_DIR := $(ROOT)/bin
SERVER_BIN := $(BIN_DIR)/lab3-server
CLIENT_BIN := $(BIN_DIR)/lab3-client

.PHONY: all build build-server build-client run server client clean

all: run

build: build-server build-client

build-server: $(BIN_DIR)
	go build -o $(SERVER_BIN) ./server/main.go

build-client: $(BIN_DIR)
	go build -o $(CLIENT_BIN) ./client/main.go

run: server

server: build
	$(SERVER_BIN)

client: build-client
	$(CLIENT_BIN)

$(BIN_DIR):
	mkdir -p $(BIN_DIR)

clean:
	rm -rf $(BIN_DIR)
