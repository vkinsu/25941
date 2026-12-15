Задача 30. Unix domain socket: один клиент

Файлы: server.c, client.c. Клиент одинаковый для 30, 31, 32.

Сборка на Solaris (SunOS 5.11):
  gcc -std=gnu99 -Wall -Wextra server.c -o server -lsocket -lnsl
  gcc -std=gnu99 -Wall -Wextra client.c -o client -lsocket -lnsl

На Linux те же команды без -lsocket -lnsl.

Терминал 1 (сервер):
  mkdir -p -m 700 /tmp/socklab-$(id -u)
  ./server /tmp/socklab-$(id -u)/30.sock

Терминал 2 (клиент):
  ./client /tmp/socklab-$(id -u)/30.sock
  Hello World
  aBc123 !?

На сервере: HELLO WORLD и ABC123 !? (после Enter).
Ctrl+D на пустой строке завершает клиент.
После Ctrl+D сервер тоже завершается, путь сокета удаляется.
Повторный тест: снова запустить сервер, затем в другом терминале:
  printf 'Hello\nWoRlD\n' | ./client /tmp/socklab-$(id -u)/30.sock

Сервер: socket -> bind -> listen -> accept -> read -> toupper -> close -> unlink.
accept возвращает новый дескриптор соединения; слушающий закрывается.

Если bind сообщает Address already in use, сначала убедитесь, что старый
сервер остановлен. Только затем удалите оставшийся СВОЙ файл сокета:
  rm /tmp/socklab-$(id -u)/30.sock
Не удаляйте сокет работающего сервера. Оба терминала должны быть на одном
хосте и под одним пользователем (каталог имеет права 700).

Ввод обычного ASCII-текста. Фильтрация стрелок не входит в условие и не
реализована. Для проверки без эха терминала используйте printf | ./client.
Вывод идет на stdout; ошибки на stderr. При заблокированном stdout сервер
может ждать вывода. Проверено на Linux, на SunOS нужна ручная проверка.
