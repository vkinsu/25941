CC = gcc
CFLAGS = -Wall -Wextra
CPPFLAGS = -DTASK=30
LIBS =

all: server client

server: server.c
	$(CC) $(CPPFLAGS) $(CFLAGS) server.c -o server $(LIBS)

client: client.c
	$(CC) $(CPPFLAGS) $(CFLAGS) client.c -o client $(LIBS)

clean:
	rm -f server client

.PHONY: all clean