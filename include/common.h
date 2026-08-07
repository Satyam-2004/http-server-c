#ifndef COMMON_H
#define COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <time.h>
#include <pthread.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <limits.h>

#define DEFAULT_PORT        8080
#define DEFAULT_ROOT        "./public"
#define DEFAULT_WORKERS     8
#define MAX_REQUEST_SIZE    8192
#define MAX_PATH_LEN        4096
#define MAX_HEADER_SIZE     4096
#define LISTEN_BACKLOG      128
#define THREAD_POOL_QUEUE   256

typedef struct {
    int port;
    char root[PATH_MAX];
    int workers;
    bool verbose;
} ServerConfig;

extern volatile sig_atomic_t g_running;
extern ServerConfig g_config;

#endif
