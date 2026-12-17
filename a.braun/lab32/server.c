#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>
#include <errno.h>
#include <signal.h>
#include <fcntl.h>
#include <aio.h>
#include <sys/socket.h>
#include <sys/un.h>

#define SOCKET_PATH "/tmp/upper_socket3"
#define MAX_CLIENTS 10
#define BUFFER_SIZE 1024

struct client {
    int fd;
    int active;
    struct aiocb cb;                  
    char buffer[BUFFER_SIZE];         
};

static struct client clients[MAX_CLIENTS];
static int server_fd;
static volatile sig_atomic_t stop = 0;

static void aio_handler(int sig)
{
    (void)sig;
    for (int i = 0; i < MAX_CLIENTS; i++) 
    {
        if (!clients[i].active) continue;
        int err = aio_error(&clients[i].cb);
        if (err == EINPROGRESS) continue;                  
        ssize_t n = aio_return(&clients[i].cb);  
        if (err != 0) 
        {
            printf("AIO на fd=%d: %s\n", clients[i].fd, strerror(err));
            fflush(stdout);
            close(clients[i].fd);
            clients[i].active = 0;
            continue;
        }
        if (n == 0) 
        {
            printf("Клиент fd=%d отключился\n", clients[i].fd);
            fflush(stdout);
            close(clients[i].fd);
            clients[i].active = 0;
        }
        else 
        {
            for (ssize_t j = 0; j < n; j++)
                clients[i].buffer[j] = toupper((unsigned char)clients[i].buffer[j]);
            printf("Текст от клиента fd=%d: ", clients[i].fd);
            fwrite(clients[i].buffer, 1, n, stdout);
            fflush(stdout);
            memset(&clients[i].cb, 0, sizeof(clients[i].cb));
            clients[i].cb.aio_fildes = clients[i].fd;
            clients[i].cb.aio_buf = clients[i].buffer;
            clients[i].cb.aio_nbytes = BUFFER_SIZE;
            clients[i].cb.aio_sigevent.sigev_notify = SIGEV_SIGNAL;
            clients[i].cb.aio_sigevent.sigev_signo = SIGIO;
            if (aio_read(&clients[i].cb) == -1) {
                perror("aio_read");
                close(clients[i].fd);
                clients[i].active = 0;
            }
        }
    }
}

static void on_signal(int sig)
{
    (void)sig;
    stop = 1;
}

int main()
{
    struct sockaddr_un addr;
    struct sigaction sa;
    for (int i = 0; i < MAX_CLIENTS; i++)
        clients[i].active = 0;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = aio_handler;
    sa.sa_flags = SA_RESTART;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGIO, &sa, NULL);
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = on_signal;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server_fd == -1) { 
        perror("socket"); 
        exit(1); 
    }
    unlink(SOCKET_PATH);
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);
    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("bind"); 
        close(server_fd); 
        exit(1);
    }
    if (listen(server_fd, 5) == -1) 
    {
        perror("listen"); 
        close(server_fd); 
        exit(1);
    }
    fcntl(server_fd, F_SETFL, O_NONBLOCK);
    printf("Слушаю %s\n", SOCKET_PATH);
    printf("Для остановки нажмите Ctrl+C.\n");
    fflush(stdout);
    while (!stop) 
    {
        int client_fd = accept(server_fd, NULL, NULL);
        if (client_fd == -1) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                usleep(10000);   
                continue;
            }
            perror("accept");
            break;
        }
        int slot = -1;
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (!clients[i].active) { slot = i; break; }
        }
        if (slot == -1) {
            printf("Слишком много клиентов, отклоняю fd=%d\n",
                   client_fd);
            fflush(stdout);
            close(client_fd);
            continue;
        }
        clients[slot].fd = client_fd;
        clients[slot].active = 1;
        memset(&clients[slot].cb, 0, sizeof(clients[slot].cb));
        clients[slot].cb.aio_fildes = client_fd;
        clients[slot].cb.aio_buf = clients[slot].buffer;
        clients[slot].cb.aio_nbytes = BUFFER_SIZE;
        clients[slot].cb.aio_sigevent.sigev_notify = SIGEV_SIGNAL;
        clients[slot].cb.aio_sigevent.sigev_signo = SIGIO;
        if (aio_read(&clients[slot].cb) == -1) {
            perror("aio_read");
            close(client_fd);
            clients[slot].active = 0;
            continue;
        }
        printf("Новый клиент fd=%d (слот %d), aio_read запущен\n", client_fd, slot);
        fflush(stdout);
    }
    printf("\nОстановка. Закрываю всех.\n");
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].active) {
            aio_cancel(clients[i].fd, &clients[i].cb);
            close(clients[i].fd);
        }
    }
    close(server_fd);
    unlink(SOCKET_PATH);
    printf("Выход.\n");
    return 0;
}