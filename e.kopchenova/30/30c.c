#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <errno.h>
#include <signal.h>

int main(int argc,char **argv){
    struct sockaddr_un addr={.sun_family=AF_UNIX};
    if(argc!=2||!argv[1][0]||strlen(argv[1])>=sizeof addr.sun_path){
        fputs("usage: 30c SOCKET\n",stderr);
        return 1;
    }
    if(signal(SIGPIPE,SIG_IGN)==SIG_ERR){
        perror("signal");
        return 1;
    }
    strcpy(addr.sun_path,argv[1]);
    int sock=socket(AF_UNIX,SOCK_STREAM,0);
    if(sock<0){
        perror("socket");
        return 1;
    }
    if(connect(sock,(struct sockaddr *)&addr,sizeof addr)<0){
        perror("connect");
        close(sock);
        return 1;
    }
    unsigned char buf[4096];
    ssize_t got;
    int failed=0;
    while(!failed){
        got=read(STDIN_FILENO,buf,sizeof buf);
        if(got<0&&errno==EINTR){
            continue;
        }
        if(got<=0){
            if(got<0){
                perror("read");
            }
            break;
        }
        for(ssize_t i=0;i<got;){
            ssize_t sent=send(sock,buf+i,got-i,0);
            if(sent<0&&errno==EINTR){
                continue;
            }
            if(sent<=0){
                perror("send");
                failed=1;
                break;
            }
            i+=sent;
        }
    }
    close(sock);
    return failed||got<0;
}
