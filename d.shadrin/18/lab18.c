#include <grp.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

static void print_mode(mode_t m) {
  if (S_ISDIR(m))
    putchar('d');
  else if (S_ISREG(m))
    putchar('-');
  else
    putchar('?');

  putchar(m & S_IRUSR ? 'r' : '-');
  putchar(m & S_IWUSR ? 'w' : '-');
  putchar(m & S_IXUSR ? 'x' : '-');

  putchar(m & S_IRGRP ? 'r' : '-');
  putchar(m & S_IWGRP ? 'w' : '-');
  putchar(m & S_IXGRP ? 'x' : '-');

  putchar(m & S_IROTH ? 'r' : '-');
  putchar(m & S_IWOTH ? 'w' : '-');
  putchar(m & S_IXOTH ? 'x' : '-');
}

int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "Usage: %s path...\n", argv[0]);
    return 1;
  }

  for (int i = 1; i < argc; i++) {
    struct stat st;
    if (lstat(argv[i], &st) < 0) {
      perror(argv[i]);
      continue;
    }

    print_mode(st.st_mode);

    printf(" %2ld", (long)st.st_nlink);

    struct passwd *pw = getpwuid(st.st_uid);
    struct group *gr = getgrgid(st.st_gid);
    printf(" %-8s %-8s", pw ? pw->pw_name : "?", gr ? gr->gr_name : "?");

    if (S_ISREG(st.st_mode))
      printf(" %8ld", (long)st.st_size);
    else
      printf(" %8s", "");

    char datebuf[64];
    struct tm *tm = localtime(&st.st_mtime);
    strftime(datebuf, sizeof(datebuf), "%b %e %H:%M", tm);
    printf(" %s", datebuf);

    const char *name = strrchr(argv[i], '/');
    name = name ? name + 1 : argv[i];
    printf(" %s\n", name);
  }
  return 0;
}
