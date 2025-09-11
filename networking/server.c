#include "server.h"
#include <signal.h>

static struct server_context *global_ctx = NULL;

void cleanup_and_exit(int sig) {
    if (global_ctx) {
        cleanup_server_context(global_ctx);
    }
    exit(0);
}

void setup_signal_handlers(void) {
    signal(SIGINT, cleanup_and_exit);
    signal(SIGTERM, cleanup_and_exit);
}

int parse_server_args(int argc, char *argv[], int *port, server_mode_t *mode, double *loss_rate) {
    if (argc < 2) {
        return -1;
    }
    
    *port = atoi(argv[1]);
    *mode = SERVER_FILE_TRANSFER;
    *loss_rate = 0.0;
    
    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--chat") == 0) {
            *mode = SERVER_CHAT;
        } else {
            *loss_rate = atof(argv[i]);
            if (*loss_rate < 0.0 || *loss_rate > 1.0) {
                fprintf(stderr, "Loss rate must be between 0.0 and 1.0\n");
                return -1;
            }
        }
    }
    
    return 0;
}

void print_server_usage(const char *program_name) {
    printf("Usage: %s <port> [--chat] [loss_rate]\n", program_name);
    printf("  <port>       : Port number to listen on\n");
    printf("  --chat       : Enable chat mode (optional)\n");
    printf("  [loss_rate]  : Packet loss probability (0.0-1.0, optional)\n");
}

void init_server_context(struct server_context *ctx, server_mode_t mode, double loss_rate) {
    memset(ctx, 0, sizeof(struct server_context));
    ctx->mode = mode;
    strcpy(ctx->output_filename, "received_file");
    
    // Create UDP socket
    ctx->conn.sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (ctx->conn.sockfd < 0) {
        perror("socket creation failed");
        exit(1);
    }
    
    // Set socket to non-blocking
    int flags = fcntl(ctx->conn.sockfd, F_GETFL, 0);
    fcntl(ctx->conn.sockfd, F_SETFL, flags | O_NONBLOCK);
    
    init_connection(&ctx->conn, ctx->conn.sockfd, loss_rate);
}

void cleanup_server_context(struct server_context *ctx) {
    if (ctx->output_file) {
        fclose(ctx->output_file);
        ctx->output_file = NULL;
    }
    
    if (ctx->conn.sockfd >= 0) {
        close(ctx->conn.sockfd);
        ctx->conn.sockfd = -1;
    }
    
    cleanup_connection(&ctx->conn);
}

int setup_server_socket(int port) {
    int sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd < 0) {
        perror("socket creation failed");
        return -1;
    }
    
    int opt = 1;
    if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt failed");
        close(sockfd);
        return -1;
    }
    
    return sockfd;
}

int handle_file_transfer(struct server_context *ctx) {
    printf("Server running in file transfer mode on port...\n");
    
    if (receive_file(ctx) < 0) {
        fprintf(stderr, "File transfer failed\n");
        return -1;
    }
    
    finalize_file_transfer(ctx);
    return 0;
}

int receive_file(struct server_context *ctx) {
    char buffer[MAX_PAYLOAD_SIZE];
    int bytes_received;
    
    // Open output file
    ctx->output_file = fopen(ctx->output_filename, "wb");
    if (!ctx->output_file) {
        perror("Failed to open output file");
        return -1;
    }
    
    while (1) {
        bytes_received = sham_receive_data(&ctx->conn, buffer, sizeof(buffer));
        
        if (bytes_received > 0) {
            fwrite(buffer, 1, bytes_received, ctx->output_file);
            ctx->total_bytes_received += bytes_received;
            
            // Update flow control window
            ctx->conn.recv_buffer_used += bytes_received;
            if (ctx->conn.recv_buffer_used > RECV_BUFFER_SIZE / 2) {
                ctx->conn.recv_buffer_used = 0; // Reset buffer usage
                log_event(&ctx->conn, "FLOW WIN UPDATE=%u", ctx->conn.recv_window_size);
            }
            
        } else if (bytes_received < 0) {
            // Connection closing (FIN received)
            break;
        } else {
            // No data available, handle timeouts
            handle_timeout(&ctx->conn);
            usleep(10000); // 10ms sleep
        }
    }
    
    return 0;
}

void finalize_file_transfer(struct server_context *ctx) {
    if (ctx->output_file) {
        fclose(ctx->output_file);
        ctx->output_file = NULL;
    }
    
    // Calculate and print MD5
    char *md5_hash = calculate_md5(ctx->output_filename);
    if (md5_hash) {
        printf("MD5: %s\n", md5_hash);
    } else {
        printf("MD5: Error calculating checksum\n");
    }
    
    printf("File transfer complete. Received %d bytes.\n", ctx->total_bytes_received);
}

int handle_chat_mode(struct server_context *ctx) {
    printf("Server running in chat mode. Type /quit to exit.\n");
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
                int bytes = sham_receive_data(&ctx->conn, ctx->chat_buffer, sizeof(ctx->chat_buffer) - 1);
                if (bytes > 0) {
                    ctx->chat_buffer[bytes] = '\0';
                    
                    // Use the helper function to display the client message
                    display_client_message(ctx, ctx->chat_buffer);
                    
                    if (strncmp(ctx->chat_buffer, "/quit", 5) == 0) {
                        printf("Client initiated disconnect.\n");
                        break;
                    }
                } else if (bytes < 0) {
                    printf("\rClient disconnected.\n");
                    break;
                }
            }
            
            // Check for user input
            if (FD_ISSET(STDIN_FILENO, &read_fds)) {
                if (fgets(input_buffer, sizeof(input_buffer), stdin)) {
                    // Remove newline
                    input_buffer[strcspn(input_buffer, "\n")] = '\0';
                    
                    if (strcmp(input_buffer, "/quit") == 0) {
                        printf("Sending quit message to client...\n");
                        send_chat_message(ctx, "/quit");
                        break;
                    } else if (strlen(input_buffer) > 0) {
                        // Use our improved send_chat_message function
                        int result = send_chat_message(ctx, input_buffer);
                        
                        if (result > 0) {
                            printf("Message sent.\n");
                        } else {
                            // Try one more direct method as backup
                            struct sham_packet direct_packet = create_packet(
                                ctx->conn.seq_num, 
                                ctx->conn.ack_num, 
                                0,
                                ctx->conn.recv_window_size, 
                                input_buffer, 
                                strlen(input_buffer)
                            );
                            
                            sendto(ctx->conn.sockfd, &direct_packet, 
                                  sizeof(struct sham_header) + strlen(input_buffer),
                                  0, 
                                  (struct sockaddr*)&ctx->conn.peer_addr, 
                                  ctx->conn.peer_len);
                                  
                            printf("Message sent.\n");
                        }
                        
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

// Helper function to display client messages
void display_client_message(struct server_context *ctx, const char *message) {
    // Save cursor position
    printf("\033[s");
    
    // Clear the current line completely
    printf("\r\033[K");
    
    // Print the message with enhanced visibility
    printf("\033[1;36mClient said: %s\033[0m\n", message);
    
    // Print the prompt again
    printf("You: ");
    
    // Make sure it's displayed immediately
    fflush(stdout);
}

int send_chat_message(struct server_context *ctx, const char *message) {
    // Create a direct packet to ensure message delivery
    struct sham_packet data_packet = create_packet(
        ctx->conn.seq_num, 
        ctx->conn.ack_num, 
        0,
        ctx->conn.recv_window_size, 
        message, 
        strlen(message)
    );
    
    // Send the packet directly
    int send_result = send_packet(&ctx->conn, &data_packet);
    
    if (send_result < 0) {
        // Fall back to regular send method
        int ret = sham_send_data(&ctx->conn, message, strlen(message));
        
        // Retry with increasing delays if needed
        if (ret <= 0) {
            for (int i = 1; i <= 3; i++) {
                usleep(100000 * i);  // Increasing delays: 100ms, 200ms, 300ms
                ret = sham_send_data(&ctx->conn, message, strlen(message));
                if (ret > 0) break;
            }
        }
        
        return ret;
    }
    
    // Update sequence number
    ctx->conn.seq_num += strlen(message);
    ctx->conn.last_byte_sent += strlen(message);
    
    return strlen(message);
}

int process_chat_input(struct server_context *ctx) {
    char buffer[CHAT_BUFFER_SIZE];
    
    if (fgets(buffer, sizeof(buffer), stdin)) {
        buffer[strcspn(buffer, "\n")] = '\0'; // Remove newline
        
        if (strcmp(buffer, "/quit") == 0) {
            return -1; // Signal to quit
        }
        
        return send_chat_message(ctx, buffer);
    }
    
    return 0;
}

int main(int argc, char *argv[]) {
    int port;
    server_mode_t mode;
    double loss_rate;
    
    if (parse_server_args(argc, argv, &port, &mode, &loss_rate) < 0) {
        print_server_usage(argv[0]);
        return 1;
    }
    
    struct server_context ctx;
    init_server_context(&ctx, mode, loss_rate);
    global_ctx = &ctx;
    
    setup_signal_handlers();
    
    // Start listening
    if (sham_listen(&ctx.conn, port) < 0) {
        fprintf(stderr, "Failed to start server\n");
        cleanup_server_context(&ctx);
        return 1;
    }
    
    printf("SHAM server listening on port %d\n", port);
    if (mode == SERVER_CHAT) {
        printf("Chat mode enabled\n");
    }
    if (loss_rate > 0.0) {
        printf("Packet loss simulation: %.2f%%\n", loss_rate * 100);
    }
    
    // Accept connection
    struct sham_connection client_conn;
    if (sham_accept(&ctx.conn, &client_conn) < 0) {
        fprintf(stderr, "Failed to accept connection\n");
        cleanup_server_context(&ctx);
        return 1;
    }
    
    printf("Client connected\n");
    ctx.conn = client_conn; // Use client connection for data transfer
    
    int result = 0;
    if (mode == SERVER_FILE_TRANSFER) {
        result = handle_file_transfer(&ctx);
    } else {
        result = handle_chat_mode(&ctx);
    }
    
    // Close connection
    sham_close(&ctx.conn);
    
    printf("Connection closed\n");
    cleanup_server_context(&ctx);
    
    return result;
}