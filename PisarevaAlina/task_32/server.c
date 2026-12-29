#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>
#include <signal.h>
#include <fcntl.h>
#include <stropts.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>

#define SOCKET_PATH "/tmp/upper_socket_a_pisareva1_25941"
#define BUFFER_SIZE 1024
#define MAX_CLIENTS FD_SETSIZE

static int listen_fd = -1;
static int clients[MAX_CLIENTS];

static void close_client(int fd) {
    int i;
    for (i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i] == fd) {
            clients[i] = -1;
            ioctl(fd, I_SETSIG, 0);
            close(fd);
            return;
        }
    }
}

static int handle_client(int fd) {
    char buffer[BUFFER_SIZE];
    ssize_t n;
    int j;

    for (;;) {
        n = read(fd, buffer, sizeof(buffer) - 1);
        if (n > 0) {
            buffer[n] = '\0';
            for (j = 0; j < n; j++) {
                buffer[j] = toupper((unsigned char)buffer[j]);
            }
            printf("%s", buffer);
            fflush(stdout);
        } else if (n == 0) {
            printf("\n--- Клиент (fd=%d) отключён ---\n", fd);
            fflush(stdout);
            close_client(fd);
            return 0;
        } else {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                return 1;
            }
            if (errno == EBADF) {
                return 0;
            }
            perror("read");
            close_client(fd);
            return 0;
        }
    }
}

static void sigpoll_handler(int signo, siginfo_t *info, void *context) {
    sigset_t mask, oldmask;
    int i;

    (void)signo;
    (void)info;
    (void)context;

    sigemptyset(&mask);
    sigaddset(&mask, SIGPOLL);
    sigprocmask(SIG_BLOCK, &mask, &oldmask);

    for (;;) {
        int client_fd = accept(listen_fd, NULL, NULL);
        if (client_fd < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                break;
            }
            if (errno == EINTR) {
                continue;
            }
            perror("accept");
            break;
        }
        printf("--- Новый клиент подключён (fd=%d) ---\n", client_fd);
        fflush(stdout);
        fcntl(client_fd, F_SETFL, fcntl(client_fd, F_GETFL) | O_NONBLOCK);

        int placed = 0;
        for (i = 0; i < MAX_CLIENTS; i++) {
            if (clients[i] == -1) {
                clients[i] = client_fd;
                placed = 1;
                break;
            }
        }
        if (!placed) {
            fprintf(stderr, "Слишком много клиентов\n");
            close(client_fd);
            continue;
        }

        if (!handle_client(client_fd)) {
            continue;
        }

        if (ioctl(client_fd, I_SETSIG, S_INPUT | S_RDNORM) < 0) {
            if (errno != EPIPE) {
                perror("ioctl client");
            }
            close_client(client_fd);
        }
    }

    for (i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i] != -1) {
            handle_client(clients[i]);
        }
    }

    sigprocmask(SIG_SETMASK, &oldmask, NULL);
}

int main(void) {
    struct sockaddr_un server_addr;
    struct sigaction sa;
    int i;

    for (i = 0; i < MAX_CLIENTS; i++) {
        clients[i] = -1;
    }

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

    fcntl(listen_fd, F_SETFL, fcntl(listen_fd, F_GETFL) | O_NONBLOCK);

    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = sigpoll_handler;
    sa.sa_flags = SA_SIGINFO | SA_RESTART;
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGPOLL, &sa, NULL) < 0) {
        perror("sigaction");
        exit(EXIT_FAILURE);
    }

    if (ioctl(listen_fd, I_SETSIG, S_INPUT | S_RDNORM) < 0) {
        perror("ioctl listen");
        exit(EXIT_FAILURE);
    }

    printf("Сервер запущен. Ожидание клиентов...\n");
    fflush(stdout);

    for (;;) {
        pause();
    }

    close(listen_fd);
    unlink(SOCKET_PATH);
    return 0;
}
