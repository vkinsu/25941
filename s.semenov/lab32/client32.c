/* client31.c — без задержек; текст по флагу (d=цифры, l=буквы); длина текста 30.
 * UPPER_SOCK=/tmp/upper32_a.sock ./client32 ИМЯ КОЛ-ВО ФЛАГ(d|l)
 * gcc -Wall -Wextra -std=gnu11 -o client32 client32.c -lsocket -lnsl */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>

#define TEXT_LEN 30

static unsigned long seed;

static int rnd(int lo, int hi)
{
    unsigned long x;
    if (hi <= lo) return lo;
    seed = seed * 6364136223846793005UL + 1442695040888963407UL;
    x = (seed >> 33) & 0x7fffffffUL;
    return lo + (int)(x % (unsigned long)(hi - lo + 1));
}

int main(int argc, char **argv)
{
    struct sockaddr_un a;
    char txt[TEXT_LEN + 1], m[512], path[108];
    const char *name, *env;
    int s, i, cnt, digits, k;

    if (argc < 4) {
        fprintf(stderr, "usage: %s NAME COUNT FLAG(d|l)\n", argv[0]);
        return 1;
    }
    name = argv[1];
    cnt  = atoi(argv[2]);
    digits = (argv[3][0] == 'd' || argv[3][0] == 'D');

    if (cnt < 1) cnt = 1;

    seed = (unsigned long)time(NULL) * 2654435761UL
         + (unsigned long)getpid() * 40503UL
         + (unsigned long)(size_t)argv[0];

    env = getenv("UPPER_SOCK");
    snprintf(path, sizeof path, "%s", (env && *env) ? env : "/tmp/upper32_a.sock");

    s = socket(AF_UNIX, SOCK_STREAM, 0);
    memset(&a, 0, sizeof a);
    a.sun_family = AF_UNIX;
    strncpy(a.sun_path, path, sizeof a.sun_path - 1);
    if (s < 0 || connect(s, (void *)&a, sizeof a) < 0) { perror("connect"); return 1; }

    for (i = 1; i <= cnt; i++) {
        for (k = 0; k < TEXT_LEN; k++) {
            if (digits) {
                txt[k] = (char)('0' + rnd(0, 9));
            } else {
                char c = (char)('a' + rnd(0, 25));
                txt[k] = rnd(0, 1) ? (char)(c - 'a' + 'A') : c;
            }
        }
        txt[TEXT_LEN] = 0;

        snprintf(m, sizeof m, "%s#%04d %s\n", name, i, txt);
        if (write(s, m, strlen(m)) < 0) break;
    }
    usleep(50000);              /* короткий flush перед close */
    close(s);
    return 0;
}