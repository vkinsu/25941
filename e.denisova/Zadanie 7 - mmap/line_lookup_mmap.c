#include <sys/types.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct line_info {
    size_t offset;
    size_t length;
};

static int append_line(struct line_info **lines, size_t *count,
                       size_t *capacity, size_t offset, size_t length)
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

static int build_table(const char *data, size_t size,
                       struct line_info **lines, size_t *count)
{
    size_t start = 0;
    size_t i;
    size_t capacity = 0;

    *lines = NULL;
    *count = 0;
    for (i = 0; i < size; ++i) {
        if (data[i] == '\n') {
            if (append_line(lines, count, &capacity, start,
                            i + 1 - start) != 0)
                return -1;
            start = i + 1;
        }
    }
    if (start < size &&
        append_line(lines, count, &capacity, start, size - start) != 0)
        return -1;
    return 0;
}

static int print_line(const char *data, const struct line_info *line)
{
    char *buffer;

    buffer = (char *)malloc(line->length + 1);
    if (buffer == NULL)
        return -1;
    memcpy(buffer, data + line->offset, line->length);
    buffer[line->length] = '\0';
    printf("%s", buffer);
    if (line->length == 0 || buffer[line->length - 1] != '\n')
        printf("\n");
    free(buffer);
    return 0;
}

int main(int argc, char **argv)
{
    int fd;
    struct stat status;
    char *data = NULL;
    size_t size;
    struct line_info *lines;
    size_t count;
    size_t i;
    long number;

    if (argc != 2) {
        fprintf(stderr, "Использование: %s имя_файла\n", argv[0]);
        return EXIT_FAILURE;
    }
    fd = open(argv[1], O_RDONLY);
    if (fd < 0) {
        perror("open");
        return EXIT_FAILURE;
    }
    if (fstat(fd, &status) != 0) {
        perror("fstat");
        close(fd);
        return EXIT_FAILURE;
    }
    if (status.st_size < 0 || (off_t)(size = (size_t)status.st_size) != status.st_size) {
        fprintf(stderr, "Файл слишком велик для отображения в память.\n");
        close(fd);
        return EXIT_FAILURE;
    }
    if (size > 0) {
        data = (char *)mmap(NULL, size, PROT_READ, MAP_PRIVATE, fd, 0);
        if (data == MAP_FAILED) {
            perror("mmap");
            close(fd);
            return EXIT_FAILURE;
        }
    }
    if (build_table(data, size, &lines, &count) != 0) {
        perror("построение таблицы строк");
        free(lines);
        if (size > 0)
            munmap(data, size);
        close(fd);
        return EXIT_FAILURE;
    }

    printf("Таблица строк (номер, отступ, длина):\n");
    for (i = 0; i < count; ++i)
        printf("%lu %lu %lu\n", (unsigned long)(i + 1),
               (unsigned long)lines[i].offset,
               (unsigned long)lines[i].length);

    for (;;) {
        printf("Введите номер строки (0 — выход): ");
        fflush(stdout);
        if (scanf("%ld", &number) != 1)
            break;
        if (number == 0)
            break;
        if (number < 1 || (unsigned long)number > (unsigned long)count) {
            printf("Нет строки с таким номером.\n");
            continue;
        }
        if (print_line(data, &lines[number - 1]) != 0) {
            perror("вывод строки");
            free(lines);
            if (size > 0)
                munmap(data, size);
            close(fd);
            return EXIT_FAILURE;
        }
    }

    free(lines);
    if (size > 0 && munmap(data, size) != 0) {
        perror("munmap");
        close(fd);
        return EXIT_FAILURE;
    }
    if (close(fd) != 0) {
        perror("close");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
