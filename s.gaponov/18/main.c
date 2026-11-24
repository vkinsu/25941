#include <grp.h>
#include <libgen.h>
#include <pwd.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>

int print_file(char *path) {
    struct stat st;

    if (lstat(path, &st) == -1) {
        perror(path);
        return 1;
    }

    char mode[11] = "----------";

    if (S_ISDIR(st.st_mode)) {
        mode[0] = 'd';
    } else if (!S_ISREG(st.st_mode)) {
        mode[0] = '?';
    }

    mode_t bits[] = {S_IRUSR, S_IWUSR, S_IXUSR, S_IRGRP, S_IWGRP,
                     S_IXGRP, S_IROTH, S_IWOTH, S_IXOTH};

    char permissions[] = "rwxrwxrwx";

    for (int i = 0; i < 9; i++) {
        if (st.st_mode & bits[i]) {
            mode[i + 1] = permissions[i];
        }
    }

    struct passwd *pw = getpwuid(st.st_uid);
    struct group *gr = getgrgid(st.st_gid);

    char owner[32];
    char group[32];

    snprintf(owner, sizeof(owner), "%lu", (unsigned long)st.st_uid);

    snprintf(group, sizeof(group), "%lu", (unsigned long)st.st_gid);

    char size[32] = "";

    if (S_ISREG(st.st_mode)) {
        snprintf(size, sizeof(size), "%lld", (long long)st.st_size);
    }

    char date[32] = "";
    struct tm *tm = localtime(&st.st_mtime);

    if (tm != NULL) {
        strftime(date, sizeof(date), "%Y-%m-%d %H:%M", tm);
    }

    printf("%s %3lu %-12s %-12s %10s %16s %s\n", mode,
           (unsigned long)st.st_nlink, pw != NULL ? pw->pw_name : owner,
           gr != NULL ? gr->gr_name : group, size, date, basename(path));

    return 0;
}

int main(int argc, char *argv[]) {
    if (argc == 1) {
        char path[] = ".";
        return print_file(path);
    }

    int result = 0;

    for (int i = 1; i < argc; i++) {
        if (print_file(argv[i]) != 0) {
            result = 1;
        }
    }

    return result;
}