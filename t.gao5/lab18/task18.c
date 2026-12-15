#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <pwd.h>
#include <grp.h>
#include <time.h>
#include <string.h>
// 输出一个文件的信息
void print_file(const char *path)
{
    struct stat file_info;
    // 获取文件属性，如果失败则输出错误信息
    if (lstat(path, &file_info) == -1) {
        perror(path);
        return;
    }
    // 判断文件类型，默认设置为其他类型
    char type = '?';

    if (S_ISDIR(file_info.st_mode)) {
        type = 'd';  // 目录
    } else if (S_ISREG(file_info.st_mode)) {
        type = '-';  // 普通文件
    }
    // 保存文件的访问权限
    char permissions[10];
    // 所有者的权限
    permissions[0] = (file_info.st_mode & S_IRUSR) ? 'r' : '-';
    permissions[1] = (file_info.st_mode & S_IWUSR) ? 'w' : '-';
    permissions[2] = (file_info.st_mode & S_IXUSR) ? 'x' : '-';
    // 所属组的权限
    permissions[3] = (file_info.st_mode & S_IRGRP) ? 'r' : '-';
    permissions[4] = (file_info.st_mode & S_IWGRP) ? 'w' : '-';
    permissions[5] = (file_info.st_mode & S_IXGRP) ? 'x' : '-';
    // 其他用户的权限
    permissions[6] = (file_info.st_mode & S_IROTH) ? 'r' : '-';
    permissions[7] = (file_info.st_mode & S_IWOTH) ? 'w' : '-';
    permissions[8] = (file_info.st_mode & S_IXOTH) ? 'x' : '-';
    // 字符串结束标志
    permissions[9] = '\0';
    // 根据用户 ID 和组 ID 获取用户名和组名
    struct passwd *owner = getpwuid(file_info.st_uid);
    struct group *group = getgrgid(file_info.st_gid);
    // 获取用户名和组名，如果查找失败则使用问号
    const char *owner_name = owner ? owner->pw_name : "?";
    const char *group_name = group ? group->gr_name : "?";
    // 将文件修改时间转换为可读的日期和时间
    char date[32];
    struct tm *time_info = localtime(&file_info.st_mtime);

    if (time_info != NULL) {
        strftime(date, sizeof(date), "%Y-%m-%d %H:%M", time_info);
    } else {
        // 如果时间转换失败，输出 unknown
        snprintf(date, sizeof(date), "unknown");
    }
    // 获取路径中最后一个斜杠的位置
    const char *name = strrchr(path, '/');

    if (name != NULL) {
        name++;  // 移动到斜杠后面的文件名
    } else {
        name = path;  // 如果没有斜杠，直接使用原始文件名
    }
    // 处理根目录路径
    if (name[0] == '\0') {
        name = "/";
    }
    // 输出文件类型、权限、硬链接数量、所有者和所属组
    printf("%c%s %3lu %-12s %-12s ",
           type,
           permissions,
           (unsigned long)file_info.st_nlink,
           owner_name,
           group_name);
    // 如果是普通文件，输出文件大小
    if (S_ISREG(file_info.st_mode)) {
        printf("%10lld ", (long long)file_info.st_size);
    } else {
        // 如果不是普通文件，文件大小字段留空
        printf("%10s ", "");
    }

    // 输出修改时间和文件名
    printf("%-16s %s\n", date, name);
}

int main(int argc, char *argv[])
{
    int i = 1;
    // 检查是否提供了文件名参数
    if (argc < 2) {
        printf("Usage: %s file...\n", argv[0]);
        return 1;
    }
    // 输出表格的标题
    printf("%-10s %3s %-12s %-12s %10s %-16s %s\n",
           "Permissions", "Links", "Owner", "Group",
           "Size", "Modified", "Name");
    // 依次处理所有命令行参数
    for (i = 1; i < argc; i++) {
        print_file(argv[i]);
    }

    return 0;
}
