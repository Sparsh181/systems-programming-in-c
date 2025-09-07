// // packet.h
// #ifndef SHAM_H
// #define SHAM_H

// #include <stdint.h>

// #define SYN 0x1
// #define ACK 0x2
// #define FIN 0x4


// #define PAYLOAD_SIZE 1024
// #define WINDOW_SIZE 5
// #define TIMEOUT_SEC 2



// typedef struct {
//     int seq_num;
//     int ack_num;
//     int is_ack;
//     int size;                  // actual data size
//     char data[PAYLOAD_SIZE];   // payload
// } Packet;

// typedef struct {
//     Packet packet;
//     int sent;       // has been sent?
//     int acked;      // has been acknowledged?
// } DataPacket;

// #endif

#ifndef SHAM_H
#define SHAM_H

#include <stdint.h>
#include <sys/time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <time.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/select.h>

// Protocol constants
#define MAX_PAYLOAD_SIZE 1024
#define MAX_PACKET_SIZE (sizeof(struct sham_header) + MAX_PAYLOAD_SIZE)
#define DEFAULT_WINDOW_SIZE 10
#define RECV_BUFFER_SIZE 65536
#define TIMEOUT_SECONDS 1
#define MAX_RETRIES 3

// Flag definitions
#define SYN_FLAG 0x1
#define ACK_FLAG 0x2
#define FIN_FLAG 0x4

// SHAM protocol header structure
struct sham_header {
    uint32_t seq_num;      // Sequence Number
    uint32_t ack_num;      // Acknowledgment Number
    uint16_t flags;        // Control flags (SYN, ACK, FIN)
    uint16_t window_size;  // Flow control window size
};

// SHAM packet structure
struct sham_packet {
    struct sham_header header;
    char payload[MAX_PAYLOAD_SIZE];
    size_t payload_size;
};

// Connection state
typedef enum {
    STATE_CLOSED,
    STATE_LISTEN,
    STATE_SYN_SENT,
    STATE_SYN_RECEIVED,
    STATE_ESTABLISHED,
    STATE_FIN_WAIT_1,
    STATE_FIN_WAIT_2,
    STATE_CLOSE_WAIT,
    STATE_CLOSING,
    STATE_LAST_ACK,
    STATE_TIME_WAIT
} connection_state_t;

// Sliding window entry
struct window_entry {
    struct sham_packet packet;
    struct timeval timestamp;
    int retries;
    int acked;
};

// Connection structure
struct sham_connection {
    int sockfd;
    struct sockaddr_in peer_addr;
    socklen_t peer_len;
    
    connection_state_t state;
    
    // Sequence numbers
    uint32_t seq_num;
    uint32_t ack_num;
    uint32_t last_byte_sent;
    uint32_t last_byte_acked;
    
    // Flow control
    uint16_t send_window_size;
    uint16_t recv_window_size;
    uint16_t advertised_window;
    
    // Sliding window
    struct window_entry send_window[DEFAULT_WINDOW_SIZE];
    int window_base;
    int next_seq_num;
    
    // Receive buffer
    char recv_buffer[RECV_BUFFER_SIZE];
    int recv_buffer_used;
    uint32_t expected_seq;
    
    // Loss simulation
    double loss_rate;
    
    // Logging
    FILE *log_file;
    int logging_enabled;
};

// Function declarations
void init_connection(struct sham_connection *conn, int sockfd, double loss_rate);
void cleanup_connection(struct sham_connection *conn);

// Packet creation and handling
struct sham_packet create_packet(uint32_t seq, uint32_t ack, uint16_t flags, 
                                uint16_t window, const char *data, size_t data_len);
int send_packet(struct sham_connection *conn, struct sham_packet *packet);
int receive_packet(struct sham_connection *conn, struct sham_packet *packet);

// Protocol functions
int sham_connect(struct sham_connection *conn, const char *server_ip, int server_port);
int sham_listen(struct sham_connection *conn, int port);
int sham_accept(struct sham_connection *server_conn, struct sham_connection *client_conn);
int sham_send_data(struct sham_connection *conn, const char *data, size_t len);
int sham_receive_data(struct sham_connection *conn, char *buffer, size_t buffer_size);
int sham_close(struct sham_connection *conn);

// Utility functions
void log_event(struct sham_connection *conn, const char *format, ...);
int should_drop_packet(double loss_rate);
uint32_t generate_initial_seq(void);
void print_packet_info(const char *prefix, struct sham_packet *packet);
char *calculate_md5(const char *filename);

// Timer and retransmission
void handle_timeout(struct sham_connection *conn);
void process_ack(struct sham_connection *conn, uint32_t ack_num, uint16_t window);
int has_unacked_data(struct sham_connection *conn);

#endif // SHAM_H