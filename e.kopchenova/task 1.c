#define _DEFAULT_SOURCE 

#include <stdio.h> 
#include <stdlib.h>
#include <unistd.h>
#include <sys/resource.h>
#include <errno.h> 
#include <signal.h>
#include <limits.h>
#include <string.h>

extern char **environ;

static void print_terminal_line(FILE *stream, const char *text)
{
    for (const unsigned char *p = (const unsigned char *)text; *p; ++p) {
        if (*p < 0x20 || *p == 0x7f)
            fprintf(stream, "\\x%02X", (unsigned int)*p);
        else
            fputc(*p, stream);
    }
    fputc('\n', stream);
}

int main(int argc, char **argv){
    int n=0, c, status=0;
    size_t max=1;
    for (int i=1; i<argc; i++){
        max+=strlen(argv[i]); 
    }
    struct {
        int key;
        char *arg;
        unsigned long value;
    } options[max];
    opterr=0;
    while ((c=getopt(argc, argv, ":ispU:ucC:dvV:"))!=-1){ 
        if (c==':'){
            fprintf(stderr, "option -%c requires an argument\n", optopt);
            return 1;
        }
        if (c=='?'){
            fputs("unknown option\n", stderr);
            return 1; 
        }
        unsigned long value=0;
        if (c=='U'||c=='C'){
            char *end;
            errno=0;
            value=strtoul(optarg, &end, 10);
            if (*optarg<'0'||*optarg>'9'||*end||errno||
                (rlim_t)value!=value||
                (c=='U'&&value>(RLIM_INFINITY-1)/512)){
                fputs("invalid limit: ", stderr);
                print_terminal_line(stderr, optarg);
                return 1;
            }
        }
        if (c=='V'&&(*optarg=='='||!strchr(optarg, '='))){
            fputs("option -V requires NAME=VALUE\n", stderr);
            return 1;
        }
        options[n].key=c;
        options[n].arg=optarg;
        options[n++].value=value;
    }
    if (optind!=argc){
        fputs("unexpected argument: ", stderr);
        print_terminal_line(stderr, argv[optind]);
        return 1; 
    }

    // Let writes report EFBIG if -U limits redirected output.
    if (signal(SIGXFSZ, SIG_IGN)==SIG_ERR){
        perror("signal");
        return 1;
    }

    while (n>0){ 
        c=options[--n].key;
        char *a=options[n].arg;
        unsigned long value=options[n].value;
        struct rlimit limit; 
        errno=0;

        switch (c){
        case 'i': //выводим пользователя и группу
            printf("uid=%lu euid=%lu gid=%lu egid=%lu\n", (unsigned long)getuid(), (unsigned long)geteuid(),
                   (unsigned long)getgid(), (unsigned long)getegid());
            break;
        case 's': //создаем собственную группу
            setpgid(0, 0);
            break;
        case 'p': //выводим идентификаторы процессов
            printf("pid=%ld ppid=%ld pgid=%ld\n", (long)getpid(), (long)getppid(), (long)getpgrp());
            break; 
        case 'u':
        case 'U': //получаем предел размера файла в байтах
            if (getrlimit(RLIMIT_FSIZE, &limit)<0){
                break;
            }
            if (c=='u'){  //печатаем отсутствие ограничения
                if (limit.rlim_cur==RLIM_INFINITY){
                    puts("infinity");
                } else { //выводим число блоков
                    printf("%llu\n", (unsigned long long)(limit.rlim_cur/512));
                }
            } else {
                limit.rlim_cur=(rlim_t)value*512;
                limit.rlim_max=limit.rlim_cur;
                setrlimit(RLIMIT_FSIZE, &limit);
            }
            break;
        case 'c':
        case 'C': //обрабатываем ограничение core
            if (getrlimit(RLIMIT_CORE, &limit)==-1){
                break; 
            }
            if (c=='C'){
                limit.rlim_cur=value;
                setrlimit(RLIMIT_CORE, &limit);
            } 
            else if (limit.rlim_cur==RLIM_INFINITY){
                puts("infinity"); 
            } else {
                printf("%llu\n", (unsigned long long)limit.rlim_cur);
            }
            break;
        case 'd': { //печатаем рабочий каталог
            char dir[PATH_MAX];
            if (getcwd(dir, sizeof(dir))){
                print_terminal_line(stdout, dir);
            }
            break;
        } 
        case 'v': //печатаем все переменные
            for (char **p=environ; *p; p++){
                print_terminal_line(stdout, *p);
            }
            break; 
        case 'V': {
            char *eq=strchr(a, '=');
            *eq=0;
            setenv(a, eq+1, 1);
            *eq='=';
            break;
        }
        } 
        if (errno){
            perror("option");
            status=1;
        } 
    } 
    if (fflush(stdout)==EOF){
        perror("stdout");
        return 1;
    }
    return ferror(stdout) ? 1 : status;
} 
