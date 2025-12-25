#include <stdio.h>      // Standard I/O functions
#include <stdlib.h>     // For exit(), EXIT_FAILURE
#include <string.h>     // For memset(), strlen(), strstr()
#include <unistd.h>     // For close(), fork(), etc.
#include <arpa/inet.h>  // For sockaddr_in, inet_ntoa()
#include <sys/socket.h> // For socket APIs
#include <sys/types.h>  // For socket types

typedef struct sockaddr SOCKADDR;
typedef struct sockaddr_in SOCKADDR_IN;

/*
 * A multiprocess echo server using TCP.
 * Accepts connections on port 8888 and echoes messages back to clients.
 * Each client is handled in a separate child process, allowing multiple
 * clients to be served concurrently.
 */
int main()
{
    // Create socket: AF_INET (IPv4), SOCK_STREAM (TCP), IPPROTO_TCP (TCP Protocol)
    int s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s < 0)
    {
        perror("Socket creation failed"); // Print error if socket creation fails
        exit(EXIT_FAILURE);
    }

    // Setup server address (listen on all interfaces, port 8888)
    SOCKADDR_IN saddr;
    saddr.sin_family = AF_INET;         // IPv4
    saddr.sin_port = htons(8888);       // Port 8888 (host to network byte order)
    saddr.sin_addr.s_addr = INADDR_ANY; // Bind to all local interfaces

    // Bind the socket to the address and port
    if (bind(s, (SOCKADDR *)&saddr, sizeof(SOCKADDR_IN)) != 0)
    {
        perror("Bind failed"); // Print error if bind fails
        close(s);
        exit(EXIT_FAILURE);
    }

    // Listen for incoming connections, backlog of 10
    if (listen(s, 10) != 0)
    {
        perror("Listen failed"); // Print error if listen fails
        close(s);
        exit(EXIT_FAILURE);
    }

    printf("[Server] Listening on port 8888...\n");

    // The main server loop: accept and handle incoming client connections
    while (1)
    {
        SOCKADDR_IN caddr; // Struct to hold client address info
        socklen_t clen = sizeof(caddr);

        printf("[Server] Waiting for connection...\n");

        // Accept a new connection and get the client socket descriptor
        int d = accept(s, (SOCKADDR *)&caddr, &clen);
        if (d < 0)
        {
            perror("Accept failed"); // Print error if accept fails
            continue;                // Server keeps running on accept error
        }

        // Print info about connected client
        printf("[Server] Connection from %s:%d\n", inet_ntoa(caddr.sin_addr), ntohs(caddr.sin_port));

        // Fork a new process to handle the client
        if (fork() == 0)
        {
            // Child process: handle client communication
            close(s); // Child doesn't need the listening socket

            while (1)
            {
                char buffer[1024] = {0}; // Buffer to receive client data
                int received = recv(d, buffer, sizeof(buffer) - 1, 0);
                if (received <= 0)
                {
                    // Client closed connection or error occurred
                    printf("[Child] Client disconnected.\n");
                    close(d);
                    break;
                }

                // Print the received message
                printf("[Child] Received %d bytes from %s: %s\n",
                       received, inet_ntoa(caddr.sin_addr), buffer);

                // Echo the received message back to the client
                send(d, buffer, received, 0);

                // If client says "bye", close connection
                if (strstr(buffer, "bye") != NULL)
                {
                    printf("[Child] Client said bye. Closing.\n");
                    close(d);
                    break;
                }
            }
            // End child process after client disconnects or says bye
            exit(0);
        }
        // Parent process: close the connected client socket (handled by child)
        close(d);
    }

    // Server shut down (not reachable due to infinite loop, but good practice)
    close(s);
    return 0;
}