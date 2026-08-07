#ifndef SERVER_H
#define SERVER_H

#include "common.h"
#include "threadpool.h"

int  server_create_socket(int port);
int  server_run(int server_fd, ThreadPool *pool);
void server_handle_client(int client_fd);

#endif
