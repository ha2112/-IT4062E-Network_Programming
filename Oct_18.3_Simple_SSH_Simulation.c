#include <stdio.h>      // Standard I/O functions
#include <stdlib.h>     // For exit, system
#include <string.h>     // For memset, strlen, snprintf
#include <unistd.h>     // For close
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

    // Create a TCP socket for the server
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == -1)
    {
        perror("Socket creation failed"); // Print error if socket creation fails
        exit(EXIT_FAILURE);
    }

    // Set up the server address
    server_addr.sin_family = AF_INET;         // Use IPv4
    server_addr.sin_addr.s_addr = INADDR_ANY; // Listen on all network interfaces
    server_addr.sin_port = htons(PORT);       // Port number in network byte order

    // Bind the socket to the specified address and port
    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1)
    {
        perror("Bind failed"); // Print error if binding fails
        close(server_fd);
        exit(EXIT_FAILURE);
    }

    // Begin listening for incoming TCP connections (backlog: 5)
    if (listen(server_fd, 5) == -1)
    {
        perror("Listen failed"); // Print error if listen fails
        close(server_fd);
        exit(EXIT_FAILURE);
    }
    printf("Server is listening on port %d...\n", PORT);

    // Main server loop: repeatedly accept new client connections
    while (1)
    {
        // Accept a new connection from a client (blocking call)
        client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_addr_len);
        if (client_fd == -1)
        {
            perror("Accept failed"); // Print error if accept fails
            continue;
        }

        // Print connection info for the connected client
        printf("Client connected: %s:%d\n", inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));

        // Loop for handling client SSH-like commands until client disconnects
        while (1)
        {
            memset(buffer, 0, BUFFER_SIZE); // Clear the buffer before receiving

            // Receive command from the client
            ssize_t bytes_received = recv(client_fd, buffer, BUFFER_SIZE - 1, 0);
            if (bytes_received <= 0)
            {
                printf("Client disconnected.\n"); // If client disconnects or error
                break;
            }

            // Print the command received from the client
            printf("Received command: %s\n", buffer);

            // Build the shell command to run and direct output to a temporary file
            char command[BUFFER_SIZE + 50]; // Extra space for ' > tmp.txt'
            snprintf(command, sizeof(command), "%s > tmp.txt", buffer);

            // Execute the shell command
            int ret = system(command);
            if (ret == -1)
            {
                perror("Command execution failed"); // Print error if system() fails
                break;
            }

            // Open the temporary file with the command's output
            FILE *file = fopen("tmp.txt", "r");
            if (file == NULL)
            {
                perror("Failed to open tmp.txt"); // Print error if tmp.txt fails to open
                break;
            }

            // Send the output contents line by line to the client
            while (fgets(buffer, BUFFER_SIZE, file) != NULL)
            {
                send(client_fd, buffer, strlen(buffer), 0); // Send output chunk to client
            }
            fclose(file);

            // Signal the end of command output to the client
            send(client_fd, "END_OF_OUTPUT", strlen("END_OF_OUTPUT"), 0);
        }

        close(client_fd); // Close the connection to the current client after disconnect
    }

    close(server_fd); // Close the server socket (should never reach here due to infinite loop)
    return 0;
}