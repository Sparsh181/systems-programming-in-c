CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -D_POSIX_C_SOURCE=200809L
LDFLAGS = -lssl -lcrypto

# Object files
SHAM_OBJ = sham.o
SERVER_OBJ = server.o $(SHAM_OBJ)
CLIENT_OBJ = client.o $(SHAM_OBJ)

# Executables
SERVER = server
CLIENT = client

.PHONY: all clean test

all: $(SERVER) $(CLIENT)

$(SERVER): $(SERVER_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(CLIENT): $(CLIENT_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

sham.o: sham.c sham.h
	$(CC) $(CFLAGS) -c sham.c

server.o: server.c server.h sham.h
	$(CC) $(CFLAGS) -c server.c

client.o: client.c client.h sham.h
	$(CC) $(CFLAGS) -c client.c

clean:
	rm -f *.o $(SERVER) $(CLIENT) server_log.txt client_log.txt received_file

# Test targets
test: test-file test-chat

test-file: $(SERVER) $(CLIENT)
	@echo "Testing file transfer mode..."
	@echo "Start server with: ./server 8080"
	@echo "Start client with: ./client 127.0.0.1 8080 testfile.txt received_file.txt"
	@echo "Or with loss simulation: ./client 127.0.0.1 8080 testfile.txt received_file.txt 0.1"

test-chat: $(SERVER) $(CLIENT)
	@echo "Testing chat mode..."
	@echo "Start server with: ./server 8080 --chat"
	@echo "Start client with: ./client 127.0.0.1 8080 --chat"
	@echo "Or with loss simulation: ./client 127.0.0.1 8080 --chat 0.1"

# Create a test file
testfile.txt:
	@echo "Creating test file..."
	@dd if=/dev/urandom of=testfile.txt bs=1024 count=10 2>/dev/null
	@echo "Test file created (10KB)"

# Debug build
debug: CFLAGS += -g -DDEBUG
debug: all

# Install dependencies (Ubuntu/Debian)
install-deps:
	sudo apt-get update
	sudo apt-get install build-essential libssl-dev

# Help
help:
	@echo "Available targets:"
	@echo "  all          - Build both server and client"
	@echo "  server       - Build server only"
	@echo "  client       - Build client only"
	@echo "  clean        - Remove build artifacts"
	@echo "  test         - Show test commands"
	@echo "  test-file    - Show file transfer test commands"
	@echo "  test-chat    - Show chat mode test commands"
	@echo "  testfile.txt - Create a test file for transfer"
	@echo "  debug        - Build with debug symbols"
	@echo "  install-deps - Install required dependencies (Ubuntu/Debian)"
	@echo "  help         - Show this help message"
	@echo ""
	@echo "Usage examples:"
	@echo "  File Transfer:"
	@echo "    Terminal 1: ./server 8080"
	@echo "    Terminal 2: ./client 127.0.0.1 8080 input.txt output.txt"
	@echo ""
	@echo "  Chat Mode:"
	@echo "    Terminal 1: ./server 8080 --chat"
	@echo "    Terminal 2: ./client 127.0.0.1 8080 --chat"
	@echo ""
	@echo "  With Logging (set environment variable):"
	@echo "    export RUDP_LOG=1"
	@echo "    ./server 8080"
	@echo ""
	@echo "  With Packet Loss Simulation:"
	@echo "    ./server 8080 0.1      # 10% loss rate"
	@echo "    ./client 127.0.0.1 8080 --chat 0.1"