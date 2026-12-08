#define _POSIX_C_SOURCE 200809L 
#include <stdio.h> 
#include <stdlib.h> 
#include <string.h> 
#include <fcntl.h> 
#include <errno.h> 
#include <sys/wait.h> 
#include <unistd.h>

struct command{
    char *cmdargs[128];
};

static void redirect(char *file, int to, int flags){ 
    if (!file){
        return; 
    }
    int fd=open(file, flags, 0666);
    if (fd < 0 || dup2(fd, to) < 0){
        perror(file);
        _exit(126);
    }
    if (fd != to){
        close(fd);
    }
}

int main(void){
    char *line=NULL;
    size_t cap=0;
    if (isatty(STDIN_FILENO)){
        puts("  exit        выйти из оболочки\n"
             "  ls          показать файлы\n"
             "  pwd         показать текущий каталог\n"
             "  echo        вывести текст\n"
             "  cat         вывести содержимое файла или входной поток\n"
             "  tr          заменить символы во входном потоке\n"
             "  < файл      читать ввод из файла\n"
             "  > файл      записать вывод в файл с заменой содержимого\n"
             "  >> файл     дописать вывод в конец файла\n"
             "  |           передать вывод одной команды на вход другой\n"
             "  ;           выполнить команды по очереди\n"
             "  &           запустить команду в фоне");
    }
    for (;;){
        while (waitpid(-1, NULL, WNOHANG) > 0){
        }
        if (isatty(0)){
            fputs("shell> ", stdout);
            fflush(stdout);
        }
        if (getline(&line, &cap, stdin) < 0){
            break;
        }
        char *segment=line;
        while (segment){
            char *part=segment;
            segment=strchr(part, ';');
            if (segment){
                *segment++=0;
            }
            char words[8192];
            size_t k=0;
            int bad=0;
            for (char *p=part; *p; p++){
                if (k+4 >= sizeof words){
                    bad=1;
                    break;
                }
                if (strchr("<>|&;", *p)){
                    words[k++]=' ';
                    words[k++]=*p;
                    if (*p == '>' && p[1] == '>'){
                        words[k++]=*++p;
                    }
                    words[k++]=' ';
                } else{
                    words[k++]=*p;
                }
            }
            words[k]=0;
            struct command cmds[32]={0};
            char *in=NULL, *out=NULL, *save;
            int count=1, j=0, bg=0, append=0;
            for (char *t=strtok_r(words, " \r\t\n", &save); t && !bad;
                 t=strtok_r(NULL, " \r\t\n", &save)){
                if (t[0] == '&' || t[0] == ';'){
                    bg=t[0] == '&';
                    bad=!j || strtok_r(NULL, " \r\t\n", &save) != NULL;
                    break;
                }
                if (t[0] == '|'){
                    if (!j || out || count == 32){
                        bad=1;
                        break;
                    }
                    count++;
                    j=0;
                } else if (t[0] == '<' || t[0] == '>'){
                    char *file=strtok_r(NULL, " \r\t\n", &save);
                    if (!file || strchr("<>|&;", file[0])){
                        bad=1;
                        break;
                    }
                    if (t[0] == '<'){
                        if (count > 1 || in){
                            bad=1;
                        }
                        in=file;
                    }
                    else{
                        if (out){
                            bad=1;
                        }
                        out=file;
                        append=t[1] == '>';
                    }
                } else if (j == 127){
                    bad=1;
                } else{
                    cmds[count - 1].cmdargs[j++]=t;
                }
            }
            if (bad || (!j && (count > 1 || in || out))){
                fputs("syntax error\n", stderr);
                continue;
            }
            if (!j){
                continue;
            }
            char **args=cmds[0].cmdargs;
            if (count == 1 && !in && !out && !bg && !strcmp(args[0], "exit")){
                goto finish;
            }
            pid_t children[32];
            int started=0, previous=-1;
            for (int i=0; i < count; i++){
                int next[2]={-1,-1};
                if (i < count - 1 && pipe(next) < 0){
                    perror("pipe");
                    break;
                }
                pid_t pid=fork();
                if (pid == 0){
                    if (previous != -1){
                        if (dup2(previous, STDIN_FILENO) < 0){
                            perror("dup2");
                            _exit(126);
                        }
                        close(previous);
                    } else{
                        redirect(in ? in : (bg ? "/dev/null" : NULL), STDIN_FILENO, O_RDONLY);
                    }
                    if (next[1] != -1){
                        close(next[0]);
                        if (dup2(next[1], STDOUT_FILENO) < 0){
                            perror("dup2");
                            _exit(126);
                        }
                        close(next[1]);
                    } else{
                        redirect(out, STDOUT_FILENO,
                                 O_WRONLY | O_CREAT | (append ? O_APPEND : O_TRUNC));
                    }
                    execvp(cmds[i].cmdargs[0], cmds[i].cmdargs);
                    perror(cmds[i].cmdargs[0]);
                    _exit(127);
                }
                if (previous != -1){
                    close(previous);
                }
                if (next[1] != -1){
                    close(next[1]);
                }
                previous=next[0];
                if (pid < 0){
                    perror("fork");
                    break;
                }
                children[started++]=pid;
            }
            if (previous != -1){
                close(previous);
            }
            for (int i=0; i < started; i++){
                if (bg){
                    printf("[%ld]\n", (long)children[i]);
                } else{
                    while (waitpid(children[i], NULL, 0) < 0 && errno == EINTR){
                    }
                }
            }
        }
    }
finish:
    free(line);
    return 0;
}
