#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#define PORT 8888        // Server will listen on this port
#define BUFFER_SIZE 1024 // Size of the buffer for receiving messages

int main()
{
    // server_fd: listening socket file descriptor
    // client_fd: connected client socket file descriptor
    int server_fd, client_fd;

    // sockaddr_in structures for server and client addresses
    struct sockaddr_in server_addr, client_addr;

    // Length of client_addr, to be modified by accept()
    socklen_t client_addr_len = sizeof(client_addr);

    // Buffer to hold incoming client messages
    char buffer[BUFFER_SIZE];

    // Message to send to client upon connection
    const char *welcome_message = "Welcome to my first TCP server!\n";

    // 1. Create a TCP socket (IPv4, stream-oriented, protocol = 0)
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == -1)
    {
        perror("Socket creation failed"); // Error message if socket() fails
        exit(EXIT_FAILURE);
    }
    // Socket successfully created, server_fd >= 0

    // 2. Set up server address structure fields explicitly
    server_addr.sin_family = AF_INET;         // IPv4 address family
    server_addr.sin_addr.s_addr = INADDR_ANY; // Accept connections on any local IP address
    server_addr.sin_port = htons(PORT);       // Set the port, make sure it's network byte order

    // 3. Bind the socket to the specified IP and port
    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1)
    {
        perror("Bind failed"); // Error message if bind() fails
        close(server_fd);      // Clean up resource
        exit(EXIT_FAILURE);
    }
    // Socket successfully bound

    // 4. Listen for incoming connections (maximum queue of 5)
    if (listen(server_fd, 5) == -1)
    {
        perror("Listen failed"); // Error message if listen() fails
        close(server_fd);
        exit(EXIT_FAILURE);
    }
    // Listening successfully started

    printf("Server is listening on port %d...\n", PORT);

    // 5. Main server loop: Accept and handle exactly one client connection before terminating
    while (1)
    {
        // Accept new incoming connection; blocks until a client connects.
        client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_addr_len);
        if (client_fd == -1)
        {
            // Accept failed, print error and try to accept again
            perror("Accept failed");
            continue; // Retry accepting next client
        }
        // Successfully accepted connection; client_fd is valid

        // Print client information (IP address and port) for verification
        printf("Client connected: %s:%d\n",
               inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));

        // 6. Send a welcome message to the connected client
        ssize_t bytes_sent = send(client_fd, welcome_message, strlen(welcome_message), 0);
        if (bytes_sent == -1)
        {
            // Error handling for send()
            perror("Failed to send welcome message");
        }
        // send() does not guarantee delivery, just that data is written for transmission

        // 7. Prepare to receive a message from client
        memset(buffer, 0, BUFFER_SIZE);                                       // Zero out the buffer for clean reads
        ssize_t bytes_received = recv(client_fd, buffer, BUFFER_SIZE - 1, 0); // Leave null-terminator space

        // 8. Check what was received
        if (bytes_received > 0)
        {
            // Null-terminate the buffer as good practice (already done by memset, but reiterate)
            buffer[bytes_received] = '\0';

            // Print out the received string to verify the message content
            printf("Received message: %s\n", buffer);
        }
        else if (bytes_received == 0)
        {
            // The client performed an orderly shutdown
            printf("Client closed the connection without sending data.\n");
        }
        else
        {
            // An error occurred with recv()
            perror("Receive failed");
        }

        // 9. Close this client connection; in this design, we handle only one client and then exit
        close(client_fd); // Always close accepted sockets
        printf("Client disconnected.\n");
        break; // Only accept one client for this example (verify: the server exits here)
    }

    // 10. Close the server's listening socket
    close(server_fd);
    // All sockets are closed; program will end
    return 0;
}