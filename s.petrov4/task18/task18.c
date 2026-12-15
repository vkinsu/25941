
#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64

#include <grp.h>
#include <inttypes.h>
#include <pwd.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

static void format_mode(mode_t mode, char result[11])
{
    const mode_t permissions[] = {
        S_IRUSR, S_IWUSR, S_IXUSR,
        S_IRGRP, S_IWGRP, S_IXGRP,
        S_IROTH, S_IWOTH, S_IXOTH
    };

    if (S_ISDIR(mode)) {
        result[0] = 'd';
    } else if (S_ISREG(mode)) {
        result[0] = '-';
    } else {
        result[0] = '?';
    }

    for (size_t i = 0; i < sizeof(permissions) / sizeof(permissions[0]); ++i) {
        result[i + 1] = mode & permissions[i] ? "rwx"[i % 3] : '-';
    }
    result[10] = '\0';
}

static void print_identity(const char *name, uintmax_t id)
{
    if (name != NULL) {
        printf(" %-12s", name);
    } else {
        printf(" %-12ju", id);
    }
}

static void print_basename(const char *path)
{
    size_t end = strlen(path);

    while (end > 0 && path[end - 1] == '/') {
        --end;
    }
    if (end == 0) {
        puts("/");
        return;
    }

    size_t start = end;
    while (start > 0 && path[start - 1] != '/') {
        --start;
    }
    fwrite(path + start, 1, end - start, stdout);
    putchar('\n');
}

static int list_path(const char *path)
{
    struct stat info;

    /* Получаем сведения о самой ссылке, если путь указывает на неё. */
    if (lstat(path, &info) == -1) {
        perror(path);
        return 1;
    }

    char mode[11];
    format_mode(info.st_mode, mode);
    printf("%s %4ju", mode, (uintmax_t)info.st_nlink);

    const struct passwd *owner = getpwuid(info.st_uid);
    print_identity(owner != NULL ? owner->pw_name : NULL,
                   (uintmax_t)info.st_uid);

    const struct group *group = getgrgid(info.st_gid);
    print_identity(group != NULL ? group->gr_name : NULL,
                   (uintmax_t)info.st_gid);

    if (S_ISREG(info.st_mode)) {
        printf(" %12jd", (intmax_t)info.st_size);
    } else {
        printf(" %12s", "");
    }

    char modified[32];
    struct tm local_time;
    if (localtime_r(&info.st_mtime, &local_time) == NULL ||
        strftime(modified, sizeof(modified), "%Y-%m-%d %H:%M", &local_time) == 0) {
        strcpy(modified, "?");
    }
    printf(" %-16s ", modified);
    print_basename(path);

    return 0;
}

int main(int argc, char *argv[])
{
    int status = 0;

    if (argc == 1) {
        status = list_path(".");
    }
    for (int i = 1; i < argc; ++i) {
        if (list_path(argv[i]) != 0) {
            status = 1;
        }
    }

    if (fflush(stdout) == EOF || ferror(stdout)) {
        perror("stdout");
        return 1;
    }
    return status;
}
