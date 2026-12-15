#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <errno.h>
#include <sys/stat.h>
#include <pwd.h>
#include <grp.h>
#include <time.h>
#include <string.h>

static void print_name(FILE *stream,const char *name){
    for (const unsigned char *p=(const unsigned char *)name;*p;p++){
        if (*p<0x20||*p==0x7f){
            fprintf(stream,"\\x%02X",(unsigned int)*p);
        } else {
            fputc(*p,stream);
        }
    }
}

int main(int argc, char **argv) {
    if (argc<2){
        fputs("usage: task18 PATH [PATH ...]\n",stderr);
        return 1;
    }
    int status = 0;
    for (int i = 1; i < argc; i++) {
        struct stat st;
        if (lstat(argv[i], &st) < 0) {
            int error=errno;
            print_name(stderr,argv[i]);
            fprintf(stderr,": %s\n",strerror(error));
            status = 1;
            continue;
        }
        char perm[11] = "----------";
        perm[0] = S_ISDIR(st.st_mode) ? 'd' : S_ISREG(st.st_mode) ? '-' : '?';
        for (int j = 0; j < 9; j++) {
            if (st.st_mode & (0400 >> j)) {
                perm[j + 1] = "rwx"[j % 3];
            }
        }
        struct passwd *owner = getpwuid(st.st_uid);
        struct group *group = getgrgid(st.st_gid);
        char uid[32], gid[32], date[32] = "?", size[32] = "";
        snprintf(uid, sizeof uid, "%lu", (unsigned long)st.st_uid);
        snprintf(gid, sizeof gid, "%lu",
                 (unsigned long)st.st_gid);
        struct tm *tm = localtime(&st.st_mtime);
        if (tm) {
            strftime(date, sizeof date, "%Y-%m-%d %H:%M", tm);
        }
        if (S_ISREG(st.st_mode)) {
            snprintf(size, sizeof size, "%lld",
                     (long long)st.st_size);
        }
        char *name = argv[i] + strlen(argv[i]);
        while (name > argv[i] + 1 && name[-1] == '/') {
            *--name = 0;
        }
        name = strrchr(argv[i], '/');
        printf("%s %4lu %-12s %-12s %10s %-16s ", perm, (unsigned long)st.st_nlink,
               owner ? owner->pw_name : uid, group ? group->gr_name : gid, size, date);
        print_name(stdout,name&&name[1]?name+1:argv[i]);
        putchar('\n');
    }
    return fflush(stdout)==EOF||ferror(stdout)?1:status;
}
