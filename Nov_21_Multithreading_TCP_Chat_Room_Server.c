#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <string.h>

// Port number for the chat server
#define SERVER_PORT 5000
// Maximum number of concurrent clients
#define MAX_CLIENT 10
// Size of buffer for chat messages
#define BUFFER_SIZE 1024

// Array to keep track of connected client sockets
int client_socks[MAX_CLIENT];
// Current number of connected clients
int client_count = 0;

// Mutex to protect access to client_socks and client_count (thread safety)
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

// Function for handling communication with one client
void *handle_client(void *arg)
{
    int client_sock = *(int *)arg; // Obtain the socket FD from the pointer argument
    free(arg);                     // Free the dynamically allocated socket FD pointer

    char buffer[BUFFER_SIZE];

    // Main loop: Receive messages from this client and broadcast to others
    while (1)
    {
        ssize_t n = recv(client_sock, buffer, sizeof(buffer) - 1, 0);
        if (n <= 0)
            break;        // Client disconnected or error
        buffer[n] = '\0'; // Null-terminate incoming message

        // Broadcast message to all other clients
        pthread_mutex_lock(&mutex);
        for (int i = 0; i < client_count; i++)
        {
            if (client_socks[i] != client_sock)
            {
                // Send to every client except the sender
                send(client_socks[i], buffer, n, 0);
            }
        }
        pthread_mutex_unlock(&mutex);
    }

    // Remove this client from the list after disconnecting
    pthread_mutex_lock(&mutex);
    for (int i = 0; i < client_count; i++)
    {
        if (client_socks[i] == client_sock)
        {
            // Move the last client FD to the current spot and decrease the count
            client_socks[i] = client_socks[client_count - 1];
            client_count--;
            break;
        }
    }
    pthread_mutex_unlock(&mutex);

    close(client_sock); // Close the socket for this client
    return NULL;
}

int main()
{
    // Create the server listening socket (IPv4, TCP)
    int server_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (server_sock < 0)
    {
        perror("socket");
        exit(1);
    }

    // Populate the server address struct
    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;          // IPv4
    server_addr.sin_port = htons(SERVER_PORT); // Network byte order
    server_addr.sin_addr.s_addr = INADDR_ANY;  // Listen on all interfaces

    // Bind the socket to the address and port
    if (bind(server_sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
    {
        perror("bind");
        exit(1);
    }

    // Start listening for connections
    if (listen(server_sock, 5) < 0)
    {
        perror("listen");
        exit(1);
    }

    printf("Server listening on port %d\n", SERVER_PORT);

    // Main server loop: Accept incoming connections and spawn handler threads
    while (1)
    {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);

        // Accept a new client connection (blocking)
        int client_sock = accept(server_sock, (struct sockaddr *)&client_addr, &client_len);
        if (client_sock < 0)
            continue; // Ignore failed accepts

        // Add the client socket to the list, if space allows
        pthread_mutex_lock(&mutex);
        if (client_count < MAX_CLIENT)
        {
            client_socks[client_count++] = client_sock;
        }
        pthread_mutex_unlock(&mutex);

        // Allocate space to pass the client socket FD to the thread
        int *pclient = malloc(sizeof(int));
        *pclient = client_sock;

        // Create a new thread to handle the client's communication
        pthread_t tid;
        pthread_create(&tid, NULL, handle_client, pclient);
        pthread_detach(tid); // Detach so the resources are freed upon thread exit
    }

    return 0;
}