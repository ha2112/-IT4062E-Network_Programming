#define _POSIX_C_SOURCE 199309L
#include <stdio.h>      // Standard I/O functions
#include <stdlib.h>     // For exit, EXIT_FAILURE
#include <string.h>     // For memset, strlen, strstr
#include <unistd.h>     // For close, fork, getpid, getppid
#include <arpa/inet.h>  // For sockaddr_in, htons, INADDR_ANY
#include <signal.h>     // For sigaction, sigqueue, signals
#include <sys/socket.h> // For sockets APIs

#define PORT 8888      // TCP port number the server listens on
#define MAX_CLIENTS 10 // Maximum number of clients supported

int clients[MAX_CLIENTS]; // Array to store connected client sockets
int num_clients = 0;      // Number of connected clients
int server_fd;            // Server socket file descriptor

// --- Signal handler for SIGUSR1 ---
// Prints a message when a child notifies the parent.
// SIGUSR1 is used by children to tell the parent a message was handled.
void sig_handler(int sig, siginfo_t *info, void *context)
{
    if (sig == SIGUSR1)
    {
        printf("[Parent] A child received a message.\n");
    }
}

// --- Broadcast message to all clients except the sender ---
// sender_fd: the client socket that sent the original message
// msg: the message to forward
void broadcast(int sender_fd, char *msg)
{
    for (int i = 0; i < num_clients; i++)
    {
        // Don't send the message back to the sender
        if (clients[i] != sender_fd)
        {
            send(clients[i], msg, strlen(msg), 0);
        }
    }
}

int main()
{
    // Set up the SIGUSR1 handler (to notify on message relay by children)
    struct sigaction sa;
    sa.sa_sigaction = sig_handler;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGUSR1, &sa, NULL);

    // Create the TCP socket for the server
    server_fd = socket(AF_INET, SOCK_STREAM, 0);

    // Set up the server address structure
    struct sockaddr_in saddr;
    saddr.sin_family = AF_INET;
    saddr.sin_port = htons(PORT);       // Convert port to network byte order
    saddr.sin_addr.s_addr = INADDR_ANY; // Listen on all local interfaces

    // Bind the socket to the address and port
    bind(server_fd, (struct sockaddr *)&saddr, sizeof(saddr));

    // Begin listening for incoming client connections (backlog: 10)
    listen(server_fd, 10);
    printf("[Server] Listening on port %d...\n", PORT);

    // Main server loop: accept and handle connections from new clients
    while (1)
    {
        struct sockaddr_in caddr;       // Client address struct
        socklen_t clen = sizeof(caddr); // Client address length

        // Accept a new client connection (blocking call)
        int client_fd = accept(server_fd, (struct sockaddr *)&caddr, &clen);

        // Store the new client socket in the clients array
        clients[num_clients++] = client_fd;

        // Fork a new child process to handle communication with this client
        if (fork() == 0)
        {                      // Child process branch
            char buffer[1024]; // Buffer for receiving messages

            // Communication loop: receive and broadcast messages until disconnect/bye
            while (1)
            {
                memset(buffer, 0, sizeof(buffer)); // Clear buffer before receiving
                int n = recv(client_fd, buffer, sizeof(buffer) - 1, 0);
                if (n <= 0)
                    break; // Client disconnected or error

                printf("[Child] Received: %s", buffer);

                // Notify parent that a message was received via SIGUSR1
                union sigval value;
                value.sival_int = getpid();
                sigqueue(getppid(), SIGUSR1, value);

                // Forward the received message to all other clients
                broadcast(client_fd, buffer);

                // If the message contains "bye", close connection and exit child
                if (strstr(buffer, "bye"))
                    break;
            }
            // Cleanup: Close client socket and exit child process
            close(client_fd);
            exit(0);
        }
        // Only parent reaches here after fork. Notify server-side about new connection.
        printf("[Server] Client connected!\n");
    }
}