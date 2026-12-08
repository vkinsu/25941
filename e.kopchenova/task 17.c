#include <stdio.h>
#include <ctype.h>
#include <termios.h>
#include <unistd.h>

static void erase(int *n){
    if (*n){
        fputs("\b \b", stdout);
        --*n;
    }
}

int main(void){
    struct termios old, mode;
    if (tcgetattr(0, &old) < 0){
        return 1;
    }
    mode=old;
    mode.c_lflag &= ~(ICANON | ECHO | ISIG | IEXTEN);
    mode.c_cc[VMIN]=1;
    mode.c_cc[VTIME]=0;
    if (tcsetattr(0, TCSANOW, &mode) < 0){
        return 1;
    }
    puts("  ERASE (обычно Backspace) удаляет последний символ\n"
         "  KILL (обычно Ctrl+U)  очищает текущую строку\n"
         "  Ctrl+W                удаляет последнее слово и пробелы после него\n"
         "  Ctrl+D                выходит, если текущая строка пуста\n"
         "  Enter и другие непечатаемые клавиши подают сигнал\n"
         "  После 40 символов слово переносится на новую строку\n");
    fflush(stdout);
    char line[40];
    int n=0;
    unsigned char ch;
    while (read(0, &ch, 1) == 1){
        if (ch == 4 && !n){
            break;
        }
        if (ch == old.c_cc[VERASE]){
            erase(&n);
        } else if (ch == old.c_cc[VKILL]){
            while (n){
                erase(&n);
            }
        } else if (ch == 23){
            while (n && line[n - 1] == ' '){
                erase(&n);
            }
            while (n && line[n - 1] != ' '){
                erase(&n);
            }
        } else if (!isprint(ch)){
            putchar('\a');
        } else{
            if (n == 40){
                int start=n;
                if (ch != ' '){
                    while (start && line[start - 1] != ' '){
                        start--;
                    }
                }
                if (!start){
                    start=n;
                }
                int oldn=n;
                while (n > start){
                    erase(&n);
                }
                putchar('\n');
                n=0;
                for (int i=start; i < oldn; i++){
                    line[n++]=line[i];
                    putchar(line[n - 1]);
                }
            }
            line[n++]=ch;
            putchar(ch);
        }
        fflush(stdout);
    }
    int result=tcsetattr(0, TCSANOW, &old);
    putchar('\n');
    return result < 0;
}
