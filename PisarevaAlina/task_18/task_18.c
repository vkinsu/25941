#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <pwd.h>
#include <grp.h>
#include <time.h>
#include <unistd.h>
#include <libgen.h>

void format_perms(mode_t mode, char *buf) {
    buf[0] = (mode & S_IRUSR) ? 'r' : '-';
    buf[1] = (mode & S_IWUSR) ? 'w' : '-';
    buf[2] = (mode & S_IXUSR) ? 'x' : '-';
    buf[3] = (mode & S_IRGRP) ? 'r' : '-';
    buf[4] = (mode & S_IWGRP) ? 'w' : '-';
    buf[5] = (mode & S_IXGRP) ? 'x' : '-';
    buf[6] = (mode & S_IROTH) ? 'r' : '-';
    buf[7] = (mode & S_IWOTH) ? 'w' : '-';
    buf[8] = (mode & S_IXOTH) ? 'x' : '-';
    buf[9] = '\0';
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s file...\n", argv[0]);
        return 1;
    }

    for (int i = 1; i < argc; i++) {
        struct stat st;
        if (lstat(argv[i], &st) == -1) {
            perror(argv[i]);
            continue;
        }

        char type_char;
        if (S_ISDIR(st.st_mode)) {
            type_char = 'd';
        } else if (S_ISREG(st.st_mode)) {
            type_char = '-';
        } else {
            type_char = '?';
        }

        char perms[10];
        format_perms(st.st_mode, perms);

        struct passwd *pw = getpwuid(st.st_uid);
        struct group  *gr = getgrgid(st.st_gid);
        const char *user_name = pw ? pw->pw_name : "UNKNOWN";
        const char *group_name = gr ? gr->gr_name : "UNKNOWN";

        char size_str[32];
        if (S_ISREG(st.st_mode)) {
            snprintf(size_str, sizeof(size_str), "%lld", (long long)st.st_size);
        } else {
            size_str[0] = '\0';
        }

        char time_buf[64];
        struct tm *tm_info = localtime(&st.st_mtime);
        strftime(time_buf, sizeof(time_buf), "%b %e %H:%M", tm_info);

        char *path_copy = strdup(argv[i]);
        char *base_name = basename(path_copy);

        printf("%c%s %3lu %-8s %-8s %8s %s %s\n",
               type_char,
               perms,
               (unsigned long)st.st_nlink,
               user_name,
               group_name,
               size_str,
               time_buf,
               base_name);

        free(path_copy);
    }

    return 0;
}
