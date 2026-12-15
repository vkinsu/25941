#define _POSIX_C_SOURCE 200809L

#include <stdio.h> 
#include <stdlib.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <limits.h>
#include <locale.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#include <sys/stat.h> 
#include <unistd.h> 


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

struct line{
    off_t start, len;
};

int main(int argc, char **argv){ 
    //проверка пути и чтение 
    if (argc!=2){fprintf(stderr, "usage: task5 FILE\n");return 1;}
    setlocale(LC_CTYPE,"");
    int fd=open(argv[1], O_RDONLY|O_NONBLOCK); 
    if (fd<0){perror("open");return 1;} 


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
        if (n<0){perror("read");goto done;} //ошибка индексации

        pos+=n; 
        if ((!n||ch=='\n')&&pos>start){ 
            if (count==cap){ 
                if (cap>SIZE_MAX/2/sizeof *table){
                    fputs("line table is too large\n", stderr);
                    goto done;
                }
                cap=cap?cap*2:32; 
                struct line *tmp=realloc(table, cap*sizeof *table); 
                if (!tmp){ //при ошибке сохраняем старую таблицу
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

    for (;;){ 
        char input[80], *end; 
        printf("line (0 exits): ");
        if (fflush(stdout)==EOF){
            goto done;
        } 
        size_t used=0;
        int ch, invalid=0;
        while ((ch=getchar())!='\n'&&ch!=EOF){
            if (ch&&used+1<sizeof input){
                input[used++]=(char)ch;
            } else {
                invalid=1;
            }
        }
        if (ferror(stdin)){
            goto done;
        }
        if (ch==EOF&&!used&&!invalid){
            break;
        }
        if (invalid){
            puts("invalid line");
            continue;
        }
        input[used]='\0';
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
    } 
    status=print_text(NULL,0)<0||fflush(stdout)==EOF||ferror(stdout); 
done: 
    free(table); 
    close(fd); 
    return status; 
}
