#include <stdio.h>     // For printf, perror, etc.
#include <stdlib.h>    // For exit, EXIT_FAILURE
#include <string.h>    // For memset, strlen
#include <unistd.h>    // For close, read, write
#include <arpa/inet.h> // For sockaddr_in, htons, inet_pton, etc.

// Define server and client port numbers and buffer size
#define SERVER_PORT 5000
#define CLIENT_PORT 6000
#define BUFFER_SIZE 1024
#define SERVER_IP "127.0.0.1" // Server IP address (localhost for local testing)

// Function to start the UDP server
void run_server()
{
    int server_socket;                           // Socket file descriptor for the server
    char buffer[BUFFER_SIZE];                    // Buffer for receiving/sending data
    struct sockaddr_in server_addr, client_addr; // Address structures for server and client
    socklen_t addr_len = sizeof(client_addr);    // Length of client address (used by recvfrom/sendto)

    // Create a UDP socket
    server_socket = socket(AF_INET, SOCK_DGRAM, 0);
    if (server_socket < 0)
    {
        perror("Create socket failed\n");
        exit(EXIT_FAILURE);
    }

    // Set up the server address structure
    server_addr.sin_family = AF_INET;          // Use IPv4
    server_addr.sin_addr.s_addr = INADDR_ANY;  // Listen on any local IP address
    server_addr.sin_port = htons(SERVER_PORT); // Server's port, in network byte order

    // Bind the socket to the server address and port
    if (bind(server_socket, (struct sockaddr *)&server_addr, addr_len) < 0)
    {
        perror("Binding failed\n");
        close(server_socket);
        exit(EXIT_FAILURE);
    }

    printf("UDP Server started on port %d...\n", SERVER_PORT);

    // Main loop: receive messages from clients and echo them back
    while (1)
    {
        // Receive message from client
        ssize_t n = recvfrom(server_socket, buffer, BUFFER_SIZE, 0,
                             (struct sockaddr *)&client_addr, &addr_len);

        buffer[n] = '\0';              // Null-terminate the received string
        printf("Receive: %s", buffer); // Print received message

        // Echo the message back to the client
        sendto(server_socket, buffer, strlen(buffer), 0, (struct sockaddr *)&client_addr, addr_len);
    }

    // Close the socket (won't reach here due to infinite loop above)
    close(server_socket);
}

// Function to start the UDP client
void run_client()
{
    int client_socket;                           // Socket file descriptor for the client
    char buffer[BUFFER_SIZE];                    // Buffer for sending/receiving data
    struct sockaddr_in client_addr, server_addr; // Address info for client and server
    socklen_t addr_len = sizeof(server_addr);    // Length of server address (used by recvfrom)

    // Create a UDP socket
    client_socket = socket(AF_INET, SOCK_DGRAM, 0);
    if (client_socket < 0)
    {
        perror("socket failed");
        exit(EXIT_FAILURE);
    }

    // Setup client address structure
    client_addr.sin_family = AF_INET;          // Use IPv4
    client_addr.sin_addr.s_addr = INADDR_ANY;  // Allow receiving datagrams on any local address
    client_addr.sin_port = htons(CLIENT_PORT); // Client's port number

    // Bind the client socket to the client address and port
    if (bind(client_socket, (struct sockaddr *)&client_addr, sizeof(client_addr)) < 0)
    {
        perror("bind failed");
        close(client_socket);
        exit(EXIT_FAILURE);
    }

    // Setup server address structure (destination for outgoing messages)
    server_addr.sin_family = AF_INET;                     // Use IPv4
    server_addr.sin_port = htons(SERVER_PORT);            // Server's port number
    inet_pton(AF_INET, SERVER_IP, &server_addr.sin_addr); // Convert and store server IP address

    printf("UDP Client started (port %d)...\n", CLIENT_PORT);

    // Main loop: read user input, send to server, and print server reply
    while (1)
    {
        printf("Enter message: ");
        fgets(buffer, BUFFER_SIZE, stdin); // Read user input from stdin

        // Send user's message to the server via UDP
        sendto(client_socket, buffer, strlen(buffer), 0,
               (struct sockaddr *)&server_addr, sizeof(server_addr));

        // Receive the response from the server
        ssize_t n = recvfrom(client_socket, buffer, BUFFER_SIZE, 0,
                             (struct sockaddr *)&server_addr, &addr_len);
        buffer[n] = '\0';                     // Null-terminate the server's reply
        printf("Server replied: %s", buffer); // Print server's response
    }

    // Close the client socket (won't reach here due to infinite loop above)
    close(client_socket);
}

int main(int argc, char *argv[])
{
    // Usage check: the program must be called with one argument ("server" or "client")
    if (argc != 2)
    {
        printf("Usage: %s [server|client]\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    // Start server or client depending on user input argument
    if (strcmp(argv[1], "server") == 0)
    {
        run_server();
    }
    else if (strcmp(argv[1], "client") == 0)
    {
        run_client();
    }
    else
    {
        printf("Invalid argument. Use 'server' or 'client'.\n");
    }

    return 0;
}