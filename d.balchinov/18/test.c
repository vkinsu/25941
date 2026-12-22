#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <pwd.h>
#include <grp.h>
#include <time.h>
#include <libgen.h>

int show_file(char *path)
{
    struct stat st;
    struct passwd *pw;
    struct group *gr;
    struct tm *tm;
    char mode[11] = "----------";
    char user[32], group[32], size[32] = "", date[32] = "?";
    mode_t bits[] = {
        S_IRUSR, S_IWUSR, S_IXUSR,
        S_IRGRP, S_IWGRP, S_IXGRP,
        S_IROTH, S_IWOTH, S_IXOTH
    };
    int i;

    if (lstat(path, &st) == -1) {
        perror(path);
        return 1;
    }

    if (S_ISDIR(st.st_mode))
        mode[0] = 'd';
    else if (!S_ISREG(st.st_mode))
        mode[0] = '?';

    for (i = 0; i < 9; i++)
        if (st.st_mode & bits[i])
            mode[i + 1] = "rwx"[i % 3];

    pw = getpwuid(st.st_uid);
    gr = getgrgid(st.st_gid);
    snprintf(user, sizeof user, "%lu", (unsigned long)st.st_uid);
    snprintf(group, sizeof group, "%lu", (unsigned long)st.st_gid);

    if (S_ISREG(st.st_mode))
        snprintf(size, sizeof size, "%lld", (long long)st.st_size);

    tm = localtime(&st.st_mtime);
    if (tm != NULL)
        strftime(date, sizeof date, "%Y-%m-%d %H:%M:%S", tm);

    printf("%s %4lu %-12s %-12s %12s %-19s %s\n",
           mode, (unsigned long)st.st_nlink,
           pw ? pw->pw_name : user, gr ? gr->gr_name : group,
           size, date, basename(path));

    return 0;
}

int main(int argc, char *argv[])
{
    int i, result = 0;
    char dot[] = ".";

    if (argc == 1)
        return show_file(dot);

    for (i = 1; i < argc; i++)
        if (show_file(argv[i]) != 0)
            result = 1;

    return result;
}
