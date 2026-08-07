#ifndef THREADPOOL_H
#define THREADPOOL_H

#include "common.h"

typedef void (*job_fn)(int client_fd);

typedef struct ThreadPool ThreadPool;

ThreadPool *threadpool_create(int num_threads, int queue_size);
int         threadpool_submit(ThreadPool *pool, int client_fd);
void        threadpool_destroy(ThreadPool *pool);

/* Set the function that workers will call for each client */
void        threadpool_set_handler(ThreadPool *pool, job_fn handler);

#endif
