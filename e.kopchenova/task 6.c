#define _POSIX_C_SOURCE 200809L 

#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <stdint.h>
#include <limits.h>
#include <locale.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#include <sys/stat.h>
#include <unistd.h>
#include <signal.h>
#include <sys/select.h> 
#include <errno.h> 
static volatile sig_atomic_t expired; 

static void timeout(int sig){
    (void)sig;
    expired=1;
}

static sigset_t waiting_mask;

static int setup_mask(void){
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGALRM);
    if (sigprocmask(SIG_BLOCK, &set, &waiting_mask)<0){
        return -1;
    }
    sigdelset(&waiting_mask, SIGALRM);
    return 0;
}

static ssize_t next_byte(int fd, char *ch){
    while (!expired){
        fd_set input;
        FD_ZERO(&input);
        FD_SET(fd, &input);
        int ready=pselect(fd+1, &input, NULL, NULL, NULL, &waiting_mask);
        if (ready>0){
            return read(fd, ch, 1);
        }
        if (ready<0&&errno!=EINTR){
            return -1;
        }
    }
    errno=EINTR;
    return -1;
}

static void stop_timer(void){
    sigset_t pending;
    alarm(0);
    if (sigpending(&pending)==0&&sigismember(&pending, SIGALRM)==1){
        expired=1;
    }
}


static int print_text(const char *text, size_t size){
    static unsigned char pending[MB_LEN_MAX];
    static size_t used;
    static mbstate_t state;
    for (size_t i=0;i<size||(!text&&used);i++){
        wchar_t ch=0;
        size_t result=(size_t)-1;
        if (text){
            unsigned char byte=(unsigned char)text[i];
            if (used&&(byte<0x80||byte>=0xc0)){
                if (print_text(NULL,0)<0){
                    return -1;
                }
            }
            pending[used++]=byte;
            result=mbrtowc(&ch,text+i,1,&state);
            if (result==(size_t)-2&&used<sizeof pending){
                continue;
            }
        }
        if (result==1&&(ch=='\n'||(iswprint(ch)&&
            !(ch>=0x7f&&ch<=0x9f)&&!(ch>=0x2028&&ch<=0x202e)&&
            !(ch>=0x2066&&ch<=0x2069)))){
            if (fwrite(pending,1,used,stdout)!=used){
                return -1;
            }
        } else {
            for (size_t j=0;j<used;j++){
                if (printf("\\x%02X",(unsigned int)pending[j])<0){
                    return -1;
                }
            }
        }
        used=0;
        memset(&state,0,sizeof state);
    }
    return 0;
}

struct line {
    off_t start, len;
};

int main(int argc, char **argv){
    //прповерка пути и чтение
    if (argc!=2){
        fprintf(stderr, "usage: task6 FILE\n");
        return 1;
    }
    setlocale(LC_CTYPE,"");
    int fd=open(argv[1], O_RDONLY|O_NONBLOCK);
    if (fd<0){
        perror("open");
        return 1;
    }

    struct stat st;
    if (fstat(fd, &st)<0){
        perror("fstat");
        close(fd);
        return 1;
    }
    if (!S_ISREG(st.st_mode)||(uintmax_t)st.st_size>SIZE_MAX){
        fputs("expected a regular file of supported size\n", stderr);
        close(fd);
        return 1;
    }
    struct line *table=NULL;
    size_t count=0, cap=0;
    off_t start=0, pos=0;
    int status=1;
    while (pos<=st.st_size){
        char ch;
        ssize_t n=pos<st.st_size?read(fd, &ch, 1):0;
        if (n<0){
            perror("read");
            goto done;
        }
        pos+=n;
        if ((!n||ch=='\n')&&pos>start){
            if (count==cap){
                if (cap>SIZE_MAX/2/sizeof *table){
                    fputs("line table is too large\n", stderr);
                    goto done;
                }
                cap=cap?cap*2:32;
                struct line *tmp=realloc(table, cap*sizeof *table);
                if (!tmp){
                    perror("realloc");
                    goto done;
                }
                table=tmp;
            }
            table[count++]=(struct line){start, pos-start};
            start=pos;
        }
        if (!n){
            break;
        }
    }
    struct sigaction sa={0};
    sa.sa_handler=timeout;
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGALRM, &sa, NULL)<0||setup_mask()<0){
        goto done;
    }
    for (;;){
        char input[80], *end;
        printf("line (0 exits): ");
        if (fflush(stdout)==EOF){
            goto done;
        }
        alarm(5);
        size_t used=0;
        int too_long=0;
        ssize_t got;
        char ch;
        while ((got=next_byte(0, &ch))>0&&ch!='\n'){
            if (ch&&used+1<sizeof input){
                input[used++]=ch;
            } else {
                too_long=1;
            }
        }
        input[used]=0;
        stop_timer();
        if (expired){
            putchar('\n');
            char buf[4096];
            if (lseek(fd, 0, SEEK_SET)<0){
                goto done;
            }
            ssize_t n;
            while ((n=read(fd, buf, sizeof buf))>0){
                if (print_text(buf, (size_t)n)<0){
                    goto done;
                }
            }
            if (n<0){
                goto done;
            }
            break;
        }
        if (got<0){
            goto done;
        }
        if (!got&&!used&&!too_long){
            break;
        }
        if (too_long){
            puts("invalid line");
            continue;
        }
        errno=0;
        long no=strtol(input, &end, 10);
        if (errno||end==input||*end||no<0||(unsigned long)no>count){
            puts("invalid line");
            continue;
        }
        if (!no){
            break;
        }
        struct line row=table[no-1];
        if (lseek(fd, row.start, SEEK_SET)<0){
            goto done;
        }
        while (row.len>0){
            char buf[4096];
            size_t want=
                row.len>(off_t)sizeof buf?sizeof buf:(size_t)row.len;
            ssize_t n=read(fd, buf, want);
            if (n<=0||print_text(buf, (size_t)n)<0){
                goto done;
            }
            row.len-=n;
        }
        if (print_text(NULL,0)<0){
            goto done;
        }
    }
    status=print_text(NULL,0)<0||fflush(stdout)==EOF||ferror(stdout);
done:

    free(table);
    close(fd);
    return status;
}
