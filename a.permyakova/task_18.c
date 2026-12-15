#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <pwd.h>
#include <grp.h>
#include <time.h>
#include <libgen.h>

#define MAX_DATE_LEN 64

static void print_mode(mode_t m) {
    char s[11];

    if (S_ISREG(m))      s[0] = '-';
    else if (S_ISDIR(m)) s[0] = 'd';
    else                 s[0] = '?';

    s[1] = (m & S_IRUSR) ? 'r' : '-';
    s[2] = (m & S_IWUSR) ? 'w' : '-';
    s[3] = (m & S_IXUSR) ? 'x' : '-';
    s[4] = (m & S_IRGRP) ? 'r' : '-';
    s[5] = (m & S_IWGRP) ? 'w' : '-';
    s[6] = (m & S_IXGRP) ? 'x' : '-';
    s[7] = (m & S_IROTH) ? 'r' : '-';
    s[8] = (m & S_IWOTH) ? 'w' : '-';
    s[9] = (m & S_IXOTH) ? 'x' : '-';
    s[10] = '\0';

    printf("%s", s);
}

static void print_date(time_t t) {
    char buf[MAX_DATE_LEN];
    struct tm tm_file;

    if (localtime_r(&t, &tm_file) == NULL ||
        strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &tm_file) == 0) {
        snprintf(buf, sizeof(buf), "%-16s", "?");
    }
    printf(" %s", buf);
}

static int list_fn(const char *path) {
    struct stat sb;

    if (lstat(path, &sb) == -1) {
        perror(path);
        return -1;
    }

    print_mode(sb.st_mode);

    printf(" %3lu", (unsigned long)sb.st_nlink);

    struct passwd *pw = getpwuid(sb.st_uid);
    if (pw != NULL)
        printf(" %-8s", pw->pw_name);
    else
        printf(" %-8lu", (unsigned long)sb.st_uid);

    struct group *gr = getgrgid(sb.st_gid);
    if (gr != NULL)
        printf(" %-8s", gr->gr_name);
    else
        printf(" %-8lu", (unsigned long)sb.st_gid);

    if (S_ISREG(sb.st_mode))
        printf(" %10lld", (long long)sb.st_size);
    else
        printf(" %10s", "");

    print_date(sb.st_mtime);

    char *copy = strdup(path);
    if (copy == NULL) {
        perror("strdup");
        printf("\n");
        return -1;
    }
    printf(" %s\n", basename(copy));
    free(copy);

    return 0;
}

int main(int argc, char **argv) {
    int rc = 0;

    if (argc <= 1) {
        if (list_fn(".") != 0)
            rc = 1;
    } else {
        for (int i = 1; i < argc; i++) {
            if (list_fn(argv[i]) != 0)
                rc = 1;
        }
    }
    return rc;
}
