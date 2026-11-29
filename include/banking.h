#ifndef BANKING_H
#define BANKING_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <sqlite3.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/in.h>

#define PORT 5555
#define BUFFER_SIZE 1024

extern sqlite3 *db;
extern pthread_mutex_t db_mutex;

int init_database(void);
void close_database(void);

int process_command(
    const char *request,
    char *response,
    size_t response_size
);

int audit_event(const char *event, const char *details);

#endif