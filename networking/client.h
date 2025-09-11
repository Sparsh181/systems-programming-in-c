#ifndef CLIENT_H
#define CLIENT_H

#include "sham.h"

// Client-specific constants
#define MAX_FILENAME_LEN 256
#define CHAT_BUFFER_SIZE 1024
#define MAX_HOSTNAME_LEN 256

// Client modes
typedef enum {
    CLIENT_FILE_TRANSFER,
    CLIENT_CHAT
} client_mode_t;

// Client context structure
struct client_context {
    struct sham_connection conn;
    client_mode_t mode;
    char server_ip[MAX_HOSTNAME_LEN];
    int server_port;
    char input_filename[MAX_FILENAME_LEN];
    char output_filename[MAX_FILENAME_LEN];
    FILE *input_file;
    long file_size;
    long bytes_sent;
    char chat_buffer[CHAT_BUFFER_SIZE];
};

// Function declarations
int parse_client_args(int argc, char *argv[], struct client_context *ctx, double *loss_rate);
void print_client_usage(const char *program_name);

// File transfer mode functions
int handle_file_transfer(struct client_context *ctx);
int send_file(struct client_context *ctx);
long get_file_size(const char *filename);

// Chat mode functions
int handle_chat_mode(struct client_context *ctx);
int process_chat_input(struct client_context *ctx);
int send_chat_message(struct client_context *ctx, const char *message);
void display_server_message(struct client_context *ctx, const char *message);
int handle_quit_command(struct client_context *ctx);

// Connection management
int establish_connection(struct client_context *ctx);
void cleanup_client_context(struct client_context *ctx);

// Utility functions
void init_client_context(struct client_context *ctx);
int validate_file_access(const char *filename);
void display_transfer_progress(long bytes_sent, long total_bytes);

// Input/Output handling
int setup_non_blocking_stdin(void);
int restore_stdin(void);
int read_user_input(char *buffer, size_t buffer_size);

// Logging functions specific to client
void log_client_event(struct client_context *ctx, const char *format, ...);

#endif // CLIENT_H