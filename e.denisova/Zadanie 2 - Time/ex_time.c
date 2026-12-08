#include <sys/types.h>
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
extern char *tzname[2];

int main(void)
{
    time_t now;
    struct tm *sp;
    char *date_text;

    if (setenv("TZ", "PST8", 1) != 0) {
        perror("setenv");
        return EXIT_FAILURE;
    }
    tzset();

    if (time(&now) == (time_t)-1) {
        perror("time");
        return EXIT_FAILURE;
    }

    date_text = ctime(&now);
    if (date_text == NULL) {
        fprintf(stderr, "ctime: cannot format the current time\n");
        return EXIT_FAILURE;
    }
    printf("%s", date_text);

    sp = localtime(&now);
    if (sp == NULL) {
        fprintf(stderr, "localtime: cannot convert the current time\n");
        return EXIT_FAILURE;
    }

    printf("%d/%d/%04d %d:%02d %s\n",
           sp->tm_mon + 1, sp->tm_mday,
           sp->tm_year + 1900, sp->tm_hour,
           sp->tm_min, tzname[sp->tm_isdst > 0 ? 1 : 0]);
    return EXIT_SUCCESS;
}
