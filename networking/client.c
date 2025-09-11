#include "client.h"
#include <signal.h>
#include <termios.h>

static struct client_context *global_ctx = NULL;
static struct termios orig_termios;
static int termios_saved = 0;

void cleanup_and_exit(int sig) {
    if (global_ctx) {
        cleanup_client_context(global_ctx);
    }
    if (termios_saved) {
        tcsetattr(STDIN_FILENO, TCSANOW, &orig_termios);
    }
    exit(0);
}

int parse_client_args(int argc, char *argv[], struct client_context *ctx, double *loss_rate) {
    if (argc < 3) {
        return -1;
    }
    
    strcpy(ctx->server_ip, argv[1]);
    ctx->server_port = atoi(argv[2]);
    *loss_rate = 0.0;
    
    if (argc > 3 && strcmp(argv[3], "--chat") == 0) {
        ctx->mode = CLIENT_CHAT;
        // Check for loss rate after --chat
        if (argc > 4) {
            *loss_rate = atof(argv[4]);
        }
    } else if (argc >= 5) {
        // File transfer mode
        ctx->mode = CLIENT_FILE_TRANSFER;
        strcpy(ctx->input_filename, argv[3]);
        strcpy(ctx->output_filename, argv[4]);
        
        // Check for loss rate
        if (argc > 5) {
            *loss_rate = atof(argv[5]);
        }
    } else {
        return -1;
    }
    
    if (*loss_rate < 0.0 || *loss_rate > 1.0) {
        fprintf(stderr, "Loss rate must be between 0.0 and 1.0\n");
        return -1;
    }
    
    return 0;
}

void print_client_usage(const char *program_name) {
    printf("Usage:\n");
    printf("  File Transfer: %s <server_ip> <server_port> <input_file> <output_file_name> [loss_rate]\n", program_name);
    printf("  Chat Mode:     %s <server_ip> <server_port> --chat [loss_rate]\n", program_name);
    printf("\n");
    printf("  <server_ip>       : IP address of the server\n");
    printf("  <server_port>     : Port number of the server\n");
    printf("  <input_file>      : File to send (file transfer mode)\n");
    printf("  <output_file_name>: Name for received file (file transfer mode)\n");
    printf("  --chat            : Enable chat mode\n");
    printf("  [loss_rate]       : Packet loss probability (0.0-1.0, optional)\n");
}

void init_client_context(struct client_context *ctx) {
    memset(ctx, 0, sizeof(struct client_context));
    ctx->mode = CLIENT_FILE_TRANSFER;
    
    // Create UDP socket
    ctx->conn.sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (ctx->conn.sockfd < 0) {
        perror("socket creation failed");
        exit(1);
    }
    
    // Set socket to non-blocking
    int flags = fcntl(ctx->conn.sockfd, F_GETFL, 0);
    fcntl(ctx->conn.sockfd, F_SETFL, flags | O_NONBLOCK);
}

void cleanup_client_context(struct client_context *ctx) {
    if (ctx->input_file) {
        fclose(ctx->input_file);
        ctx->input_file = NULL;
    }
    
    if (ctx->conn.sockfd >= 0) {
        close(ctx->conn.sockfd);
        ctx->conn.sockfd = -1;
    }
    
    cleanup_connection(&ctx->conn);
}

int validate_file_access(const char *filename) {
    if (access(filename, R_OK) != 0) {
        perror("File access error");
        return -1;
    }
    return 0;
}

long get_file_size(const char *filename) {
    FILE *file = fopen(filename, "rb");
    if (!file) {
        return -1;
    }
    
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fclose(file);
    
    return size;
}

void display_transfer_progress(long bytes_sent, long total_bytes) {
    if (total_bytes > 0) {
        int percent = (int)((bytes_sent * 100) / total_bytes);
        printf("\rProgress: %d%% (%ld/%ld bytes)", percent, bytes_sent, total_bytes);
        fflush(stdout);
    }
}

int establish_connection(struct client_context *ctx) {
    return sham_connect(&ctx->conn, ctx->server_ip, ctx->server_port);
}

int handle_file_transfer(struct client_context *ctx) {
    printf("Starting file transfer: %s\n", ctx->input_filename);
    
    if (validate_file_access(ctx->input_filename) < 0) {
        return -1;
    }
    
    ctx->file_size = get_file_size(ctx->input_filename);
    if (ctx->file_size < 0) {
        fprintf(stderr, "Failed to get file size\n");
        return -1;
    }
    
    printf("File size: %ld bytes\n", ctx->file_size);
    
    if (send_file(ctx) < 0) {
        fprintf(stderr, "File transfer failed\n");
        return -1;
    }
    
    printf("\nFile transfer completed successfully\n");
    return 0;
}

int send_file(struct client_context *ctx) {
    ctx->input_file = fopen(ctx->input_filename, "rb");
    if (!ctx->input_file) {
        perror("Failed to open input file");
        return -1;
    }
    
    char buffer[MAX_PAYLOAD_SIZE];
    size_t bytes_read;
    
    while ((bytes_read = fread(buffer, 1, sizeof(buffer), ctx->input_file)) > 0) {
        if (sham_send_data(&ctx->conn, buffer, bytes_read) < 0) {
            fprintf(stderr, "Failed to send data\n");
            fclose(ctx->input_file);
            ctx->input_file = NULL;
            return -1;
        }
        
        ctx->bytes_sent += bytes_read;
        display_transfer_progress(ctx->bytes_sent, ctx->file_size);
    }
    
    fclose(ctx->input_file);
    ctx->input_file = NULL;
    
    return 0;
}

int setup_non_blocking_stdin(void) {
    if (tcgetattr(STDIN_FILENO, &orig_termios) == 0) {
        termios_saved = 1;
        
        struct termios new_termios = orig_termios;
        new_termios.c_lflag &= ~(ICANON | ECHO);
        new_termios.c_cc[VMIN] = 0;
        new_termios.c_cc[VTIME] = 0;
        
        return tcsetattr(STDIN_FILENO, TCSANOW, &new_termios);
    }
    return -1;
}

int restore_stdin(void) {
    if (termios_saved) {
        return tcsetattr(STDIN_FILENO, TCSANOW, &orig_termios);
    }
    return 0;
}

int read_user_input(char *buffer, size_t buffer_size) {
    if (fgets(buffer, buffer_size, stdin)) {
        buffer[strcspn(buffer, "\n")] = '\0'; // Remove newline
        return strlen(buffer);
    }
    return 0;
}

int handle_chat_mode(struct client_context *ctx) {
    printf("Entering chat mode. Type /quit to exit.\n");
    printf("You: ");
    fflush(stdout);
    
    fd_set read_fds;
    struct timeval timeout;
    char input_buffer[CHAT_BUFFER_SIZE];
    
    while (1) {
        FD_ZERO(&read_fds);
        FD_SET(STDIN_FILENO, &read_fds);
        FD_SET(ctx->conn.sockfd, &read_fds);
        
        timeout.tv_sec = 0;
        timeout.tv_usec = 100000; // 100ms timeout
        
        int max_fd = (ctx->conn.sockfd > STDIN_FILENO) ? ctx->conn.sockfd : STDIN_FILENO;
        int ready = select(max_fd + 1, &read_fds, NULL, NULL, &timeout);
        
        if (ready > 0) {
            // Check for network data
            if (FD_ISSET(ctx->conn.sockfd, &read_fds)) {
                // Try to read directly from the socket first
                char direct_buffer[CHAT_BUFFER_SIZE];
                struct sockaddr_in from_addr;
                socklen_t from_len = sizeof(from_addr);
                
                ssize_t direct_bytes = recvfrom(ctx->conn.sockfd, direct_buffer, 
                                              sizeof(direct_buffer) - 1, 
                                              MSG_DONTWAIT,
                                              (struct sockaddr*)&from_addr, &from_len);
                
                if (direct_bytes > sizeof(struct sham_header)) {
                    // We got a packet directly
                    
                    // Extract payload
                    size_t payload_size = direct_bytes - sizeof(struct sham_header);
                    if (payload_size > 0) {
                        memcpy(ctx->chat_buffer, direct_buffer + sizeof(struct sham_header), payload_size);
                        ctx->chat_buffer[payload_size] = '\0';
                        
                        // Display the message
                        display_server_message(ctx, ctx->chat_buffer);
                        
                        if (strncmp(ctx->chat_buffer, "/quit", 5) == 0) {
                            printf("Server initiated disconnect.\n");
                            break;
                        }
                    }
                } else {
                    // Try the normal receive method
                    int bytes = sham_receive_data(&ctx->conn, ctx->chat_buffer, sizeof(ctx->chat_buffer) - 1);
                    if (bytes > 0) {
                        ctx->chat_buffer[bytes] = '\0';
                        
                        // Display the message
                        display_server_message(ctx, ctx->chat_buffer);
                        
                        if (strncmp(ctx->chat_buffer, "/quit", 5) == 0) {
                            printf("Server initiated disconnect.\n");
                            break;
                        }
                    } else if (bytes < 0) {
                        printf("\r\033[KServer disconnected.\n");
                        break;
                    }
                }
            }
            
            // Check for user input
            if (FD_ISSET(STDIN_FILENO, &read_fds)) {
                if (fgets(input_buffer, sizeof(input_buffer), stdin)) {
                    input_buffer[strcspn(input_buffer, "\n")] = '\0';
                    
                    if (strcmp(input_buffer, "/quit") == 0) {
                        send_chat_message(ctx, "/quit");
                        break;
                    } else if (strlen(input_buffer) > 0) {
                        send_chat_message(ctx, input_buffer);
                        printf("You: ");
                        fflush(stdout);
                    }
                }
            }
        }
        
        // Handle timeouts and retransmissions
        handle_timeout(&ctx->conn);
    }
    
    return 0;
}

int send_chat_message(struct client_context *ctx, const char *message) {
    int ret = sham_send_data(&ctx->conn, message, strlen(message));
    
    // If sending failed, try again with exponential backoff
    if (ret < 0) {
        usleep(50000); // 50ms delay
        ret = sham_send_data(&ctx->conn, message, strlen(message));
        
        // One more retry with longer delay if needed
        if (ret < 0) {
            usleep(100000); // 100ms delay
            ret = sham_send_data(&ctx->conn, message, strlen(message));
        }
    }
    
    return ret;
}

int process_chat_input(struct client_context *ctx) {
    char buffer[CHAT_BUFFER_SIZE];
    
    if (read_user_input(buffer, sizeof(buffer)) > 0) {
        if (strcmp(buffer, "/quit") == 0) {
            return -1; // Signal to quit
        }
        
        return send_chat_message(ctx, buffer);
    }
    
    return 0;
}

// Helper function to display server messages
void display_server_message(struct client_context *ctx, const char *message) {
    // Save cursor position
    printf("\033[s");
    
    // Clear the current line completely
    printf("\r\033[K");
    
    // Print the message with enhanced visibility
    printf("\033[1;32mServer said: %s\033[0m\n", message);
    
    // Print the prompt again
    printf("You: ");
    
    // Make sure it's displayed immediately
    fflush(stdout);
}

int handle_quit_command(struct client_context *ctx) {
    printf("Initiating disconnect...\n");
    send_chat_message(ctx, "/quit");
    return sham_close(&ctx->conn);
}

int main(int argc, char *argv[]) {
    struct client_context ctx;
    double loss_rate;
    
    init_client_context(&ctx);
    
    if (parse_client_args(argc, argv, &ctx, &loss_rate) < 0) {
        print_client_usage(argv[0]);
        cleanup_client_context(&ctx);
        return 1;
    }
    
    global_ctx = &ctx;
    signal(SIGINT, cleanup_and_exit);
    signal(SIGTERM, cleanup_and_exit);
    
    // Initialize connection with loss rate
    init_connection(&ctx.conn, ctx.conn.sockfd, loss_rate);
    
    printf("Connecting to %s:%d\n", ctx.server_ip, ctx.server_port);
    if (loss_rate > 0.0) {
        printf("Packet loss simulation: %.2f%%\n", loss_rate * 100);
    }
    
    // Establish connection
    if (establish_connection(&ctx) < 0) {
        fprintf(stderr, "Failed to connect to server\n");
        cleanup_client_context(&ctx);
        return 1;
    }
    
    printf("Connected to server\n");
    
    int result = 0;
    if (ctx.mode == CLIENT_FILE_TRANSFER) {
        result = handle_file_transfer(&ctx);
    } else {
        result = handle_chat_mode(&ctx);
    }
    
    // Close connection
    sham_close(&ctx.conn);
    
    printf("Connection closed\n");
    cleanup_client_context(&ctx);
    
    return result;
}