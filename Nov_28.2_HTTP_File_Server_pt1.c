#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <string.h>

// Server configuration macros
#define SERVER_PORT 9999   // Port number for the server to listen on
#define MAX_CLIENT 10      // Maximum number of concurrent clients
#define BUFFER_SIZE 4096   // Size of buffer for command and file I/O
#define FILENAME "tmp.txt" // Temporary file to store command output

int client_socks[MAX_CLIENT]; // Array to keep track of connected client sockets
int client_count = 0;         // Number of currently connected clients

pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER; // Mutex to protect shared resources

// Thread function to handle communication with a single client
void *handle_client(void *arg)
{
    int client_sock = *(int *)arg; // Extract socket file descriptor from argument
    free(arg);                     // Free dynamically allocated memory for socket fd
    char buffer[BUFFER_SIZE];
    char command[BUFFER_SIZE + 20]; // Buffer to build shell command
    char file_buffer[BUFFER_SIZE];  // Buffer for reading command output from file

    while (1)
    {
        // Clear buffer and receive command from client
        memset(buffer, 0, sizeof(buffer));
        ssize_t n = recv(client_sock, buffer, sizeof(buffer) - 1, 0);
        if (n <= 0)
        {
            // Client disconnected or error occurred
            printf("Client disconnected.");
            break;
        }
        buffer[n] = '\0'; // Null-terminate received string

        // Remove possible newline/carriage return from input (for telnet compatibility)
        buffer[strcspn(buffer, "\n")] = 0;
        buffer[strcspn(buffer, "\r")] = 0;

        // Ignore empty input
        if (strlen(buffer) == 0)
            continue;

        // Critical section: Only one thread should execute external command at a time
        pthread_mutex_lock(&mutex);

        // Redirect command output to a temporary file
        snprintf(command, sizeof(command), "%s > %s", buffer, FILENAME);

        // Execute the shell command
        int ret = system(command);

        if (ret != 0)
        {
            // Inform client if command failed
            char *error_msg = "Command failed to execute.\n";
            send(client_sock, error_msg, strlen(error_msg), 0);
        }
        else
        {
            // Open the output file and send its contents to the client
            FILE *fp = fopen(FILENAME, "r");
            if (fp != NULL)
            {
                while (1)
                {
                    // Read block of output from file
                    size_t bytes_read = fread(file_buffer, 1, sizeof(file_buffer), fp);
                    if (bytes_read > 0)
                    {
                        // Send output chunk to client
                        send(client_sock, file_buffer, bytes_read, 0);
                    }
                    // If less bytes read than buffer size, we reached EOF
                    if (bytes_read < sizeof(file_buffer))
                    {
                        break;
                    }
                }
                fclose(fp);
                // Send end-of-output marker so client knows output is complete
                char *end_msg = "\n--- End of Output ---\n";
                send(client_sock, end_msg, strlen(end_msg), 0);
            }
            else
            {
                // Error opening output file
                char *msg = "Error reading output file.\n";
                send(client_sock, msg, strlen(msg), 0);
            }
        }
        // Unlock the mutex after finished with temp file/command
        pthread_mutex_unlock(&mutex);
    }

    // Remove this client from the list and decrease count
    pthread_mutex_lock(&mutex);
    for (int i = 0; i < client_count; i++)
    {
        if (client_socks[i] == client_sock)
        {
            client_socks[i] = client_socks[client_count - 1]; // Replace with last
            client_count--;                                   // Decrement count
            break;
        }
    }
    pthread_mutex_unlock(&mutex);

    close(client_sock); // Close connection
    return NULL;
}

int main()
{
    // Create server socket (IPv4, TCP)
    int server_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (server_sock < 0)
    {
        perror("socket");
        exit(1);
    }

    // Initialize server address struct
    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(SERVER_PORT);
    server_addr.sin_addr.s_addr = INADDR_ANY;

    // Bind server socket to address and port
    if (bind(server_sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
    {
        perror("bind");
        exit(1);
    }

    // Start listening for connections (backlog = 5)
    if (listen(server_sock, 5) < 0)
    {
        perror("listen");
        exit(1);
    }

    printf("Server listening on port %d\n", SERVER_PORT);

    // Main server loop: accept and handle new clients
    while (1)
    {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);

        // Accept incoming client connection
        int client_sock = accept(server_sock, (struct sockaddr *)&client_addr, &client_len);
        if (client_sock < 0)
            continue;

        // Add new client to the list if there is room
        pthread_mutex_lock(&mutex);
        if (client_count < MAX_CLIENT)
        {
            client_socks[client_count++] = client_sock;
        }
        pthread_mutex_unlock(&mutex);

        // Allocate memory to pass socket fd to thread safely
        int *pclient = malloc(sizeof(int));
        *pclient = client_sock;

        // Start a new thread for this client
        pthread_t tid;
        pthread_create(&tid, NULL, handle_client, pclient);
        pthread_detach(tid); // Detach so resources are reclaimed on thread exit
    }

    // Cleanup (will only execute if server loop exits)
    pthread_mutex_destroy(&mutex);
    close(server_sock);
    return 0;
}
