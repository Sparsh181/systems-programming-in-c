#include "sham.h"
#include <stdarg.h>
#include <openssl/md5.h>

// Global variables for logging
static int g_logging_enabled = 0;

void init_connection(struct sham_connection *conn, int sockfd, double loss_rate) {
    memset(conn, 0, sizeof(struct sham_connection));
    conn->sockfd = sockfd;
    conn->state = STATE_CLOSED;
    conn->loss_rate = loss_rate;
    // Windows are in bytes; clamp to what the 16-bit header field can carry
    conn->recv_window_size = RECV_BUFFER_SIZE > MAX_ADVERTISED_WINDOW ? MAX_ADVERTISED_WINDOW : RECV_BUFFER_SIZE;
    conn->advertised_window = conn->recv_window_size;
    conn->send_window_size = DEFAULT_WINDOW_SIZE * MAX_PAYLOAD_SIZE;
    
    // Check for logging environment variable
    char *log_env = getenv("RUDP_LOG");
    if (log_env && strcmp(log_env, "1") == 0) {
        conn->logging_enabled = 1;
        g_logging_enabled = 1;
    }
    
    // Initialize sliding window
    for (int i = 0; i < DEFAULT_WINDOW_SIZE; i++) {
        conn->send_window[i].acked = 1;
    }
}

void cleanup_connection(struct sham_connection *conn) {
    if (conn->log_file) {
        fclose(conn->log_file);
        conn->log_file = NULL;
    }
}

void log_event(struct sham_connection *conn, const char *format, ...) {
    if (!conn->logging_enabled) return;
    
    if (!conn->log_file) return;
    
    char time_buffer[30];
    struct timeval tv;
    time_t curtime;
    
    gettimeofday(&tv, NULL);
    curtime = tv.tv_sec;
    
    strftime(time_buffer, 30, "%Y-%m-%d %H:%M:%S", localtime(&curtime));
    
    fprintf(conn->log_file, "[%s.%06ld] [LOG] ", time_buffer, tv.tv_usec);
    
    va_list args;
    va_start(args, format);
    vfprintf(conn->log_file, format, args);
    va_end(args);
    
    fprintf(conn->log_file, "\n");
    fflush(conn->log_file);
}

int should_drop_packet(double loss_rate) {
    if (loss_rate <= 0.0) return 0;
    return (rand() / (double)RAND_MAX) < loss_rate;
}

uint32_t generate_initial_seq(void) {
    srand(time(NULL));
    return rand() % 1000000;
}

struct sham_packet create_packet(uint32_t seq, uint32_t ack, uint16_t flags, 
                                uint16_t window, const char *data, size_t data_len) {
    struct sham_packet packet;
    memset(&packet, 0, sizeof(packet));
    
    packet.header.seq_num = htonl(seq);
    packet.header.ack_num = htonl(ack);
    packet.header.flags = htons(flags);
    packet.header.window_size = htons(window);
    
    if (data && data_len > 0) {
        size_t copy_len = (data_len > MAX_PAYLOAD_SIZE) ? MAX_PAYLOAD_SIZE : data_len;
        memcpy(packet.payload, data, copy_len);
        packet.payload_size = copy_len;
    } else {
        packet.payload_size = 0;
    }
    
    return packet;
}

int send_packet(struct sham_connection *conn, struct sham_packet *packet) {
    // Simulate packet loss
    if (should_drop_packet(conn->loss_rate)) {
        uint32_t seq = ntohl(packet->header.seq_num);
        if (packet->payload_size > 0) {
            log_event(conn, "DROP DATA SEQ=%u", seq);
        }
        return packet->payload_size + sizeof(struct sham_header); // Pretend it was sent
    }
    
    size_t total_size = sizeof(struct sham_header) + packet->payload_size;
    char buffer[MAX_PACKET_SIZE];
    
    memcpy(buffer, &packet->header, sizeof(struct sham_header));
    if (packet->payload_size > 0) {
        memcpy(buffer + sizeof(struct sham_header), packet->payload, packet->payload_size);
    }
    
    ssize_t sent = sendto(conn->sockfd, buffer, total_size, 0, 
                          (struct sockaddr*)&conn->peer_addr, conn->peer_len);
    
    if (sent < 0) {
        perror("sendto failed");
        return -1;
    }
    
    // Log the packet
    uint32_t seq = ntohl(packet->header.seq_num);
    uint32_t ack = ntohl(packet->header.ack_num);
    uint16_t flags = ntohs(packet->header.flags);
    uint16_t window = ntohs(packet->header.window_size);
    
    if (flags & SYN_FLAG && flags & ACK_FLAG) {
        log_event(conn, "SND SYN-ACK SEQ=%u ACK=%u", seq, ack);
    } else if (flags & SYN_FLAG) {
        log_event(conn, "SND SYN SEQ=%u", seq);
    } else if (flags & FIN_FLAG) {
        log_event(conn, "SND FIN SEQ=%u", seq);
    } else if (flags & ACK_FLAG && packet->payload_size == 0) {
        log_event(conn, "SND ACK=%u WIN=%u", ack, window);
    } else if (packet->payload_size > 0) {
        log_event(conn, "SND DATA SEQ=%u LEN=%zu", seq, packet->payload_size);
    }
    
    return sent;
}

int receive_packet(struct sham_connection *conn, struct sham_packet *packet) {
    char buffer[MAX_PACKET_SIZE];
    struct sockaddr_in from_addr;
    socklen_t from_len = sizeof(from_addr);
    
    ssize_t received = recvfrom(conn->sockfd, buffer, sizeof(buffer), 0,
                               (struct sockaddr*)&from_addr, &from_len);
    
    if (received < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            return 0; // No data available
        }
        perror("recvfrom failed");
        return -1;
    }
    
    if (received < sizeof(struct sham_header)) {
        return -1; // Invalid packet
    }
    
    // Update peer address if not set
    if (conn->peer_len == 0) {
        conn->peer_addr = from_addr;
        conn->peer_len = from_len;
    }
    
    memset(packet, 0, sizeof(struct sham_packet));
    memcpy(&packet->header, buffer, sizeof(struct sham_header));
    
    size_t payload_len = received - sizeof(struct sham_header);
    if (payload_len > 0) {
        memcpy(packet->payload, buffer + sizeof(struct sham_header), payload_len);
        packet->payload_size = payload_len;
    }
    
    // Log the received packet
    uint32_t seq = ntohl(packet->header.seq_num);
    uint32_t ack = ntohl(packet->header.ack_num);
    uint16_t flags = ntohs(packet->header.flags);
    
    if (flags & SYN_FLAG && !(flags & ACK_FLAG)) {
        log_event(conn, "RCV SYN SEQ=%u", seq);
    } else if (flags & ACK_FLAG && (conn->state == STATE_SYN_SENT || conn->state == STATE_SYN_RECEIVED)) {
        log_event(conn, "RCV ACK FOR SYN");
    } else if (flags & FIN_FLAG) {
        log_event(conn, "RCV FIN SEQ=%u", seq);
    } else if (flags & ACK_FLAG && packet->payload_size == 0) {
        log_event(conn, "RCV ACK=%u", ack);
    } else if (packet->payload_size > 0) {
        log_event(conn, "RCV DATA SEQ=%u LEN=%zu", seq, packet->payload_size);
    }
    
    return received;
}

int sham_connect(struct sham_connection *conn, const char *server_ip, int server_port) {
    // Open log file for client
    if (conn->logging_enabled) {
        conn->log_file = fopen("client_log.txt", "w");
        if (!conn->log_file) {
            perror("Failed to open client log file");
        }
    }
    
    // Setup server address
    memset(&conn->peer_addr, 0, sizeof(conn->peer_addr));
    conn->peer_addr.sin_family = AF_INET;
    conn->peer_addr.sin_port = htons(server_port);
    if (inet_pton(AF_INET, server_ip, &conn->peer_addr.sin_addr) <= 0) {
        return -1;
    }
    conn->peer_len = sizeof(conn->peer_addr);
    
    // Three-way handshake: Send SYN
    conn->seq_num = generate_initial_seq();
    struct sham_packet syn_packet = create_packet(conn->seq_num, 0, SYN_FLAG, 
                                                 conn->recv_window_size, NULL, 0);
    
    conn->state = STATE_SYN_SENT;
    if (send_packet(conn, &syn_packet) < 0) {
        return -1;
    }
    
    // Wait for SYN-ACK
    struct sham_packet response;
    fd_set read_fds;
    struct timeval timeout;
    
    for (int retries = 0; retries < MAX_RETRIES; retries++) {
        FD_ZERO(&read_fds);
        FD_SET(conn->sockfd, &read_fds);
        timeout.tv_sec = TIMEOUT_SECONDS;
        timeout.tv_usec = 0;
        
        int ready = select(conn->sockfd + 1, &read_fds, NULL, NULL, &timeout);
        if (ready > 0) {
            if (receive_packet(conn, &response) > 0) {
                uint16_t flags = ntohs(response.header.flags);
                if (flags & SYN_FLAG && flags & ACK_FLAG) {
                    uint32_t ack_num = ntohl(response.header.ack_num);
                    if (ack_num == conn->seq_num + 1) {
                        conn->ack_num = ntohl(response.header.seq_num) + 1;
                        conn->seq_num++;
                        break;
                    }
                }
            }
        }
        
        if (retries < MAX_RETRIES - 1) {
            send_packet(conn, &syn_packet); // Retransmit SYN
        }
    }
    
    if (conn->ack_num == 0) {
        return -1; // Handshake failed
    }
    
    // Send final ACK
    struct sham_packet ack_packet = create_packet(conn->seq_num, conn->ack_num, ACK_FLAG,
                                                 conn->recv_window_size, NULL, 0);
    if (send_packet(conn, &ack_packet) < 0) {
        return -1;
    }
    
    conn->state = STATE_ESTABLISHED;
    conn->last_byte_acked = conn->seq_num;
    conn->last_byte_sent = conn->seq_num;
    
    return 0;
}

int sham_listen(struct sham_connection *conn, int port) {
    // Open log file for server
    if (conn->logging_enabled) {
        conn->log_file = fopen("server_log.txt", "w");
        if (!conn->log_file) {
            perror("Failed to open server log file");
        }
    }
    
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(port);
    
    if (bind(conn->sockfd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("bind failed");
        return -1;
    }
    
    conn->state = STATE_LISTEN;
    return 0;
}

int sham_accept(struct sham_connection *server_conn, struct sham_connection *client_conn) {
    struct sham_packet packet;
    
    // Wait for SYN
    while (1) {
        if (receive_packet(server_conn, &packet) > 0) {
            uint16_t flags = ntohs(packet.header.flags);
            if (flags & SYN_FLAG) {
                break;
            }
        }
    }
    
    // Initialize client connection
    *client_conn = *server_conn;
    client_conn->state = STATE_SYN_RECEIVED;
    client_conn->ack_num = ntohl(packet.header.seq_num) + 1;
    client_conn->seq_num = generate_initial_seq();
    
    // Send SYN-ACK
    struct sham_packet syn_ack = create_packet(client_conn->seq_num, client_conn->ack_num,
                                              SYN_FLAG | ACK_FLAG, client_conn->recv_window_size, NULL, 0);
    
    if (send_packet(client_conn, &syn_ack) < 0) {
        return -1;
    }
    
    // Wait for ACK
    fd_set read_fds;
    struct timeval timeout;
    
    for (int retries = 0; retries < MAX_RETRIES; retries++) {
        FD_ZERO(&read_fds);
        FD_SET(client_conn->sockfd, &read_fds);
        timeout.tv_sec = TIMEOUT_SECONDS;
        timeout.tv_usec = 0;
        
        int ready = select(client_conn->sockfd + 1, &read_fds, NULL, NULL, &timeout);
        if (ready > 0) {
            if (receive_packet(client_conn, &packet) > 0) {
                uint16_t flags = ntohs(packet.header.flags);
                if (flags & ACK_FLAG) {
                    uint32_t ack_num = ntohl(packet.header.ack_num);
                    if (ack_num == client_conn->seq_num + 1) {
                        client_conn->state = STATE_ESTABLISHED;
                        client_conn->seq_num++;
                        client_conn->last_byte_acked = client_conn->seq_num;
                        client_conn->last_byte_sent = client_conn->seq_num;
                        client_conn->expected_seq = client_conn->ack_num;
                        return 0;
                    }
                }
            }
        }
        
        if (retries < MAX_RETRIES - 1) {
            send_packet(client_conn, &syn_ack); // Retransmit SYN-ACK
        }
    }
    
    return -1; // Handshake failed
}

// Bytes allowed in flight: our window, capped by the receiver's advertised window.
// A zero advertisement still lets one segment through so the window can reopen.
static uint32_t effective_window(struct sham_connection *conn) {
    uint32_t window = DEFAULT_WINDOW_SIZE * MAX_PAYLOAD_SIZE;
    if (conn->send_window_size < window) window = conn->send_window_size;
    if (window < MAX_PAYLOAD_SIZE) window = MAX_PAYLOAD_SIZE;
    return window;
}

static int free_window_slot(struct sham_connection *conn) {
    for (int i = 0; i < DEFAULT_WINDOW_SIZE; i++) {
        if (conn->send_window[i].acked) return i;
    }
    return -1;
}

// Wait up to timeout_us for an ACK, then run the retransmission timer.
static void wait_for_ack(struct sham_connection *conn, long timeout_us) {
    struct sham_packet ack_packet;
    fd_set read_fds;
    struct timeval timeout = {0, timeout_us};
    
    FD_ZERO(&read_fds);
    FD_SET(conn->sockfd, &read_fds);
    
    if (select(conn->sockfd + 1, &read_fds, NULL, NULL, &timeout) > 0) {
        if (receive_packet(conn, &ack_packet) > 0) {
            uint16_t flags = ntohs(ack_packet.header.flags);
            if (flags & ACK_FLAG) {
                process_ack(conn, ntohl(ack_packet.header.ack_num),
                            ntohs(ack_packet.header.window_size));
            }
        }
    }
    handle_timeout(conn);
}

int sham_send_data(struct sham_connection *conn, const char *data, size_t len) {
    if (conn->state != STATE_ESTABLISHED) {
        return -1;
    }
    
    size_t bytes_sent = 0;
    
    while (bytes_sent < len) {
        // Flow control: in-flight bytes are limited by our sliding window
        // (DEFAULT_WINDOW_SIZE packets) and by the receiver's advertised window.
        while (conn->last_byte_sent - conn->last_byte_acked >= effective_window(conn) ||
               free_window_slot(conn) < 0) {
            int alive = 0;
            for (int i = 0; i < DEFAULT_WINDOW_SIZE; i++) {
                if (!conn->send_window[i].acked && conn->send_window[i].retries < DATA_MAX_RETRIES) alive = 1;
            }
            if (!alive && has_unacked_data(conn)) {
                return -1; // peer unreachable: retransmissions exhausted
            }
            wait_for_ack(conn, 100000); // 100ms, retransmits on timeout
        }
        
        size_t chunk_size = (len - bytes_sent > MAX_PAYLOAD_SIZE) ? MAX_PAYLOAD_SIZE : (len - bytes_sent);
        
        struct sham_packet data_packet = create_packet(conn->seq_num, conn->ack_num, 0,
                                                      conn->recv_window_size, data + bytes_sent, chunk_size);
        
        if (send_packet(conn, &data_packet) < 0) {
            return -1;
        }
        
        // Keep a copy for retransmission until it is acknowledged
        struct window_entry *entry = &conn->send_window[free_window_slot(conn)];
        entry->packet = data_packet;
        entry->packet.payload_size = chunk_size;
        gettimeofday(&entry->timestamp, NULL);
        entry->retries = 0;
        entry->acked = 0;
        
        conn->seq_num += chunk_size;
        conn->last_byte_sent += chunk_size;
        bytes_sent += chunk_size;
    }
    
    return bytes_sent;
}

int sham_receive_data(struct sham_connection *conn, char *buffer, size_t buffer_size) {
    struct sham_packet packet;
    
    if (receive_packet(conn, &packet) <= 0) {
        return 0; // No data or error
    }
    
    uint32_t seq = ntohl(packet.header.seq_num);
    uint16_t flags = ntohs(packet.header.flags);
    
    if (flags & FIN_FLAG) {
        return -1; // Connection closing
    }
    
    if (packet.payload_size > 0) {
        if (seq == conn->expected_seq) {
            // In-order packet
            size_t copy_size = (packet.payload_size > buffer_size) ? buffer_size : packet.payload_size;
            memcpy(buffer, packet.payload, copy_size);
            
            conn->expected_seq += packet.payload_size;
            conn->ack_num = conn->expected_seq;
            
            // Send ACK
            struct sham_packet ack = create_packet(conn->seq_num, conn->ack_num, ACK_FLAG,
                                                  conn->recv_window_size, NULL, 0);
            send_packet(conn, &ack);
            
            return copy_size;
        } else {
            // Out-of-order packet - send duplicate ACK
            struct sham_packet ack = create_packet(conn->seq_num, conn->ack_num, ACK_FLAG,
                                                  conn->recv_window_size, NULL, 0);
            send_packet(conn, &ack);
        }
    }
    
    return 0;
}

void process_ack(struct sham_connection *conn, uint32_t ack_num, uint16_t window) {
    // Cumulative ACK; compare with wrap-around-safe sequence arithmetic
    if ((int32_t)(ack_num - conn->last_byte_acked) > 0 &&
        (int32_t)(ack_num - conn->last_byte_sent) <= 0) {
        conn->last_byte_acked = ack_num;
        conn->send_window_size = window;
        log_event(conn, "RCV ACK=%u", ack_num);
        log_event(conn, "FLOW WIN UPDATE=%u", window);
        
        conn->dup_ack_count = 0;
        
        // Release every buffered segment that is fully covered by this ACK
        for (int i = 0; i < DEFAULT_WINDOW_SIZE; i++) {
            struct window_entry *entry = &conn->send_window[i];
            if (!entry->acked) {
                uint32_t end = ntohl(entry->packet.header.seq_num) + entry->packet.payload_size;
                if ((int32_t)(ack_num - end) >= 0) {
                    entry->acked = 1;
                }
            }
        }
    } else if (ack_num == conn->last_byte_acked && conn->last_byte_sent != conn->last_byte_acked) {
        // Duplicate ACK: after 3, fast-retransmit the missing segment without waiting for the timer
        if (++conn->dup_ack_count == 3) {
            for (int i = 0; i < DEFAULT_WINDOW_SIZE; i++) {
                struct window_entry *entry = &conn->send_window[i];
                if (!entry->acked && ntohl(entry->packet.header.seq_num) == ack_num) {
                    log_event(conn, "FAST RETX DATA SEQ=%u LEN=%zu", ack_num, entry->packet.payload_size);
                    send_packet(conn, &entry->packet);
                    gettimeofday(&entry->timestamp, NULL);
                    break;
                }
            }
            conn->dup_ack_count = 0;
        }
    }
}

// Block until all sent data is acknowledged (or retransmissions give up).
int sham_flush(struct sham_connection *conn) {
    while (has_unacked_data(conn)) {
        int alive = 0;
        for (int i = 0; i < DEFAULT_WINDOW_SIZE; i++) {
            if (!conn->send_window[i].acked && conn->send_window[i].retries < DATA_MAX_RETRIES) alive = 1;
        }
        if (!alive) return -1;
        wait_for_ack(conn, 100000);
    }
    return 0;
}

int sham_close(struct sham_connection *conn) {
    if (conn->state != STATE_ESTABLISHED) {
        return -1;
    }
    
    // Make sure all data has been delivered before tearing down
    sham_flush(conn);
    
    // Send FIN
    struct sham_packet fin_packet = create_packet(conn->seq_num, conn->ack_num, FIN_FLAG,
                                                 conn->recv_window_size, NULL, 0);
    
    conn->state = STATE_FIN_WAIT_1;
    if (send_packet(conn, &fin_packet) < 0) {
        return -1;
    }
    
    // Wait for ACK and FIN
    struct sham_packet response;
    fd_set read_fds;
    struct timeval timeout;
    int fin_acked = 0, fin_received = 0;
    
    conn->seq_num++;
    
    for (int retries = 0; retries < MAX_RETRIES && (!fin_acked || !fin_received); retries++) {
        FD_ZERO(&read_fds);
        FD_SET(conn->sockfd, &read_fds);
        timeout.tv_sec = TIMEOUT_SECONDS;
        timeout.tv_usec = 0;
        
        int ready = select(conn->sockfd + 1, &read_fds, NULL, NULL, &timeout);
        if (ready > 0) {
            if (receive_packet(conn, &response) > 0) {
                uint16_t flags = ntohs(response.header.flags);
                uint32_t ack_num = ntohl(response.header.ack_num);
                uint32_t seq_num = ntohl(response.header.seq_num);
                
                if (flags & ACK_FLAG && ack_num == conn->seq_num) {
                    fin_acked = 1;
                    log_event(conn, "SND ACK FOR FIN");
                    conn->state = STATE_FIN_WAIT_2;
                }
                
                if (flags & FIN_FLAG) {
                    fin_received = 1;
                    conn->ack_num = seq_num + 1;
                    
                    // Send final ACK
                    struct sham_packet final_ack = create_packet(conn->seq_num, conn->ack_num, ACK_FLAG,
                                                               conn->recv_window_size, NULL, 0);
                    send_packet(conn, &final_ack);
                    conn->state = STATE_TIME_WAIT;
                }
            }
        }
        
        if (retries < MAX_RETRIES - 1 && !fin_acked) {
            send_packet(conn, &fin_packet); // Retransmit FIN
        }
    }
    
    conn->state = STATE_CLOSED;
    return 0;
}

void handle_timeout(struct sham_connection *conn) {
    // Handle retransmission for unacked packets
    for (int i = 0; i < DEFAULT_WINDOW_SIZE; i++) {
        struct window_entry *entry = &conn->send_window[i];
        if (!entry->acked) {
            struct timeval now;
            gettimeofday(&now, NULL);
            
            long elapsed = (now.tv_sec - entry->timestamp.tv_sec) * 1000000 + 
                          (now.tv_usec - entry->timestamp.tv_usec);
            
            if (elapsed > TIMEOUT_SECONDS * 1000000) {
                uint32_t seq = ntohl(entry->packet.header.seq_num);
                log_event(conn, "TIMEOUT SEQ=%u", seq);
                
                if (entry->retries < DATA_MAX_RETRIES) {
                    log_event(conn, "RETX DATA SEQ=%u LEN=%zu", seq, entry->packet.payload_size);
                    send_packet(conn, &entry->packet);
                    entry->retries++;
                    entry->timestamp = now;
                }
            }
        }
    }
}

int has_unacked_data(struct sham_connection *conn) {
    for (int i = 0; i < DEFAULT_WINDOW_SIZE; i++) {
        if (!conn->send_window[i].acked) {
            return 1;
        }
    }
    return 0;
}

char *calculate_md5(const char *filename) {
    FILE *file = fopen(filename, "rb");
    if (!file) {
        return NULL;
    }
    
    MD5_CTX md5_ctx;
    MD5_Init(&md5_ctx);
    
    char buffer[1024];
    size_t bytes;
    while ((bytes = fread(buffer, 1, sizeof(buffer), file)) > 0) {
        MD5_Update(&md5_ctx, buffer, bytes);
    }
    fclose(file);
    
    unsigned char digest[MD5_DIGEST_LENGTH];
    MD5_Final(digest, &md5_ctx);
    
    static char md5_string[33];
    for (int i = 0; i < MD5_DIGEST_LENGTH; i++) {
        sprintf(md5_string + (i * 2), "%02x", digest[i]);
    }
    md5_string[32] = '\0';
    
    return md5_string;
}