#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

/* Записываем все данные, учитывая неполную запись. */
static int write_all(int fd, const char *text, size_t length)
{
    while (length > 0) {
        ssize_t written = write(fd, text, length);

        if (written == -1) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }

        if (written == 0) {
            errno = EIO;
            return -1;
        }

        text += written;
        length -= (size_t)written;
    }

    return 0;
}

/* convert == 1 включает преобразование в верхний регистр. */
static int copy_text(int input, int output, int convert)
{
    char buffer[256];

    for (;;) {
        ssize_t count = read(input, buffer, sizeof(buffer));

        if (count == 0) {
            return 0;
        }

        if (count == -1) {
            if (errno == EINTR) {
                continue;
            }

            perror("read");
            return 1;
        }

        if (convert) {
            for (ssize_t i = 0; i < count; ++i) {
                buffer[i] = (char)toupper((unsigned char)buffer[i]);
            }
        }

        if (write_all(output, buffer, (size_t)count) == -1) {
            perror("write");
            return 1;
        }
    }
}

int main(int argc, char *argv[])
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <file>\n", argv[0]);
        return 1;
    }

    /* При закрытии канала write сообщит ошибку EPIPE. */
    struct sigaction action = {0};
    action.sa_handler = SIG_IGN;
    sigemptyset(&action.sa_mask);

    if (sigaction(SIGPIPE, &action, NULL) == -1) {
        perror("sigaction");
        return 1;
    }

    int input = open(argv[1], O_RDONLY);

    if (input == -1) {
        perror(argv[1]);
        return 1;
    }

    /* Показываем исходное содержимое файла. */
    if (puts("Before conversion:") == EOF || fflush(stdout) == EOF) {
        perror("stdout");
        close(input);
        return 1;
    }

    if (copy_text(input, STDOUT_FILENO, 0) != 0) {
        close(input);
        return 1;
    }

    /* Возвращаемся к началу файла для передачи через канал. */
    if (lseek(input, 0, SEEK_SET) == (off_t)-1) {
        perror("lseek");
        close(input);
        return 1;
    }

    if (printf("\nAfter conversion:\n") < 0 || fflush(stdout) == EOF) {
        perror("stdout");
        close(input);
        return 1;
    }

    int channel[2];

    if (pipe(channel) == -1) {
        perror("pipe");
        close(input);
        return 1;
    }

    pid_t child = fork();

    if (child == -1) {
        perror("fork");
        close(input);
        close(channel[0]);
        close(channel[1]);
        return 1;
    }

    if (child == 0) {
        /* Ребёнок получает текст из канала и меняет регистр. */
        close(input);
        close(channel[1]);

        int status = copy_text(channel[0], STDOUT_FILENO, 1);

        close(channel[0]);
        _exit(status);
    }

    /* Родитель отправляет содержимое файла ребёнку. */
    close(channel[0]);

    int failed = copy_text(input, channel[1], 0);

    close(input);
    close(channel[1]);

    /* Ждём завершения ребёнка. */
    int status;
    pid_t waited;

    do {
        waited = waitpid(child, &status, 0);
    } while (waited == -1 && errno == EINTR);

    if (waited == -1) {
        perror("waitpid");
        return 1;
    }

    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        return 1;
    }

    return failed;
}
