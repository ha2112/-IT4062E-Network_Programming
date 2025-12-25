#include <stdio.h>      // For printf, perror, FILE, fopen, fgets, etc.
#include <stdlib.h>     // For exit, EXIT_FAILURE, system
#include <string.h>     // For memset, strlen
#include <unistd.h>     // For close, read, write
#include <arpa/inet.h>  // For inet_ntoa, sockaddr_in, htons, INADDR_ANY
#include <sys/socket.h> // For socket, bind, listen, accept

#define PORT 9999
#define BUFFER_SIZE 1024

int main()
{
    int server_fd, client_fd;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_addr_len = sizeof(client_addr);
    char buffer[BUFFER_SIZE];

    // Create a TCP socket
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == -1)
    {
        perror("Socket creation failed"); // Print error on failure
        exit(EXIT_FAILURE);
    }

    // Set up server address struct
    server_addr.sin_family = AF_INET;         // IPv4
    server_addr.sin_addr.s_addr = INADDR_ANY; // Listen on all network interfaces
    server_addr.sin_port = htons(PORT);       // Set port number (network byte order)

    // Bind the socket to the specified IP and port
    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1)
    {
        perror("Bind failed"); // Print error if binding fails
        close(server_fd);
        exit(EXIT_FAILURE);
    }

    // Start listening for incoming client connections (max 5 in queue)
    if (listen(server_fd, 5) == -1)
    {
        perror("Listen failed"); // Print error if listen fails
        close(server_fd);
        exit(EXIT_FAILURE);
    }
    printf("Server is listening on port %d...\n", PORT);

    // Main server loop: Accept and interact with clients
    while (1)
    {
        // Wait for a client to connect
        client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_addr_len);
        if (client_fd == -1)
        {
            perror("Accept failed"); // Print error if accept fails
            continue;
        }

        // Print client's IP and port
        printf("Client connected: %s:%d\n", inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));

        // Loop for receiving commands and sending command output
        while (1)
        {
            memset(buffer, 0, BUFFER_SIZE); // Clear buffer before receiving

            // Receive a command from the client
            ssize_t bytes_received = recv(client_fd, buffer, BUFFER_SIZE - 1, 0);
            if (bytes_received <= 0)
            {
                // If client disconnects or error occurs
                printf("Client disconnected.\n");
                break;
            }

            printf("Received command: %s\n", buffer); // Show what was received

            // Prepare command string for system() with output redirected to tmp.txt
            char command[BUFFER_SIZE + 50];
            snprintf(command, sizeof(command), "%s > tmp.txt", buffer);

            // Execute the received command
            int ret = system(command);
            if (ret == -1)
            {
                perror("Command execution failed"); // Print error on system() failure
                break;
            }

            // Open the output file and send contents back to the client
            FILE *file = fopen("tmp.txt", "r");
            if (file == NULL)
            {
                perror("Failed to open tmp.txt"); // Print error on file open failure
                break;
            }

            // Read the output file line by line and send to the client
            while (fgets(buffer, BUFFER_SIZE, file) != NULL)
            {
                send(client_fd, buffer, strlen(buffer), 0);
            }
            fclose(file);

            // Notify client end of output
            send(client_fd, "END_OF_OUTPUT", strlen("END_OF_OUTPUT"), 0);
        }

        // Close the connection with the current client
        close(client_fd);
    }

    // Close the server socket when shutting down
    close(server_fd);
    return 0;
}