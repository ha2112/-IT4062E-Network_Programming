#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <stdbool.h>

#define SERVER_PORT 5000      // UDP server port number
#define MAX_CLIENT 10         // Maximum number of clients the server can track
#define BUFFER_SIZE 1024      // Buffer size for messages
#define SERVER_IP "127.0.0.1" // Localhost IP for client connection

// Maintain a list of known UDP clients (by sockaddr_in)
struct sockaddr_in client_list[MAX_CLIENT];
int num_clients = 0; // Keep track of how many clients are currently known

// Checks if a client (address) is already tracked.
// Returns true if the client is in the list, false otherwise.
bool is_client_known(struct sockaddr_in *addr)
{
    for (int i = 0; i < num_clients; i++)
    {
        // Compare both IP address and port
        if (client_list[i].sin_addr.s_addr == addr->sin_addr.s_addr &&
            client_list[i].sin_port == addr->sin_port)
        {
            return true;
        }
    }
    return false;
}

// Adds a new client to the client list if there's space.
void add_client(struct sockaddr_in *addr)
{
    if (num_clients < MAX_CLIENT)
    {
        client_list[num_clients] = *addr;
        num_clients++;

        // Log client addition by printing IP and port.
        char client_ip_str[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &(addr->sin_addr), client_ip_str, INET_ADDRSTRLEN);
        printf("[Server] New client added: %s:%d. (Total: %d)\n", client_ip_str, ntohs(addr->sin_port), num_clients);
    }
    else
    {
        printf("[Server] Max clients reached, cannot add more to the server.\n");
    }
}

// Function to run the UDP chatroom server
void run_server()
{
    int server_socket;
    char buffer[BUFFER_SIZE];
    struct sockaddr_in server_addr, client_addr;
    socklen_t addr_len = sizeof(client_addr);

    // Create UDP socket
    server_socket = socket(AF_INET, SOCK_DGRAM, 0);
    if (server_socket < 0)
    {
        perror("Create socket failed\n");
        exit(EXIT_FAILURE);
    }

    // Set up server information: IPv4, any local IP, and port number
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(SERVER_PORT);

    // Bind the socket so we receive datagrams sent to the specified port
    if (bind(server_socket, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
    {
        perror("Binding failed\n");
        close(server_socket);
        exit(EXIT_FAILURE);
    }

    printf("UDP Server started on port %d...\n", SERVER_PORT);

    // Main server loop: receive messages, manage clients, relay messages
    while (1)
    {
        // Receive a message from any client
        ssize_t n = recvfrom(server_socket, buffer, BUFFER_SIZE, 0, (struct sockaddr *)&client_addr, &addr_len);
        if (n <= 0)
        {
            // Ignore invalid/empty messages
            continue;
        }
        buffer[n] = '\0'; // Null-terminate message

        // Print message along with sender's IP and port
        char client_ip_str[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &(client_addr.sin_addr), client_ip_str, INET_ADDRSTRLEN);
        printf("[Server] Receive message from %s:%d: %s", client_ip_str, ntohs(client_addr.sin_port), buffer);

        // If sender is new, add them to the clients list
        if (!is_client_known(&client_addr))
        {
            add_client(&client_addr);
        }

        // Broadcast the message to every other known client (except the sender)
        for (int i = 0; i < num_clients; i++)
        {
            if (client_list[i].sin_addr.s_addr != client_addr.sin_addr.s_addr ||
                client_list[i].sin_port != client_addr.sin_port)
            {
                sendto(server_socket, buffer, n, 0, (struct sockaddr *)&client_list[i], addr_len);
            }
        }
    }
    close(server_socket);
}

// Function to run a UDP client that participates in the chatroom
void run_client()
{
    int client_socket;
    char buffer[BUFFER_SIZE];
    struct sockaddr_in client_addr, server_addr;
    socklen_t addr_len = sizeof(server_addr);

    // Create UDP socket for client
    client_socket = socket(AF_INET, SOCK_DGRAM, 0);
    if (client_socket < 0)
    {
        perror("socket failed");
        exit(EXIT_FAILURE);
    }

    // Set up server's address and port to send messages to (no binding for client)
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(SERVER_PORT);
    inet_pton(AF_INET, SERVER_IP, &server_addr.sin_addr);

    printf("[Client] Connected to %s:%d\n", SERVER_IP, SERVER_PORT);

    // Split into two processes: one to receive and print messages, one to send user input
    if (fork() == 0)
    {
        // Child process: continually receive and display messages from the server
        while (1)
        {
            ssize_t n = recvfrom(client_socket, buffer, BUFFER_SIZE - 1, 0, NULL, NULL);
            if (n <= 0)
            {
                continue;
            }
            buffer[n] = '\0';
            printf("\n[Chat] %s", buffer);
            fflush(stdout);
        }
    }

    // Parent process: read user input from stdin and send to the server
    while (1)
    {
        fgets(buffer, BUFFER_SIZE, stdin);
        sendto(client_socket, buffer, strlen(buffer), 0, (struct sockaddr *)&server_addr, sizeof(server_addr));
    }
}

int main(int argc, char *argv[])
{
    // Validate command line arguments
    if (argc != 2)
    {
        printf("Usage: %s [server|client]\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    // Choose role based on user argument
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