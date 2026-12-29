#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>

int descript;
char filename[PATH_MAX] = "poem";

char *file_data = "";
size_t file_size = 0;

typedef struct line_t {
    int size;
    int shift;
} line_t;

typedef struct lines_t {
    line_t *lines_data;
    int size;
} lines_t;

void handler(int signo) {
    (void)signo;

    write(STDOUT_FILENO, "\n", 1);

    size_t written = 0;
    while (written < file_size) {
        ssize_t result = write(
            STDOUT_FILENO,
            file_data + written,
            file_size - written
        );

        if (result <= 0)
            break;

        written += result;
    }

    _exit(0);
}

lines_t *init_lines() {
    lines_t *lines;
    int line_num;
    int lines_count;

    lines_count = 1;

    for (size_t i = 0; i < file_size; i++)
        lines_count += file_data[i] == '\n';

    lines = malloc(sizeof(lines_t));
    if (lines == NULL)
        return NULL;

    lines->size = lines_count;
    lines->lines_data = malloc(lines_count * sizeof(line_t));

    if (lines->lines_data == NULL) {
        free(lines);
        return NULL;
    }

    lines->lines_data[0].shift = 0;
    lines->lines_data[0].size = 0;

    line_num = 0;
    int shift = 0;

    for (size_t i = 0; i < file_size; i++) {
        if (file_data[i] == '\n') {
            lines->lines_data[line_num].size =
                shift - lines->lines_data[line_num].shift;

            line_num++;

            if (line_num < lines->size) {
                lines->lines_data[line_num].shift = shift + 1;
                lines->lines_data[line_num].size = 0;
            }
        }

        shift++;
    }

    if (line_num < lines->size) {
        lines->lines_data[line_num].size =
            shift - lines->lines_data[line_num].shift;
    }

    return lines;
}

void print_table(lines_t *lines) {
    printf("     shift       size\n");

    for (int i = 0; i < lines->size; i++)
        printf("%10d %10d\n",
               lines->lines_data[i].shift,
               lines->lines_data[i].size);
}

void print_line(lines_t *lines, int num) {
    if (num < 0 || num >= lines->size)
        return;

    line_t *line = &lines->lines_data[num];

    fwrite(file_data + line->shift, 1, line->size, stdout);
    fputc('\n', stdout);
}

int main(int argc, char *argv[]) {
    lines_t *lines;

    if (argc > 1)
        snprintf(filename, sizeof(filename), "%s", argv[1]);

    descript = open(filename, O_RDONLY);

    if (descript == -1) {
        perror("open");
        return 1;
    }

    struct stat st;

    if (fstat(descript, &st) == -1) {
        perror("fstat");
        close(descript);
        return 1;
    }

    if (st.st_size < 0 || st.st_size > INT_MAX - 1) {
        fprintf(stderr, "File is too large\n");
        close(descript);
        return 1;
    }

    file_size = (size_t)st.st_size;

    void *mapping = MAP_FAILED;

    if (file_size > 0) {
        mapping = mmap(
            NULL,
            file_size,
            PROT_READ,
            MAP_PRIVATE,
            descript,
            0
        );

        if (mapping == MAP_FAILED) {
            perror("mmap");
            close(descript);
            return 1;
        }

        file_data = mapping;
    }

    close(descript);

    lines = init_lines();

    if (lines == NULL) {
        perror("malloc");

        if (mapping != MAP_FAILED)
            munmap(mapping, file_size);

        return 1;
    }

    signal(SIGALRM, handler);

    printf("> ");
    fflush(stdout);

    alarm(5);

    int scan_res;
    int buf = -1;

    scan_res = scanf("%d", &buf);
    alarm(0);

    while ((buf != 0 && scan_res == 1)) {
        print_line(lines, buf - 1);

        printf("> ");
        scan_res = scanf("%d", &buf);
    }

    if (buf == 0)
        print_table(lines);

    if (scan_res == 0)
        puts("Not A Number!");

    free(lines->lines_data);
    free(lines);

    if (mapping != MAP_FAILED)
        munmap(mapping, file_size);

    return 0;
}