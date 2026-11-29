CC = gcc

CFLAGS = -Wall -Wextra -Iinclude -pthread

LIBS = -lsqlite3 -pthread

COMMON = src/database.c src/transaction.c src/audit.c

all: server client

server:
	$(CC) $(CFLAGS) server/server.c $(COMMON) -o server_app $(LIBS)

client:
	$(CC) $(CFLAGS) client/client.c -o client_app $(LIBS)

clean:
	rm -f server_app client_app

.PHONY: all server client clean