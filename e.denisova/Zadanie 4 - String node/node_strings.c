#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LINE_SIZE 4096

struct node {
    char *text;
    struct node *next;
};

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
        printf("%s", item->text);

    free_list(head);
    return EXIT_SUCCESS;
}
