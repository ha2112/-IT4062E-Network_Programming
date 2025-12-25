#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <string.h>

// Server configuration macros
#define SERVER_PORT 9999   // Port number to listen on
#define MAX_CLIENT 10      // Maximum number of concurrent clients
#define BUFFER_SIZE 4096   // Buffer size for command and output
#define FILENAME "tmp.txt" // Temporary output file for command execution

int client_socks[MAX_CLIENT]; // Array to keep track of client sockets
int client_count = 0;         // Current number of connected clients

pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER; // Mutex to protect shared resources

// Thread function to handle a single client connection
void *handle_client(void *arg)
{
    int client_sock = *(int *)arg; // Extract client socket fd
    free(arg);                     // Free the allocated memory for socket fd

    char buffer[BUFFER_SIZE];       // Buffer for receiving command from client
    char command[BUFFER_SIZE + 20]; // Buffer to build shell command for execution
    char file_buffer[BUFFER_SIZE];  // Buffer for reading command output from file

    while (1)
    {
        // Clear buffer and receive client input
        memset(buffer, 0, sizeof(buffer));
        ssize_t n = recv(client_sock, buffer, sizeof(buffer) - 1, 0);
        if (n <= 0)
        {
            printf("Client disconnected.\n"); // Notify on client disconnect
            break;
        }
        buffer[n] = '\0';
        // Remove newline and carriage return for safety (handle telnet style input)
        buffer[strcspn(buffer, "\n")] = 0;
        buffer[strcspn(buffer, "\r")] = 0;

        // If client sent empty input, ignore and wait for next
        if (strlen(buffer) == 0)
            continue;

        // Lock mutex before using the shared temporary file to avoid race condition
        pthread_mutex_lock(&mutex);

        // Build the shell command, redirect output to temporary file
        snprintf(command, sizeof(command), "%s > %s", buffer, FILENAME);

        // Execute the client's command using the constructed command string
        int ret = system(command);

        if (ret != 0)
        {
            // If command failed to execute, inform client
            char *error_msg = "Command failed to execute.\n";
            send(client_sock, error_msg, strlen(error_msg), 0);
        }
        else
        {
            // Open the output file and send its contents back to client
            FILE *fp = fopen(FILENAME, "r");
            if (fp != NULL)
            {
                while (1)
                {
                    // Read the generated output file in chunks
                    size_t bytes_read = fread(file_buffer, 1, sizeof(file_buffer), fp);
                    if (bytes_read > 0)
                    {
                        send(client_sock, file_buffer, bytes_read, 0);
                    }
                    if (bytes_read < sizeof(file_buffer))
                    {
                        // End of file reached
                        break;
                    }
                }
                fclose(fp);
                // Send an end-of-output marker to the client
                char *end_msg = "\n--- End of Output ---\n";
                send(client_sock, end_msg, strlen(end_msg), 0);
            }
            else
            {
                // If failed to read the output file, notify client
                char *msg = "Error reading output file.\n";
                send(client_sock, msg, strlen(msg), 0);
            }
        }
        // Unlock mutex after command execution and file reading
        pthread_mutex_unlock(&mutex);
    }

    // Remove current client from client_socks[] upon disconnect
    pthread_mutex_lock(&mutex);
    for (int i = 0; i < client_count; i++)
    {
        if (client_socks[i] == client_sock)
        {
            client_socks[i] = client_socks[client_count - 1]; // Replace with last,
            client_count--;                                   // decrease total count
            break;
        }
    }
    pthread_mutex_unlock(&mutex);

    close(client_sock); // Close this client's socket
    return NULL;        // Thread exits
}

int main()
{
    // Create TCP socket
    int server_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (server_sock < 0)
    {
        perror("socket"); // On failure
        exit(1);
    }

    // Populate server address struct with family, port and any-address
    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(SERVER_PORT);
    server_addr.sin_addr.s_addr = INADDR_ANY;

    // Bind the socket to an address/port
    if (bind(server_sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
    {
        perror("bind");
        exit(1);
    }

    // Begin listening for incoming connections (backlog queue=5)
    if (listen(server_sock, 5) < 0)
    {
        perror("listen");
        exit(1);
    }

    printf("Server listening on port %d\n", SERVER_PORT);

    // Main server loop: accept and handle clients
    while (1)
    {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);

        // Accept a new incoming client connection
        int client_sock = accept(server_sock, (struct sockaddr *)&client_addr, &client_len);
        if (client_sock < 0)
            continue; // Ignore failed accepts

        // Add to client list if space available
        pthread_mutex_lock(&mutex);
        if (client_count < MAX_CLIENT)
        {
            client_socks[client_count++] = client_sock;
        }
        pthread_mutex_unlock(&mutex);

        // Allocate memory for client socket descriptor to pass to thread handler
        int *pclient = malloc(sizeof(int));
        *pclient = client_sock;

        // Create a new thread to handle client communication
        pthread_t tid;
        pthread_create(&tid, NULL, handle_client, pclient);
        pthread_detach(tid); // Detach thread to reclaim resources automatically when finished
    }

    // Cleanup: release resources (would only run if main loop exits)
    pthread_mutex_destroy(&mutex);
    close(server_sock);

    return 0;
}
int client_sock = accept(server_sock, (struct sockaddr *)&client_addr, &client_len);
if (client_sock < 0)
    continue;

pthread_mutex_lock(&mutex);
if (client_count < MAX_CLIENT)
{
    client_socks[client_count++] = client_sock;
}
pthread_mutex_unlock(&mutex);

int *pclient = malloc(sizeof(int));
*pclient = client_sock;

pthread_t tid;
pthread_create(&tid, NULL, handle_client, pclient);
pthread_detach(tid);
}
pthread_mutex_destroy(&mutex);
close(server_sock);
return 0;
}
int client_sock = accept(server_sock, (struct sockaddr *)&client_addr, &client_len);
if (client_sock < 0)
    continue;

pthread_mutex_lock(&mutex);
if (client_count < MAX_CLIENT)
{
    client_socks[client_count++] = client_sock;
}
pthread_mutex_unlock(&mutex);

int *pclient = malloc(sizeof(int));
*pclient = client_sock;

pthread_t tid;
pthread_create(&tid, NULL, handle_client, pclient);
pthread_detach(tid);
}
pthread_mutex_destroy(&mutex);
close(server_sock);
return 0;
}