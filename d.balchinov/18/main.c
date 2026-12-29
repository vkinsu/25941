#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <pwd.h>
#include <grp.h>
#include <libgen.h>

void status_bits(struct stat *buf) {
    if (S_ISREG(buf->st_mode))
        printf("-");
    else if (S_ISDIR(buf->st_mode))
        printf("d");
    else
        printf("?");
}

void permissions(struct stat *buf) {
    // owner
    printf("%c%c%c", buf->st_mode & S_IRUSR ? 'r' : '-', buf->st_mode & S_IWUSR ? 'w' : '-', buf->st_mode & S_IRUSR ? 'x' : '-');
    // group
    printf("%c%c%c", buf->st_mode & S_IRGRP ? 'r' : '-', buf->st_mode & S_IWGRP ? 'w' : '-', buf->st_mode & S_IRGRP ? 'x' : '-');
    // other
    printf("%c%c%c", buf->st_mode & S_IROTH ? 'r' : '-', buf->st_mode & S_IWOTH ? 'w' : '-', buf->st_mode & S_IROTH ? 'x' : '-');
}

void relatives(struct stat *buf, const char *path) {
    struct passwd *pw = getpwuid(buf->st_uid);
    struct group *gr = getgrgid(buf->st_gid);

    printf(" %s ", pw->pw_name);
    printf(" %s ", gr->gr_name);
    if (S_ISREG(buf->st_mode))
        printf(" %ld ", buf->st_size);
    struct tm *time_info = localtime(&buf->st_mtime);
    char tm_buf[50];
    strftime(tm_buf, sizeof(tm_buf), "%d.%m.%Y %H:%M:%S", time_info);
    printf(" %s ", tm_buf);
    
    char buf_path[strlen(path)];
    memcpy(buf_path, path, strlen(path));
    printf(" %s ", basename(buf_path));
}

void listing(const char *path) {
    struct stat buf;
    lstat(path, &buf);

    status_bits(&buf);
    permissions(&buf);
    relatives(&buf, path);
    printf("\n");
}

int main(int argc, char *argv[]) {
    if (argc == 1)
        listing(".");

    int i;
    for (i = 1; i < argc; i++)
        listing(argv[i]);

    return 0;
}
