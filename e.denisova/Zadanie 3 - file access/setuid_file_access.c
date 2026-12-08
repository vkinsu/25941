#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <unistd.h>

static void print_ids(const char *stage)
{
    printf("\n=== %s ===\n", stage);
    printf("real UID:      %lu\n", (unsigned long)getuid());
    printf("effective UID: %lu\n", (unsigned long)geteuid());
}

static int try_open_file(const char *path, const char *stage)
{
    FILE *file;

    print_ids(stage);
    file = fopen(path, "r+");
    if (file == NULL) {
        perror("fopen");
        return 0; /* The open failure is part of the demonstration. */
    }

    printf("fopen succeeded for: %s\n", path);
    if (fclose(file) == EOF) {
        perror("fclose");
        return -1;
    }
    puts("fclose succeeded");
    return 0;
}

int main(int argc, char **argv)
{
    const char *path = "private.txt";
    uid_t real_uid;

    if (argc > 2) {
        fprintf(stderr, "Usage: %s [data_file]\n", argv[0]);
        return 2;
    }
    if (argc == 2)
        path = argv[1];

    real_uid = getuid();
    if (try_open_file(path, "Before setuid") == -1)
        return 1;

    if (setuid(real_uid) == -1) {
        perror("setuid");
        return 1;
    }

    if (try_open_file(path, "After setuid(getuid())") == -1)
        return 1;

    return 0;
}
