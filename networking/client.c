// // #include <stdio.h>
// // #include <stdlib.h>
// // #include <string.h>
// // #include <unistd.h>
// // #include <arpa/inet.h>
// // #include "sham.h"

// // #define SERVER_IP "127.0.0.1"
// // #define PORT 8080

// // int main() {
// //     int sockfd;
// //     struct sockaddr_in server_addr;
// //     socklen_t addr_len = sizeof(server_addr);
// //     Packet pkt, resp;

// //     // Create UDP socket
// //     if ((sockfd = socket(AF_INET, SOCK_DGRAM, 0)) < 0) {
// //         perror("socket failed");
// //         exit(EXIT_FAILURE);
// //     }

// //     memset(&server_addr, 0, sizeof(server_addr));
// //     server_addr.sin_family = AF_INET;
// //     server_addr.sin_port = htons(PORT);
// //     inet_pton(AF_INET, SERVER_IP, &server_addr.sin_addr);

// //     // Step 1: Send SYN
// //     pkt.seq_num = 42; // client ISN
// //     pkt.ack_num = 0;
// //     pkt.flags = SYN;
// //     pkt.window_size = 0;

// //     sendto(sockfd, &pkt, sizeof(pkt), 0, (struct sockaddr*)&server_addr, addr_len);
// //     printf("Sent SYN with seq=%u\n", pkt.seq_num);

// //     // Step 2: Receive SYN+ACK
// //     recvfrom(sockfd, &resp, sizeof(resp), 0, (struct sockaddr*)&server_addr, &addr_len);
// //     if ((resp.flags & SYN) && (resp.flags & ACK)) {
// //         printf("Received SYN+ACK with seq=%u, ack=%u\n", resp.seq_num, resp.ack_num);

// //         // Step 3: Send final ACK
// //         pkt.seq_num = resp.ack_num;          
// //         pkt.ack_num = resp.seq_num + 1;      
// //         pkt.flags = ACK;
// //         sendto(sockfd, &pkt, sizeof(pkt), 0, (struct sockaddr*)&server_addr, addr_len);
// //         printf("Sent final ACK with seq=%u, ack=%u\n", pkt.seq_num, pkt.ack_num);

// //         printf("Connection established!\n");
// //     }

// //     // ==== Termination phase ====

// //     sleep(1); // simulate some data transfer before closing

// //     // Step 4: Send FIN
// //     pkt.seq_num = 300;
// //     pkt.ack_num = 0;
// //     pkt.flags = FIN;
// //     sendto(sockfd, &pkt, sizeof(pkt), 0, (struct sockaddr*)&server_addr, addr_len);
// //     printf("Sent FIN with seq=%u\n", pkt.seq_num);

// //     // Step 5: Receive ACK for FIN
// //     recvfrom(sockfd, &resp, sizeof(resp), 0, (struct sockaddr*)&server_addr, &addr_len);
// //     if (resp.flags & ACK) {
// //         printf("Received ACK for FIN, ack=%u\n", resp.ack_num);
// //     }

// //     // Step 6: Receive server's FIN
// //     recvfrom(sockfd, &resp, sizeof(resp), 0, (struct sockaddr*)&server_addr, &addr_len);
// //     if (resp.flags & FIN) {
// //         printf("Received FIN from server, seq=%u\n", resp.seq_num);

// //         // Step 7: Send final ACK
// //         pkt.seq_num = resp.ack_num;          
// //         pkt.ack_num = resp.seq_num + 1;
// //         pkt.flags = ACK;
// //         sendto(sockfd, &pkt, sizeof(pkt), 0, (struct sockaddr*)&server_addr, addr_len);
// //         printf("Sent final ACK with seq=%u, ack=%u\n", pkt.seq_num, pkt.ack_num);

// //         printf("Connection closed!\n");
// //     }

// //     close(sockfd);
// //     return 0;
// // }
// #include "sham.h"
// #include <stdio.h>
// #include <stdlib.h>
// #include <string.h>
// #include <unistd.h>
// #include <arpa/inet.h>
// #include <sys/time.h>
// #include <sys/select.h>

// #define SERVER_PORT 8080

// int main(int argc, char *argv[]) {
//     int sockfd;
//     struct sockaddr_in server_addr;
//     FILE *fp = NULL;

//     if (argc == 3) {
//         fp = fopen(argv[2], "rb");
//         if (!fp) {
//             perror("File open failed");
//             return 1;
//         }
//     }

//     sockfd = socket(AF_INET, SOCK_DGRAM, 0);
//     if (sockfd < 0) {
//         perror("Socket creation failed");
//         exit(EXIT_FAILURE);
//     }

//     memset(&server_addr, 0, sizeof(server_addr));
//     server_addr.sin_family = AF_INET;
//     server_addr.sin_port = htons(SERVER_PORT);
//     inet_pton(AF_INET, argv[1], &server_addr.sin_addr);

//     socklen_t addr_len = sizeof(server_addr);

//     // Prepare packets
//     DataPacket window[WINDOW_SIZE];
//     int base = 0, next_seq = 0;
//     int eof = 0;

//     while (!eof || base < next_seq) {
//         // Fill window
//         while (next_seq < base + WINDOW_SIZE && !eof) {
//             DataPacket *dp = &window[next_seq % WINDOW_SIZE];
//             memset(dp, 0, sizeof(*dp));

//             dp->packet.seq_num = next_seq;
//             dp->packet.is_ack = 0;

//             if (fp) {
//                 dp->packet.size = fread(dp->packet.data, 1, PAYLOAD_SIZE, fp);
//                 if (dp->packet.size == 0) { eof = 1; break; }
//             } else {
//                 // stdin mode
//                 dp->packet.size = fread(dp->packet.data, 1, PAYLOAD_SIZE, stdin);
//                 if (dp->packet.size == 0) { eof = 1; break; }
//             }

//             sendto(sockfd, &dp->packet, sizeof(Packet), 0,
//                    (struct sockaddr *)&server_addr, addr_len);
//             dp->sent = 1;
//             printf("Sent packet %d\n", next_seq);
//             next_seq++;
//         }

//         // Wait for ACK
//         fd_set readfds;
//         FD_ZERO(&readfds);
//         FD_SET(sockfd, &readfds);

//         struct timeval tv;
//         tv.tv_sec = TIMEOUT_SEC;
//         tv.tv_usec = 0;

//         int activity = select(sockfd + 1, &readfds, NULL, NULL, &tv);

//         if (activity > 0 && FD_ISSET(sockfd, &readfds)) {
//             Packet ack;
//             recvfrom(sockfd, &ack, sizeof(Packet), 0,
//                      (struct sockaddr *)&server_addr, &addr_len);
//             if (ack.is_ack) {
//                 printf("Ack %d received\n", ack.ack_num);
//                 if (ack.ack_num >= base) {
//                     base = ack.ack_num + 1;
//                 }
//             }
//         } else {
//             // Timeout → resend base packet
//             DataPacket *dp = &window[base % WINDOW_SIZE];
//             if (dp->sent && !dp->acked) {
//                 printf("Timeout, resending packet %d\n", dp->packet.seq_num);
//                 sendto(sockfd, &dp->packet, sizeof(Packet), 0,
//                        (struct sockaddr *)&server_addr, addr_len);
//             }
//         }
//     }

//     // Send end packet
//     Packet endp;
//     memset(&endp, 0, sizeof(endp));
//     endp.seq_num = next_seq;
//     endp.size = 0;
//     sendto(sockfd, &endp, sizeof(endp), 0,
//            (struct sockaddr *)&server_addr, addr_len);

//     printf("File transfer complete.\n");
//     if (fp) fclose(fp);
//     close(sockfd);
//     return 0;
// }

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
                int bytes = sham_receive_data(&ctx->conn, ctx->chat_buffer, sizeof(ctx->chat_buffer) - 1);
                if (bytes > 0) {
                    ctx->chat_buffer[bytes] = '\0';
                    printf("\rServer: %s\n", ctx->chat_buffer);
                    printf("You: ");
                    fflush(stdout);
                    
                    if (strncmp(ctx->chat_buffer, "/quit", 5) == 0) {
                        printf("Server initiated disconnect.\n");
                        break;
                    }
                } else if (bytes < 0) {
                    printf("\rServer disconnected.\n");
                    break;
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
    return sham_send_data(&ctx->conn, message, strlen(message));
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