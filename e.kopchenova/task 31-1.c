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

static int show(int fd,int flags){
    unsigned char buf[4096];
    ssize_t n=recv(fd,buf,sizeof buf,flags);
    if(n<=0){
        return n==0
                   ? 0
                   : (errno==EAGAIN||errno==EINTR ? 2 : -1);
    }
    for(ssize_t i=0; i<n; i++){
        unsigned char ch=buf[i];
        if(ch=='\n'||(ch>=0x20&&ch<0x7f)){
            if(putchar(toupper(ch))==EOF){
                return -2;
            }
        } else if(printf("\\x%02X",(unsigned int)ch) < 0){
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
        fputs("usage: task31-1 SOCKET\n",stderr);
        return 1;
    }
    strcpy(addr.sun_path,argv[1]);
    int fd=socket(AF_UNIX,SOCK_STREAM,0);
    if(fd<0){
        perror("socket");
        return 1;
    }
    umask(077);
    if(bind(fd,(struct sockaddr *)&addr,sizeof addr) < 0){
        perror("bind");
        close(fd);
        return 1;
    }
    if(listen(fd,64) < 0){
        perror("listen");
        close(fd);
        unlink(addr.sun_path);
        return 1;
    }
    int bad=0;
    struct pollfd peers[65]={{fd,POLLIN,0}};
    int count=1;
    while(!bad){
        int n=poll(peers,count,-1);
        if(n<0){
            if(errno==EINTR){
                continue;
            }
            perror("poll");
            bad=1;
            break;
        }
        for(int i=count - 1; i>0; i--){
            if(peers[i].revents){
                int result=show(peers[i].fd,0);
                if(result==-2){
                    perror("stdout");
                    bad=1;
                    break;
                }
                if(result<=0){
                    close(peers[i].fd);
                    peers[i]=peers[--count];
                }
            }
        }
        if(bad){
            break;
        }
        if(count<65&&(peers[0].revents&POLLIN)){
            int peer=accept(fd,NULL,NULL);
            if(peer>=0){
                peers[count++]=(struct pollfd){peer,POLLIN,0};
            }
        }
        peers[0].events=count<65 ? POLLIN : 0;
    }
    for(int i=1; i<count; i++){
        close(peers[i].fd);
    }
    close(fd);
    unlink(addr.sun_path);
    return bad;
}
