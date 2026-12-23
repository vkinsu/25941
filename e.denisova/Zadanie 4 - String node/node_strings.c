#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LINE_SIZE 4096

struct node {
    char *text;
    struct node *next;
};


static void print_safe_text(const char *text)
{
    const unsigned char *p;

    for (p = (const unsigned char *)text; *p != '\0'; ++p) {
        if (*p == '\n') {
            putchar('\n');
        } else if (*p == '\t') {
            fputs("\\t", stdout);
        } else if (*p < 0x20 || *p == 0x7f) {
            printf("00");
        } else {
            putchar((int)*p);
        }
    }
    putchar('\n');
}

static void free_list(struct node *head)
{
    struct node *next;

    while (head != NULL) {
        next = head->next;
        free(head->text);
        free(head);
        head = next;
    }
}

int main(void)
{
    char buffer[LINE_SIZE];
    struct node *head = NULL;
    struct node *tail = NULL;
    struct node *item;
    size_t length;

    printf("Введите строки. Строка, начинающаяся с точки, завершает ввод.\n");
    while (fgets(buffer, sizeof(buffer), stdin) != NULL) {
        if (buffer[0] == '.')
            break;

        length = strlen(buffer);
        if (length > 0 && buffer[length - 1] == '\n')
            buffer[--length] = '\0';
        if (length > 0 && buffer[length - 1] == '\r')
            buffer[--length] = '\0';
        item = (struct node *)malloc(sizeof(*item));
        if (item == NULL) {
            perror("malloc");
            free_list(head);
            return EXIT_FAILURE;
        }
        item->text = (char *)malloc(length + 1);
        if (item->text == NULL) {
            perror("malloc");
            free(item);
            free_list(head);
            return EXIT_FAILURE;
        }
        memcpy(item->text, buffer, length + 1);
        item->next = NULL;

        if (tail == NULL)
            head = item;
        else
            tail->next = item;
        tail = item;
    }

    printf("Строки в списке:\n");
    for (item = head; item != NULL; item = item->next)
        print_safe_text(item->text);

    free_list(head);
    return EXIT_SUCCESS;
}
