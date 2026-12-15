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
        fputs("usage: task30-1 SOCKET\n",stderr);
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
    int peer=accept(fd,NULL,NULL);
    if(peer<0){
        perror("accept");
        bad=1;
    }
    else {
        int result;
        while((result=show(peer,0)) > 0){
        }
        if(result<0){
            perror(result==-2 ? "stdout" : "recv");
            bad=1;
        }
        close(peer);
    }
    close(fd);
    unlink(addr.sun_path);
    return bad;
}
