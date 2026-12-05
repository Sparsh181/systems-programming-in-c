# SHAM: A Reliable Transport Protocol over UDP

**A TCP-like reliable byte stream built on top of UDP sockets in C.** It has a connection handshake, sequence numbers, a sliding window, cumulative ACKs, retransmission on timeout and on duplicate ACKs, flow control, and graceful shutdown. File transfer (checked with MD5) and two-way chat run on top of it.

## Protocol

### Header (12 bytes, network byte order)

```
 0                   1                   2                   3
 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
+---------------------------------------------------------------+
|                        Sequence Number                        |
+---------------------------------------------------------------+
|                     Acknowledgment Number                     |
+-------------------------------+-------------------------------+
|     Flags (SYN|ACK|FIN)       |          Window Size          |
+-------------------------------+-------------------------------+
|                    Payload (up to 1024 bytes)                 |
```

### Mechanisms

| Mechanism | How it works |
|---|---|
| **Connection setup** | 3-way handshake (SYN → SYN-ACK → ACK) with random initial sequence numbers |
| **Teardown** | FIN / ACK exchange. The sender first waits until all data has been acknowledged |
| **State machine** | TCP-style states: CLOSED, LISTEN, SYN_SENT, SYN_RECEIVED, ESTABLISHED, FIN_WAIT_1/2, CLOSE_WAIT, LAST_ACK, TIME_WAIT |
| **Sliding window** | Up to 10 unacknowledged segments of 1 KB in flight. Each one stays buffered until a cumulative ACK covers it |
| **Retransmission** | A 1-second timer per segment, plus **fast retransmit** after 3 duplicate ACKs |
| **Flow control** | The receiver advertises free buffer space in the 16-bit window field; the sender limits bytes in flight to the smaller of its own window and the receiver's |
| **Ordering** | The receiver accepts only the next expected segment and sends a duplicate ACK for anything out of order |
| **Loss simulation** | An optional `loss_rate` drops incoming packets at random to exercise retransmission |
| **Logging** | `RUDP_LOG=1` logs every send, receive, timeout, retransmission and window update |

## Build & run

Requires OpenSSL (`libssl-dev`) for MD5.

```bash
make

# File transfer
./server 9000 [loss_rate]
./client 127.0.0.1 9000 <input_file> <output_name> [loss_rate]
# when the transfer finishes, the server prints the MD5 of the received file

# Chat
./server 9000 --chat [loss_rate]
./client 127.0.0.1 9000 --chat [loss_rate]      # type /quit to exit
```

### Tested

A 300 KB random binary file, sent over loopback:

| Simulated loss | Result |
|---|---|
| 0% | Delivered in about 2 s; MD5 matches |
| 10% | Delivered; MD5 matches (every loss is recovered by retransmission) |

At very high loss rates (20% or more on each side), the connection handshake itself can fail, because the final ACK of the handshake is not retransmitted.

## Code

| File | Contents |
|---|---|
| [`sham.h`](sham.h) / [`sham.c`](sham.c) | Protocol library: packets, handshake, send and receive paths, ACK processing, retransmission timer, teardown, MD5 |
| [`server.c`](server.c) | Receiver: file mode (writes the file, prints its MD5) and chat mode |
| [`client.c`](client.c) | Sender: file mode with a progress bar, and interactive chat mode |

← Back to [Systems Programming in C](../README.md)
