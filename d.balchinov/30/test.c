 #include <stdio.h>
 #include <limits.h>
 #include <assert.h>
 
int main() {
    FILE *path_in = fopen("path", "r");
    assert(path_in != NULL);
    char SOCKET_PATH[PATH_MAX];
    fscanf(path_in, "%s", SOCKET_PATH);
    printf("%s", SOCKET_PATH);
    fclose(path_in);
}