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
#include <fcntl.h>
#include <sys/ioctl.h>
#ifdef __sun
#include <sys/filio.h>
#endif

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

static int notify(int fd){
    if(fcntl(fd,F_SETOWN,getpid())<0){
        return -1;
    }
#if defined(O_ASYNC)&&!defined(__sun)
    return fcntl(fd,F_SETFL,O_NONBLOCK|O_ASYNC);
#else
    int enabled=1;
    if(fcntl(fd,F_SETFL,O_NONBLOCK)<0){
        return -1;
    }
    return ioctl(fd,FIOASYNC,&enabled);
#endif
}

int main(int argc,char **argv){
    struct sockaddr_un addr={.sun_family=AF_UNIX};
    if(argc!=2||!argv[1][0]||strlen(argv[1])>=sizeof addr.sun_path){
        fputs("usage: 32s SOCKET\n",stderr);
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
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set,SIGIO);
    if(sigprocmask(SIG_BLOCK,&set,NULL)<0||notify(fd)<0){
        perror("SIGIO");
        failed=1;
    }
    int clients[64],count=0;
    while(!failed){
        int ready=0;
        for(int i=count-1;i>=0;i--){
            int result=print_data(clients[i],0);
            if(result==-2){
                perror("stdout");
                failed=1;
                break;
            }
            ready|=result==1;
            if(result<=0){
                close(clients[i]);
                clients[i]=clients[--count];
            }
        }
        while(!failed&&count<64){
            int client=accept(fd,NULL,NULL);
            if(client<0){
                if(errno==EINTR){
                    continue;
                }
                break;
            }
            if(notify(client)<0){
                perror("SIGIO client");
                close(client);
            } else {
                clients[count++]=client;
                ready=1;
            }
        }
        if(failed||ready){
            continue;
        }
        if(sigwaitinfo(&set,NULL)<0&&errno!=EINTR){
            perror("sigwaitinfo");
            failed=1;
        }
    }
    for(int i=0;i<count;i++){
        close(clients[i]);
    }
    close(fd);
    unlink(addr.sun_path);
    return failed;
}
