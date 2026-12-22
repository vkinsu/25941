#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <errno.h>
#include <signal.h>
#include <ctype.h>
#include <sys/stat.h>
#include <poll.h>

static int print_data(int fd,int flags){
    unsigned char buf[4096];
    ssize_t n=recv(fd,buf,sizeof buf,flags);
    if(n<=0){
        return n==0
?0
:(errno==EAGAIN||errno==EINTR?2:-1);
    }
    for(ssize_t i=0;i<n;i++){
        unsigned char ch=buf[i];
        if(ch=='\n'||(ch>=0x20&&ch<0x7f)){
            if(putchar(toupper(ch))==EOF){
                return -2;
            }
        } else if(printf("\\x%02X",(unsigned int)ch)<0){
            return -2;
        }
    }
    if(fflush(stdout)==EOF){
        return -2;
    }
    return 1;
}

int main(int argc,char **argv){
    struct sockaddr_un addr={.sun_family=AF_UNIX};
    if(argc!=2||!argv[1][0]||strlen(argv[1])>=sizeof addr.sun_path){
        fputs("usage: 31s SOCKET\n",stderr);
        return 1;
    }
    strcpy(addr.sun_path,argv[1]);
    int fd=socket(AF_UNIX,SOCK_STREAM,0);
    if(fd<0){
        perror("socket");
        return 1;
    }
    umask(077);
    if(bind(fd,(struct sockaddr *)&addr,sizeof addr)<0){
        perror("bind");
        close(fd);
        return 1;
    }
    if(listen(fd,64)<0){
        perror("listen");
        close(fd);
        unlink(addr.sun_path);
        return 1;
    }
    int failed=0;
    struct pollfd clients[65]={{fd,POLLIN,0}};
    int count=1;
    while(!failed){
        int n=poll(clients,count,-1);
        if(n<0){
            if(errno==EINTR){
                continue;
            }
            perror("poll");
            failed=1;
            break;
        }
        for(int i=count-1;i>0;i--){
            if(clients[i].revents){
                int result=print_data(clients[i].fd,0);
                if(result==-2){
                    perror("stdout");
                    failed=1;
                    break;
                }
                if(result<=0){
                    close(clients[i].fd);
                    clients[i]=clients[--count];
                }
            }
        }
        if(failed){
            break;
        }
        if(count<65&&(clients[0].revents&POLLIN)){
            int client=accept(fd,NULL,NULL);
            if(client>=0){
                clients[count++]=(struct pollfd){client,POLLIN,0};
            }
        }
        clients[0].events=count<65?POLLIN:0;
    }
    for(int i=1;i<count;i++){
        close(clients[i].fd);
    }
    close(fd);
    unlink(addr.sun_path);
    return failed;
}
