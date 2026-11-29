#include "banking.h"

static int send_all(int fd, const char *data, size_t len)
{
    size_t sent = 0;

    while (sent < len)
    {
        ssize_t n = send(fd, data + sent, len - sent, 0);

        if (n <= 0)
            return -1;

        sent += n;
    }

    return 0;
}

static int receive_line(int fd, char *buffer, size_t size)
{
    size_t i = 0;

    while (i < size - 1)
    {
        char c;

        ssize_t n = recv(fd, &c, 1, 0);

        if (n <= 0)
            return -1;

        if (c == '\n')
            break;

        if (c != '\r')
            buffer[i++] = c;
    }

    buffer[i] = '\0';

    return 0;
}

void *client_handler(void *arg)
{
    int client_fd = *(int *)arg;

    free(arg);

    char request[BUFFER_SIZE];
    char response[BUFFER_SIZE];

    printf("[SERVER] Client connected\n");

    while (receive_line(client_fd, request,
                        sizeof(request)) == 0)
    {
        if (strcmp(request, "EXIT") == 0)
            break;

        process_command(request, response, sizeof(response));

        strcat(response, "\n");

        if (send_all(client_fd, response, strlen(response)) != 0)
            break;
    }

    close(client_fd);

    printf("[SERVER] Client disconnected\n");

    return NULL;
}

int main(void)
{
    if (init_database() != 0)
        return EXIT_FAILURE;

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (server_fd < 0)
    {
        perror("socket");
        close_database();
        return EXIT_FAILURE;
    }

    int opt = 1;

    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR,
               &opt, sizeof(opt));

    struct sockaddr_in server_addr = {0};

    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);

    if (bind(server_fd,
             (struct sockaddr *)&server_addr,
             sizeof(server_addr)) < 0)
    {
        perror("bind");
        close(server_fd);
        close_database();
        return EXIT_FAILURE;
    }

    if (listen(server_fd, 20) < 0)
    {
        perror("listen");
        close(server_fd);
        close_database();
        return EXIT_FAILURE;
    }

    printf("\n================================\n");
    printf("     BANKING SERVER STARTED\n");
    printf("     PORT: %d\n", PORT);
    printf("================================\n");

    while (1)
    {
        struct sockaddr_in client_addr;

        socklen_t client_len = sizeof(client_addr);

        int client_fd = accept(
            server_fd,
            (struct sockaddr *)&client_addr,
            &client_len
        );

        if (client_fd < 0)
        {
            perror("accept");
            continue;
        }

        int *fd = malloc(sizeof(int));

        if (fd == NULL)
        {
            close(client_fd);
            continue;
        }

        *fd = client_fd;

        pthread_t thread;

        if (pthread_create(&thread, NULL,
                           client_handler, fd) != 0)
        {
            free(fd);
            close(client_fd);
            continue;
        }

        pthread_detach(thread);
    }

    close(server_fd);
    close_database();

    return 0;
}
