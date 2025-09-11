#ifndef SERVER_H
#define SERVER_H

#include "sham.h"

// Server-specific constants
#define MAX_FILENAME_LEN 256
#define CHAT_BUFFER_SIZE 1024

// Server modes
typedef enum {
    SERVER_FILE_TRANSFER,
    SERVER_CHAT
} server_mode_t;

// Server context structure
struct server_context {
    struct sham_connection conn;
    server_mode_t mode;
    char output_filename[MAX_FILENAME_LEN];
    FILE *output_file;
    int total_bytes_received;
    char chat_buffer[CHAT_BUFFER_SIZE];
};

// Function declarations
int parse_server_args(int argc, char *argv[], int *port, server_mode_t *mode, double *loss_rate);
void print_server_usage(const char *program_name);

// File transfer mode functions
int handle_file_transfer(struct server_context *ctx);
int receive_file(struct server_context *ctx);
void finalize_file_transfer(struct server_context *ctx);

// Chat mode functions
int handle_chat_mode(struct server_context *ctx);
int process_chat_input(struct server_context *ctx);
int send_chat_message(struct server_context *ctx, const char *message);

// Utility functions
void init_server_context(struct server_context *ctx, server_mode_t mode, double loss_rate);
void cleanup_server_context(struct server_context *ctx);
int setup_server_socket(int port);

// Signal handling
void setup_signal_handlers(void);
void cleanup_and_exit(int sig);

// Display functions
void display_client_message(struct server_context *ctx, const char *message);

// Logging functions specific to server
void log_server_event(struct server_context *ctx, const char *format, ...);

#endif // SERVER_H