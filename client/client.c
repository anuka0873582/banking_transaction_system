#include "banking.h"

int main(int argc, char *argv[])
{
    const char *server_ip =
        argc > 1 ? argv[1] : "127.0.0.1";

    int sock = socket(AF_INET, SOCK_STREAM, 0);

    if (sock < 0)
    {
        perror("socket");
        return 1;
    }

    struct sockaddr_in server_addr = {0};

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);

    if (inet_pton(AF_INET, server_ip,
                  &server_addr.sin_addr) <= 0)
    {
        printf("Invalid server IP\n");
        close(sock);
        return 1;
    }

    if (connect(sock, (struct sockaddr *)&server_addr,
                sizeof(server_addr)) < 0)
    {
        perror("Connection failed");
        close(sock);
        return 1;
    }

    printf("\n===== BANKING CLIENT =====\n");

    char request[BUFFER_SIZE];
    char response[BUFFER_SIZE];

    while (1)
    {
        printf("\nCommands:\n");
        printf("CREATE name\n");
        printf("DEPOSIT id amount_paise\n");
        printf("WITHDRAW id amount_paise\n");
        printf("TRANSFER from to amount_paise\n");
        printf("BALANCE id\n");
        printf("EXIT\n");

        printf("\nBanking> ");

        if (fgets(request, sizeof(request), stdin) == NULL)
            break;

        size_t len = strlen(request);

        if (len == 0)
            continue;

        if (request[len - 1] != '\n')
        {
            int ch;

            while ((ch = getchar()) != '\n' && ch != EOF)
            {
            }

            printf("Request too long\n");
            continue;
        }

        if (send(sock, request, len, 0) < 0)
            break;

        if (strcmp(request, "EXIT\n") == 0)
            break;

        size_t received = 0;

        while (received < sizeof(response) - 1)
        {
            ssize_t n = recv(sock,
                             response + received,
                             1, 0);

            if (n <= 0)
            {
                printf("Server disconnected\n");
                close(sock);
                return 0;
            }

            if (response[received++] == '\n')
                break;
        }

        response[received] = '\0';

        printf("\nSERVER: %s", response);
    }

    close(sock);

    return 0;
}