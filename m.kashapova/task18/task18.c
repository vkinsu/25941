
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <pwd.h>
#include <grp.h>
#include <time.h>
#include <string.h>

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("не указано имя файла\n");
        return 1;
    }

    for (int i = 1; i < argc; i++) {
        struct stat st;

        if (lstat(argv[i], &st) == -1) {
            perror(argv[i]);
            continue;
        }

        char mode[11];

        mode[0] = S_ISDIR(st.st_mode) ? 'd' :
                  S_ISREG(st.st_mode) ? '-' : '?';

        char flags[] = "rwxrwxrwx";

        for (int j = 0; j < 9; j++) {
            mode[j + 1] = (st.st_mode & (0400 >> j))
                          ? flags[j] : '-';
        }
        mode[10] = '\0';

        struct passwd *pw = getpwuid(st.st_uid);
        struct group *gr = getgrgid(st.st_gid);

        char date[32];
        struct tm *tm = localtime(&st.st_mtime);
        strftime(date, sizeof(date), "%Y-%m-%d %H:%M", tm);

        char size[32] = "";
        if (S_ISREG(st.st_mode))
            snprintf(size, sizeof(size), "%lld",
                     (long long)st.st_size);

        char *name = strrchr(argv[i], '/');
        name = name ? name + 1 : argv[i];

        printf("%-10s %3lu %-12s %-12s %10s %-16s %s\n",
               mode,
               (unsigned long)st.st_nlink,
               pw ? pw->pw_name : "?",
               gr ? gr->gr_name : "?",
               size,
               date,
               name);
    }

    return 0;
}

