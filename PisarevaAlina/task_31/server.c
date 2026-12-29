#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/select.h>
#include <errno.h>

#define SOCKET_PATH "/tmp/upper_socket_a_pisareva1_25941"
#define BUFFER_SIZE 1024

int main(void) {
    int listen_fd, client_fd, max_fd, activity, i, valread;
    fd_set readfds;
    char buffer[BUFFER_SIZE];
    struct sockaddr_un server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);
    int clients[FD_SETSIZE];
    int num_clients = 0;

    if ((listen_fd = socket(AF_UNIX, SOCK_STREAM, 0)) == -1) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sun_family = AF_UNIX;
    strncpy(server_addr.sun_path, SOCKET_PATH, sizeof(server_addr.sun_path) - 1);
    unlink(SOCKET_PATH);

    if (bind(listen_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1) {
        perror("bind");
        close(listen_fd);
        exit(EXIT_FAILURE);
    }

    if (listen(listen_fd, 5) == -1) {
        perror("listen");
        close(listen_fd);
        exit(EXIT_FAILURE);
    }

    printf("Сервер запущен. Ожидание клиентов...\n");
    fflush(stdout);

    for (i = 0; i < FD_SETSIZE; i++) {
        clients[i] = -1;
    }

    while (1) {
        FD_ZERO(&readfds);
        FD_SET(listen_fd, &readfds);
        max_fd = listen_fd;

        for (i = 0; i < num_clients; i++) {
            if (clients[i] != -1) {
                FD_SET(clients[i], &readfds);
                if (clients[i] > max_fd) {
                    max_fd = clients[i];
                }
            }
        }

        activity = select(max_fd + 1, &readfds, NULL, NULL, NULL);
        if (activity < 0 && errno != EINTR) {
            perror("select");
            break;
        }

        if (FD_ISSET(listen_fd, &readfds)) {
            if ((client_fd = accept(listen_fd, (struct sockaddr *)&client_addr, &client_len)) == -1) {
                perror("accept");
                continue;
            }
            printf("--- Новый клиент подключён (fd=%d) ---\n", client_fd);
            fflush(stdout);

            int added = 0;
            for (i = 0; i < FD_SETSIZE; i++) {
                if (clients[i] == -1) {
                    clients[i] = client_fd;
                    if (i >= num_clients) num_clients = i + 1;
                    added = 1;
                    break;
                }
            }
            if (!added) {
                fprintf(stderr, "Слишком много клиентов\n");
                close(client_fd);
            }
        }

        for (i = 0; i < num_clients; i++) {
            int fd = clients[i];
            if (fd == -1) continue;

            if (FD_ISSET(fd, &readfds)) {
                memset(buffer, 0, BUFFER_SIZE);
                valread = read(fd, buffer, BUFFER_SIZE - 1);
                if (valread <= 0) {
                    if (valread == 0) {
                        printf("\n--- Клиент (fd=%d) отключён ---\n", fd);
                        fflush(stdout);
                    } else {
                        perror("read");
                    }
                    close(fd);
                    clients[i] = -1;
                } else {
                    buffer[valread] = '\0';
                    for (int j = 0; j < valread; j++) {
                        buffer[j] = toupper((unsigned char)buffer[j]);
                    }
                    printf("%s", buffer);
                    fflush(stdout);
                }
            }
        }
    }

    close(listen_fd);
    unlink(SOCKET_PATH);
    return 0;
}
