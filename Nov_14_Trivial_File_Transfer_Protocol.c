#include <stdio.h>      // Standard I/O functions
#include <stdlib.h>     // For exit(), etc.
#include <string.h>     // String operations
#include <unistd.h>     // For fork(), close(), etc.
#include <errno.h>      // For errno
#include <arpa/inet.h>  // For sockaddr_in, htons/ntohs, inet_ntoa, etc.
#include <sys/socket.h> // For socket APIs
#include <sys/types.h>  // For various type definitions
#include <sys/wait.h>   // For waitpid()
#include <fcntl.h>      // File control options

#define TFTP_PORT 69
#define BUFSIZE 516 // TFTP: 2 bytes opcode + 2 bytes block + up to 512 bytes data (per RFC1350)
#define DATA_SIZE 512
#define TIMEOUT_SEC 5 // Timeout for retransmitting packets (seconds)
#define MAX_RETRIES 5 // Maximum retransmissions allowed per block

// TFTP opcode assignments (RFC1350)
enum
{
    OP_RRQ = 1,  // Read request
    OP_WRQ = 2,  // Write request
    OP_DATA = 3, // Data packet
    OP_ACK = 4,  // Acknowledgement packet
    OP_ERROR = 5 // Error packet
};

// Sends a TFTP error packet to the specified client
void send_error(int sock, struct sockaddr_in *to, socklen_t tolen, int code, const char *msg)
{
    char buf[BUFSIZE];
    uint16_t op = htons(OP_ERROR);
    uint16_t ec = htons(code);
    memcpy(buf, &op, 2);
    memcpy(buf + 2, &ec, 2);
    strncpy(buf + 4, msg, BUFSIZE - 5);
    size_t len = 4 + strlen(msg) + 1; // +1 for error message null terminator
    sendto(sock, buf, len, 0, (struct sockaddr *)to, tolen);
}

// Handles TFTP Read Requests from a client (OP_RRQ)
// Reads the requested file and sends it block-by-block via DATA packets, waiting for ACK each time
void handle_rrq(int sock, struct sockaddr_in *client, socklen_t clientlen, const char *filename)
{
    FILE *f = fopen(filename, "rb"); // Open file for reading in binary mode
    if (!f)
    {
        send_error(sock, client, clientlen, 1, "File not found");
        return;
    }

    uint16_t block = 1; // TFTP DATA blocks start at 1
    char data_buf[BUFSIZE];
    ssize_t nread;
    struct sockaddr_in peer = *client; // Peer client's address
    socklen_t peerlen = clientlen;
    int retries;
    fd_set rfds;
    struct timeval tv;

    while (1)
    {
        // Prepare DATA packet structure: [opcode][block][data]
        uint16_t opn = htons(OP_DATA);
        uint16_t blk = htons(block);
        memcpy(data_buf, &opn, 2);
        memcpy(data_buf + 2, &blk, 2);
        nread = fread(data_buf + 4, 1, DATA_SIZE, f); // Read file chunk
        size_t pktlen = 4 + nread;                    // Header + payload

        // Loop: Transmit DATA packet and await correct ACK (with retransmission on timeout)
        retries = 0;
        while (retries < MAX_RETRIES)
        {
            if (sendto(sock, data_buf, pktlen, 0, (struct sockaddr *)&peer, peerlen) < 0)
            {
                perror("sendto");
                fclose(f);
                return;
            }

            // Wait for ACK (blocking up to TIMEOUT_SEC)
            FD_ZERO(&rfds);
            FD_SET(sock, &rfds);
            tv.tv_sec = TIMEOUT_SEC;
            tv.tv_usec = 0;

            int rv = select(sock + 1, &rfds, NULL, NULL, &tv);
            if (rv > 0 && FD_ISSET(sock, &rfds))
            {
                char rbuf[BUFSIZE];
                ssize_t rlen = recvfrom(sock, rbuf, sizeof(rbuf), 0, (struct sockaddr *)&peer, &peerlen);
                if (rlen >= 4)
                {
                    uint16_t rop, rblk;
                    memcpy(&rop, rbuf, 2);
                    memcpy(&rblk, rbuf + 2, 2);
                    rop = ntohs(rop);
                    rblk = ntohs(rblk);
                    if (rop == OP_ACK && rblk == block)
                    {
                        break; // Correct ACK received: continue to next block
                    }
                    else if (rop == OP_ERROR)
                    {
                        fprintf(stderr, "Client sent error. Aborting\n");
                        fclose(f);
                        return;
                    }
                    else
                    {
                        // Unexpected or duplicate packet, ignore
                    }
                }
            }
            else
            {
                // Timeout: No ACK received, retransmit DATA packet
                retries++;
                continue;
            }
        }
        if (retries == MAX_RETRIES)
        {
            fprintf(stderr, "Max retries, aborting transfer\n");
            fclose(f);
            return;
        }

        if (nread < DATA_SIZE)
        {
            // Last packet has less than 512 bytes: transfer complete
            fclose(f);
            return;
        }
        block++;
        if (block == 0)
            block = 1; // TFTP block numbers are uint16, wrap to 1 if overflows
    }
}

// Handles TFTP Write Requests from a client (OP_WRQ)
// Receives file data via DATA packets and sends ACKs for each block received
void handle_wrq(int sock, struct sockaddr_in *client, socklen_t clientlen, const char *filename)
{
    FILE *f = fopen(filename, "wb"); // Open file for writing in binary mode
    if (!f)
    {
        send_error(sock, client, clientlen, 2, "Access violation (cannot create file)");
        return;
    }

    uint16_t block = 0; // TFTP expects first ACK for block 0 before client sends DATA block 1
    char buf[BUFSIZE];
    struct sockaddr_in peer = *client;
    socklen_t peerlen = clientlen;
    int retries;
    fd_set rfds;
    struct timeval tv;

    // Send initial ACK block 0 to initiate client's DATA transmission
    uint16_t ackop = htons(OP_ACK);
    uint16_t ackblk = htons(0);
    char ackpkt[4];
    memcpy(ackpkt, &ackop, 2);
    memcpy(ackpkt + 2, &ackblk, 2);

    if (sendto(sock, ackpkt, 4, 0, (struct sockaddr *)&peer, peerlen) < 0)
    {
        perror("sendto");
        fclose(f);
        return;
    }

    while (1)
    {
        // Loop: Wait for DATA packet and respond with ACK (with retransmission on timeout)
        retries = 0;
        while (retries < MAX_RETRIES)
        {
            FD_ZERO(&rfds);
            FD_SET(sock, &rfds);
            tv.tv_sec = TIMEOUT_SEC;
            tv.tv_usec = 0;
            int rv = select(sock + 1, &rfds, NULL, NULL, &tv);
            if (rv > 0 && FD_ISSET(sock, &rfds))
            {
                ssize_t rlen = recvfrom(sock, buf, sizeof(buf), 0, (struct sockaddr *)&peer, &peerlen);
                if (rlen >= 4)
                {
                    uint16_t rop, rblk;
                    memcpy(&rop, buf, 2);
                    memcpy(&rblk, buf + 2, 2);
                    rop = ntohs(rop);
                    rblk = ntohs(rblk);
                    if (rop == OP_DATA && rblk == block + 1)
                    {
                        // DATA block received in correct order
                        size_t dlen = rlen - 4;
                        if (dlen > 0)
                            fwrite(buf + 4, 1, dlen, f); // Write payload to file
                        block++;
                        // Send ACK for this block
                        uint16_t ackopn = htons(OP_ACK);
                        uint16_t ackblkn = htons(block);
                        char ack2[4];
                        memcpy(ack2, &ackopn, 2);
                        memcpy(ack2 + 2, &ackblkn, 2);
                        sendto(sock, ack2, 4, 0, (struct sockaddr *)&peer, peerlen);
                        if (dlen < DATA_SIZE)
                        {
                            // Last DATA packet indicated by less than 512 bytes
                            fclose(f);
                            return;
                        }
                        break; // Wait for next DATA packet
                    }
                    else if (rop == OP_ERROR)
                    {
                        fprintf(stderr, "Client sent error. Aborting\n");
                        fclose(f);
                        return;
                    }
                    else
                    {
                        // Unexpected/duplicate, resend ACK for last received block
                        uint16_t ackopn = htons(OP_ACK);
                        uint16_t ackblkn = htons(block);
                        char ack2[4];
                        memcpy(ack2, &ackopn, 2);
                        memcpy(ack2 + 2, &ackblkn, 2);
                        sendto(sock, ack2, 4, 0, (struct sockaddr *)&peer, peerlen);
                    }
                }
            }
            else
            {
                // Timeout: resend last ACK
                uint16_t ackopn = htons(OP_ACK);
                uint16_t ackblkn = htons(block);
                char ack2[4];
                memcpy(ack2, &ackopn, 2);
                memcpy(ack2 + 2, &ackblkn, 2);
                sendto(sock, ack2, 4, 0, (struct sockaddr *)&peer, peerlen);
                retries++;
            }
        }
        if (retries == MAX_RETRIES)
        {
            fprintf(stderr, "Max retries, aborting transfer\n");
            fclose(f);
            return;
        }
    }
}

// Entry point: TFTP server main loop for handling requests
int main()
{
    int sock;
    struct sockaddr_in servaddr, cliaddr;
    char buf[BUFSIZE];

    // 1. Create UDP socket for TFTP server
    sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0)
    {
        perror("socket");
        exit(1);
    }

    // 2. Bind to all interfaces, TFTP port 69
    memset(&servaddr, 0, sizeof(servaddr));
    servaddr.sin_family = AF_INET;
    servaddr.sin_addr.s_addr = INADDR_ANY;
    servaddr.sin_port = htons(TFTP_PORT);

    if (bind(sock, (struct sockaddr *)&servaddr, sizeof(servaddr)) < 0)
    {
        perror("bind");
        close(sock);
        exit(1);
    }

    printf("TFTP server listening on UDP %d\n", TFTP_PORT);

    // 3. Main server loop: Wait for new requests (RRQ/WRQ) and fork handler for each
    while (1)
    {
        socklen_t len = sizeof(cliaddr);
        ssize_t n = recvfrom(sock, buf, sizeof(buf), 0, (struct sockaddr *)&cliaddr, &len);
        if (n < 0)
        {
            if (errno == EINTR)
                continue;
            perror("recvfrom");
            continue;
        }
        if (n < 2)
            continue;
        uint16_t op;
        memcpy(&op, buf, 2);
        op = ntohs(op);

        // Only support RRQ/WRQ on main port (ignoring DATA/ACK/ERROR received here)
        if (op == OP_RRQ || op == OP_WRQ)
        {
            // Parse filename and mode ("netascii" or "octet") from TFTP request
            char filename[256] = {0};
            char mode[32] = {0};
            strncpy(filename, buf + 2, sizeof(filename) - 1);
            size_t fname_len = strlen(filename);
            if (2 + fname_len + 1 < (size_t)n)
            {
                strncpy(mode, buf + 2 + fname_len + 1, sizeof(mode) - 1);
            }
            printf("Request from %s:%d - %s %s (mode=%s)\n",
                   inet_ntoa(cliaddr.sin_addr), ntohs(cliaddr.sin_port),
                   (op == OP_RRQ) ? "RRQ" : "WRQ", filename, mode);

            // Fork: Each request handled in separate child process on ephemeral UDP port
            pid_t pid = fork();
            if (pid < 0)
            {
                perror("fork");
                continue;
            }
            else if (pid == 0)
            {
                // Child process: Create new UDP socket and bind to ephemeral port
                int sock2 = socket(AF_INET, SOCK_DGRAM, 0);
                if (sock2 < 0)
                {
                    perror("socket2");
                    exit(1);
                }
                // Bind to ephemeral port (OS-chosen)
                struct sockaddr_in s2;
                memset(&s2, 0, sizeof(s2));
                s2.sin_family = AF_INET;
                s2.sin_addr.s_addr = INADDR_ANY;
                s2.sin_port = htons(0);
                if (bind(sock2, (struct sockaddr *)&s2, sizeof(s2)) < 0)
                {
                    perror("bind2");
                    close(sock2);
                    exit(1);
                }
                if (op == OP_RRQ)
                    handle_rrq(sock2, &cliaddr, len, filename); // Serve RRQ
                else
                    handle_wrq(sock2, &cliaddr, len, filename); // Serve WRQ
                close(sock2);
                exit(0);
            }
            else
            {
                // Parent: Continue listening, occasionally reap zombie children
                while (waitpid(-1, NULL, WNOHANG) > 0)
                {
                }
            }
        }
        else
        {
            // Only RRQ/WRQ expected on port 69; respond to others with error
            send_error(sock, &cliaddr, len, 4, "Illegal TFTP operation");
        }
    }

    // Not reached, but proper resource cleanup
    close(sock);
    return 0;
}