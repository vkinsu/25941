#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#define WIDTH 40
#define BUFSZ 4096

static struct termios orig;
static int raw_enabled = 0;
static int last_rows = 1;

static void restore_term(void) {
  if (raw_enabled) {
    tcsetattr(STDIN_FILENO, TCSANOW, &orig);
    raw_enabled = 0;
  }
}

static void out_ch(int c) {
  unsigned char ch = (unsigned char)c;
  write(STDOUT_FILENO, &ch, 1);
}

static void out_str(const char *s) {
  while (*s)
    out_ch(*s++);
}

static void beep(void) { out_ch('\a'); }

/*
 * Съедаем ESC-последовательность (стрелки ESC[A..D, ESC[H, ESC[1~ и т.п.),
 * чтобы она не попадала в буфер и не печаталась как "[A", "[C", ...
 */
static void skip_escape_sequence(void) {
  unsigned char d;

  if (read(STDIN_FILENO, &d, 1) != 1)
    return;

  if (d == '[' || d == 'O') {
    while (read(STDIN_FILENO, &d, 1) == 1) {
      /* финальный байт CSI: 0x40..0x7E */
      if (d >= 0x40 && d <= 0x7E)
        break;
    }
  }
}

static void render_line(const char *s, int *rows_out, int *col_out) {
  int col = 0, rows = 1;
  size_t i = 0, n = strlen(s);

  while (i < n) {
    if (s[i] == ' ') {
      if (col >= WIDTH) {
        out_str("\r\n");
        rows++;
        col = 0;
      }
      out_ch(' ');
      col++;
      i++;
    } else {
      size_t j = i;
      size_t k;
      int wlen;

      while (j < n && s[j] != ' ')
        j++;
      wlen = (int)(j - i);

      if (col > 0 && col + wlen > WIDTH) {
        out_str("\r\n");
        rows++;
        col = 0;
      }

      for (k = i; k < j; k++) {
        if (col >= WIDTH) {
          out_str("\r\n");
          rows++;
          col = 0;
        }
        out_ch(s[k]);
        col++;
      }
      i = j;
    }
  }

  *rows_out = rows;
  *col_out = col;
}

static size_t physical_line_start(const char *s, size_t n) {
  size_t i = 0, pls = 0;
  int col = 0;

  while (i < n) {
    if (s[i] == ' ') {
      if (col >= WIDTH) {
        pls = i;
        col = 0;
      }
      col++;
      i++;
    } else {
      size_t j = i;
      size_t k;
      int wlen;

      while (j < n && s[j] != ' ')
        j++;
      wlen = (int)(j - i);

      if (col > 0 && col + wlen > WIDTH) {
        pls = i;
        col = 0;
      }

      for (k = i; k < j; k++) {
        if (col >= WIDTH) {
          pls = k;
          col = 0;
        }
        col++;
      }
      i = j;
    }
  }
  return pls;
}

static void redraw(const char *line) {
  int i;
  int rows, col;

  out_ch('\r');
  for (i = 1; i < last_rows; i++)
    out_str("\033[A");

  out_str("\033[J");

  render_line(line, &rows, &col);
  last_rows = rows;
}

int main(void) {
  struct termios t;
  unsigned char c;
  char line[BUFSZ];
  size_t len = 0;

  if (tcgetattr(STDIN_FILENO, &orig) == -1) {
    perror("tcgetattr");
    return 1;
  }

  t = orig;
  t.c_lflag &= ~(ICANON | ECHO | ISIG | IEXTEN);
  t.c_iflag &= ~(IXON | ICRNL);
  t.c_oflag &= ~OPOST;
  t.c_cc[VMIN] = 1;
  t.c_cc[VTIME] = 0;

  if (tcsetattr(STDIN_FILENO, TCSANOW, &t) == -1) {
    perror("tcsetattr");
    return 1;
  }

  raw_enabled = 1;
  atexit(restore_term);

  line[0] = '\0';
  redraw(line);

  while (read(STDIN_FILENO, &c, 1) == 1) {
    /* Стрелки и прочие ESC[.. — выбрасываем, в буфер не пускаем. */
    if (c == 0x1b) {
      skip_escape_sequence();
      continue;
    }

    size_t pls = physical_line_start(line, len);

    if (c == t.c_cc[VERASE]) {
      if (len > pls) {
        line[--len] = '\0';
        redraw(line);
      } else {
        beep();
      }
    } else if (c == t.c_cc[VKILL]) {
      if (len > pls) {
        len = pls;
        line[len] = '\0';
        redraw(line);
      } else {
        beep();
      }
    } else if (c == 0x17) { /* CTRL-W */
      size_t i = len;
      while (i > pls && line[i - 1] == ' ')
        i--;
      while (i > pls && line[i - 1] != ' ')
        i--;

      if (i == len) {
        beep();
      } else {
        len = i;
        line[len] = '\0';
        redraw(line);
      }
    } else if (c == 0x04) { /* CTRL-D */
      if (len == 0) {
        out_str("\r\n");
        break;
      } else {
        beep();
      }
    } else if (isprint(c)) {
      if (len + 1 < sizeof(line)) {
        line[len++] = (char)c;
        line[len] = '\0';
        redraw(line);
      } else {
        beep();
      }
    } else {
      beep();
    }
  }

  restore_term();
  return 0;
}
