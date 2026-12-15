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
        fputs("usage: task31-2 SOCKET\n",stderr);
        return 1;
    }
    if(signal(SIGPIPE,SIG_IGN)==SIG_ERR){
        perror("signal");
        return 1;
    }
    strcpy(addr.sun_path,argv[1]);
    int fd=socket(AF_UNIX,SOCK_STREAM,0);
    if(fd<0){
        perror("socket");
        return 1;
    }
    if(connect(fd,(struct sockaddr *)&addr,sizeof addr) < 0){
        perror("connect");
        close(fd);
        return 1;
    }
    unsigned char buf[4096];
    ssize_t n;
    int bad=0;
    while(!bad){
        n=read(STDIN_FILENO,buf,sizeof buf);
        if(n<0&&errno==EINTR){
            continue;
        }
        if(n<=0){
            if(n<0){
                perror("read");
            }
            break;
        }
        for(ssize_t i=0; i<n;){
            ssize_t sent=send(fd,buf+i,n - i,0);
            if(sent<0&&errno==EINTR){
                continue;
            }
            if(sent<=0){
                perror("send");
                bad=1;
                break;
            }
            i+=sent;
        }
    }
    close(fd);
    return bad||n<0;
}
