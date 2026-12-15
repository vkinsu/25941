#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/select.h>

#define SOCKET_PATH "/tmp/upper_socket2"
#define MAX_CLIENTS 10
#define BUFFER_SIZE 1024

int main()
{
    int server_fd;
    int clients[MAX_CLIENTS];          
    int max_fd;    
    struct sockaddr_un addr;
    fd_set read_fds;
    char buffer[BUFFER_SIZE];
    ssize_t bytes_read;
    for (int i = 0; i < MAX_CLIENTS; i++) clients[i] = -1;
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
    if (listen(server_fd, 5) == -1) {
        perror("listen");
        close(server_fd);
        exit(1);
    }
    printf("Сервер слушает %s \n", SOCKET_PATH);
    printf("Для остановки нажмите Ctrl+C.\n");
    fflush(stdout);                         
    max_fd = server_fd;
    while (1) 
    {
        FD_ZERO(&read_fds);
        FD_SET(server_fd, &read_fds);
        for (int i = 0; i < MAX_CLIENTS; i++) 
        {
            if (clients[i] != -1) FD_SET(clients[i], &read_fds);
        }
        if (select(max_fd + 1, &read_fds, NULL, NULL, NULL) == -1) 
        {
            perror("select");
            break;
        }
        if (FD_ISSET(server_fd, &read_fds)) 
        {
            int client_fd = accept(server_fd, NULL, NULL);
            if (client_fd == -1) perror("accept");
            else 
            {
                int slot_found = 0;         
                for (int i = 0; i < MAX_CLIENTS; i++) 
                {
                    if (clients[i] == -1) 
                    {
                        clients[i] = client_fd;
                        if (client_fd > max_fd) max_fd = client_fd;
                        slot_found = 1;     
                        printf("Новый клиент подключён (fd=%d)\n", client_fd); 
                        fflush(stdout);      
                        break;
                    }
                }
                if (!slot_found)           
                {
                    printf("Слишком много клиентов, отклоняем fd=%d\n", client_fd);
                    fflush(stdout);         
                    close(client_fd);
                }
            }
        }
        for (int i = 0; i < MAX_CLIENTS; i++) 
        {
            if (clients[i] == -1) continue;
            if (!FD_ISSET(clients[i], &read_fds)) continue;
            bytes_read = read(clients[i], buffer, sizeof(buffer));
            if (bytes_read > 0) 
            {
                for (ssize_t j = 0; j < bytes_read; j++)
                    buffer[j] = toupper((unsigned char)buffer[j]);
                printf("Текст от клиента fd=%d: ", clients[i]);
                fwrite(buffer, 1, bytes_read, stdout);
                fflush(stdout);   
            } 
            else if (bytes_read == 0) 
            {
                printf("Клиент fd=%d отключился\n", clients[i]);
                fflush(stdout);              
                close(clients[i]);
                clients[i] = -1;
            } 
            else {
                perror("read");
                close(clients[i]);
                clients[i] = -1;
            }
        }
        max_fd = server_fd;
        for (int i = 0; i < MAX_CLIENTS; i++) 
        {
            if (clients[i] > max_fd) max_fd = clients[i];
        }
    }
    printf("\nЗавершение работы.\n");
    for (int i = 0; i < MAX_CLIENTS; i++) 
    {
        if (clients[i] != -1) close(clients[i]);
    }
    close(server_fd);
    unlink(SOCKET_PATH);
    return 0;
}