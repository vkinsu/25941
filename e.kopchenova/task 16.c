#include <stdio.h>
#include <termios.h>
#include <unistd.h>

int main(void){
    struct termios old, mode;
    if (tcgetattr(0, &old) < 0){
        perror("tcgetattr");
        return 1;
    }
    mode=old;
    mode.c_lflag &= ~ICANON;
    mode.c_cc[VMIN]=1;
    mode.c_cc[VTIME]=0;
    if (tcsetattr(0, TCSANOW, &mode) < 0){
        return 1;
    }
    fputs("Meow? (y/n) ", stdout);
    fflush(stdout);
    char ch;
    ssize_t n=read(0, &ch, 1);
    if (tcsetattr(0, TCSANOW, &old) < 0){
        return 1;
    }
    if (n != 1){
        return 1;
    }
    printf("\nanswer: %c\n", ch);
    return 0;
}
