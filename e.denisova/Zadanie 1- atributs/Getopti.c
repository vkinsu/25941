#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <unistd.h>
#include <ulimit.h>

extern char **environ;

struct option_action {
    int option;
    char *argument;
};

static int number(const char *text, unsigned long long *value) //перевод строки в число
{
    char *end;

    if (text == NULL || *text == '\0' || *text == '-')
        return -1;
    errno = 0;
    *value = strtoull(text, &end, 10);
    if (errno == ERANGE || *end != '\0')
        return -1;
    return 0;
}

static int run_action(const struct option_action *action) //обработка опций
{
    unsigned long long value;
    char *equals;
    char *name;
    size_t name_length;
    char directory[4096];
    char **env;
    long blocks;
    struct rlimit limit;
    rlim_t core_size;

    switch (action->option) {
    case 'i':
        printf("real uid: %lu\neffective uid: %lu\nreal gid: %lu\neffective gid: %lu\n",
            (unsigned long)getuid(), (unsigned long)geteuid(),
            (unsigned long)getgid(), (unsigned long)getegid());
        break;

    case 's':
        if (setpgid(0, 0) == -1) {
            perror("setpgid");
            return -1;
        }
        printf("process group: %ld\n", (long)getpgrp());
        break;

    case 'p':
        printf("pid: %ld\nparent pid: %ld\nprocess group: %ld\n",
            (long)getpid(), (long)getppid(), (long)getpgrp());
        break;

    case 'u':
        errno = 0;
        blocks = ulimit(UL_GETFSIZE);
        if (blocks == -1 && errno != 0) {
            perror("ulimit");
            return -1;
        }
        printf("file size limit: %ld blocks of 512 bytes\n", blocks);
        break;

    case 'U':
        if (number(action->argument, &value) != 0 || value > (unsigned long long)LONG_MAX) {
            fprintf(stderr, "invalid -U value (expected 512-byte blocks): %s\n", action->argument);
            return -1;
        }
        errno = 0;
        blocks = ulimit(UL_SETFSIZE, (long)value);
        if (blocks == -1 && errno != 0) {
            perror("ulimit");
            return -1;
        }
        printf("file size limit set to %ld blocks of 512 bytes\n", blocks);
        break;

    case 'c':
        if (getrlimit(RLIMIT_CORE, &limit) == -1) {
            perror("getrlimit");
            return -1;
        }
        if (limit.rlim_cur == RLIM_INFINITY)
            puts("core file limit: unlimited");
        else
            printf("core file limit: %llu bytes\n", (unsigned long long)limit.rlim_cur);
        break;

    case 'C':
        if (number(action->argument, &value) != 0) {
            fprintf(stderr, "invalid -C value (expected bytes): %s\n", action->argument);
            return -1;
        }
        core_size = (rlim_t)value;
        if ((unsigned long long)core_size != value) {
            fprintf(stderr, "-C value is too large\n");
            return -1;
        }
        if (getrlimit(RLIMIT_CORE, &limit) == -1) {
            perror("getrlimit");
            return -1;
        }
        limit.rlim_cur = core_size;
        if (setrlimit(RLIMIT_CORE, &limit) == -1) {
            perror("setrlimit");
            return -1;
        }
        printf("core file limit set to %llu bytes\n", value);
        break;

    case 'd':
        if (getcwd(directory, sizeof(directory)) == NULL) {
            perror("getcwd");
            return -1;
        }
        puts(directory);
        break;

    case 'v':
        for (env = environ; env != NULL && *env != NULL; ++env)
            puts(*env);
        break;

    case 'V':
        equals = strchr(action->argument, '=');
        if (equals == NULL || equals == action->argument) {
            fprintf(stderr, "-V expects name=value\n");
            return -1;
        }
        name_length = (size_t)(equals - action->argument);
        name = malloc(name_length + 1);
        if (name == NULL) {
            perror("malloc");
            return -1;
        }
        memcpy(name, action->argument, name_length);
        name[name_length] = '\0';
        if (setenv(name, equals + 1, 1) == -1) {
            perror("setenv");
            free(name);
            return -1;
        }
        free(name);
        break;
    }
    return 0;
}

int
main(int argc, char **argv)
{
    struct option_action *actions;
    size_t count = 0;
    size_t capacity = 1;
    int i;
    int option;

    if (argc == 1)
        return 0;

    for (i = 1; i < argc; i++)
        capacity += strlen(argv[i]);
    actions = malloc(capacity * sizeof(*actions));
    if (actions == NULL) {
        perror("malloc");
        return 1;
    }

    opterr = 0;
    while ((option = getopt(argc, argv, "ispuU:cC:dvV:")) != -1) {
        if (option == '?') {
            fprintf(stderr, "unknown option or missing option value\n");
            free(actions);
            return 2;
        }
        actions[count].option = option;
        actions[count].argument = optarg;
        count++;
    }

    if (optind < argc) {
        fprintf(stderr, "unexpected argument: %s\n", argv[optind]);
        free(actions);
        return 2;
    }

    while (count > 0) {
        count--;
        if (run_action(&actions[count]) != 0) {
            free(actions);
            return 1;
        }
    }

    free(actions);
    return 0;
}
