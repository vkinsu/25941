TASK = 32
CC = gcc
CFLAGS = -Wall -Wextra -DTASK=$(TASK)
LIBS = -lsocket -lnsl -lrt

all: server client

server: server.c Makefile
	$(CC) $(CFLAGS) server.c -o server $(LIBS)

client: client.c Makefile
	$(CC) $(CFLAGS) client.c -o client $(LIBS)

clean:
	rm -f server client
