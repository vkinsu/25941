#include <sys/types.h>
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
extern char *tzname[];

int main(void)
{
    time_t now;
    struct tm *sp;

    if (setenv("TZ", "PST8", 1) != 0) {
        perror("setenv");
        return EXIT_FAILURE;
    }
    tzset();

    (void) time(&now);

    printf("%s", ctime(&now));

    sp = localtime(&now);
    printf("%d/%d/%02d %d:%02d %s\n",
           sp->tm_mon + 1, sp->tm_mday,
           sp->tm_year, sp->tm_hour,
           sp->tm_min, tzname[sp->tm_isdst]);
    return EXIT_SUCCESS;
}
