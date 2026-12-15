#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <ctype.h>
#include <string.h>

struct line_info {
    off_t offset;
    size_t length;
};

static int append_line(struct line_info **lines, size_t *count,
                       size_t *capacity, off_t offset, size_t length)
{
    struct line_info *new_lines;
    size_t new_capacity;

    if (*count == *capacity) {
        new_capacity = (*capacity == 0) ? 16 : *capacity * 2;
        if (new_capacity < *capacity ||
            new_capacity > ((size_t)-1) / sizeof(**lines))
            return -1;
        new_lines = (struct line_info *)realloc(
            *lines, new_capacity * sizeof(**lines));
        if (new_lines == NULL)
            return -1;
        *lines = new_lines;
        *capacity = new_capacity;
    }
    (*lines)[*count].offset = offset;
    (*lines)[*count].length = length;
    ++(*count);
    return 0;
}

static int build_table(int fd, struct line_info **lines, size_t *count)
{
    char ch;
    ssize_t result;
    off_t start = 0;
    off_t end;
    size_t capacity = 0;

    *lines = NULL;
    *count = 0;
    for (;;) {
        result = read(fd, &ch, 1);
        if (result == 0)
            break;
        if (result < 0)
            return -1;
        if (ch == '\n') {
            end = lseek(fd, 0L, SEEK_CUR);
            if (end < 0 || end < start ||
                append_line(lines, count, &capacity, start,
                            (size_t)(end - start)) != 0)
                return -1;
            start = end;
        }
    }

    end = lseek(fd, 0L, SEEK_CUR);
    if (end < 0 || end < start)
        return -1;
    if (end > start &&
        append_line(lines, count, &capacity, start,
                    (size_t)(end - start)) != 0)
        return -1;
    return 0;
}

static int print_line(int fd, const struct line_info *line)
{
    char *buffer;
    size_t done = 0;
    ssize_t result;

    buffer = (char *)malloc(line->length + 1);
    if (buffer == NULL)
        return -1;
    if (lseek(fd, line->offset, SEEK_SET) < 0) {
        free(buffer);
        return -1;
    }
    while (done < line->length) {
        result = read(fd, buffer + done, line->length - done);
        if (result <= 0) {
            free(buffer);
            return -1;
        }
        done += (size_t)result;
    }
    buffer[done] = '\0';
    printf("%s", buffer);
    if (done == 0 || buffer[done - 1] != '\n')
        printf("\n");
    free(buffer);
    return 0;
}

int main(int argc, char **argv)
{
    int fd;
    struct line_info *lines;
    size_t count;
    size_t i;
    long number;
    char input[128];
    char *end;
    int ch;
    int too_long;

    if (argc != 2) {
        fprintf(stderr, "Использование: %s имя_файла\n", argv[0]);
        return EXIT_FAILURE;
    }
    fd = open(argv[1], O_RDONLY);
    if (fd < 0) {
        perror("open");
        return EXIT_FAILURE;
    }
    if (build_table(fd, &lines, &count) != 0) {
        perror("построение таблицы строк");
        close(fd);
        free(lines);
        return EXIT_FAILURE;
    }

    printf("Таблица строк (номер, отступ, длина):\n");
    for (i = 0; i < count; ++i)
        printf("%lu %ld %lu\n", (unsigned long)(i + 1),
               (long)lines[i].offset, (unsigned long)lines[i].length);

    for (;;) {
        printf("Введите номер строки (0 — выход): ");
        fflush(stdout);
        if (fgets(input, sizeof(input), stdin) == NULL)
            break;

        too_long = (strchr(input, '\n') == NULL && !feof(stdin));
        if (too_long) {
            while ((ch = getchar()) != '\n' && ch != EOF)
                ;
            printf("Введите целый номер строки.\n");
            continue;
        }

        errno = 0;
        number = strtol(input, &end, 10);
        if (end == input || errno == ERANGE) {
            printf("Введите целый номер строки.\n");
            continue;
        }
        while (*end != '\0' && isspace((unsigned char)*end))
            ++end;
        if (*end != '\0') {
            printf("Введите целый номер строки.\n");
            continue;
        }

        if (number == 0)
            break;
        if (number < 1 || (unsigned long)number > (unsigned long)count) {
            printf("Нет строки с таким номером.\n");
            continue;
        }
        if (print_line(fd, &lines[number - 1]) != 0) {
            perror("чтение строки");
            free(lines);
            close(fd);
            return EXIT_FAILURE;
        }
    }

    free(lines);
    if (close(fd) != 0) {
        perror("close");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
