#include "threadpool.h"

typedef struct {
    int *fds;
    int capacity;
    int size;
    int head;
    int tail;
    pthread_mutex_t mutex;
    pthread_cond_t not_empty;
    pthread_cond_t not_full;
    bool shutdown;
} JobQueue;

struct ThreadPool {
    pthread_t *threads;
    int num_threads;
    JobQueue queue;
    job_fn handler;
};

static void jobqueue_init(JobQueue *q, int capacity) {
    q->fds = calloc(capacity, sizeof(int));
    q->capacity = capacity;
    q->size = 0;
    q->head = 0;
    q->tail = 0;
    q->shutdown = false;
    pthread_mutex_init(&q->mutex, NULL);
    pthread_cond_init(&q->not_empty, NULL);
    pthread_cond_init(&q->not_full, NULL);
}

static void jobqueue_destroy(JobQueue *q) {
    free(q->fds);
    pthread_mutex_destroy(&q->mutex);
    pthread_cond_destroy(&q->not_empty);
    pthread_cond_destroy(&q->not_full);
}

static int jobqueue_push(JobQueue *q, int fd) {
    pthread_mutex_lock(&q->mutex);
    while (q->size == q->capacity && !q->shutdown) {
        pthread_cond_wait(&q->not_full, &q->mutex);
    }
    if (q->shutdown) {
        pthread_mutex_unlock(&q->mutex);
        return -1;
    }
    q->fds[q->tail] = fd;
    q->tail = (q->tail + 1) % q->capacity;
    q->size++;
    pthread_cond_signal(&q->not_empty);
    pthread_mutex_unlock(&q->mutex);
    return 0;
}

static int jobqueue_pop(JobQueue *q, int *fd) {
    pthread_mutex_lock(&q->mutex);
    while (q->size == 0 && !q->shutdown) {
        pthread_cond_wait(&q->not_empty, &q->mutex);
    }
    if (q->shutdown && q->size == 0) {
        pthread_mutex_unlock(&q->mutex);
        return -1;
    }
    *fd = q->fds[q->head];
    q->head = (q->head + 1) % q->capacity;
    q->size--;
    pthread_cond_signal(&q->not_full);
    pthread_mutex_unlock(&q->mutex);
    return 0;
}

static void *worker_loop(void *arg) {
    ThreadPool *pool = (ThreadPool *)arg;
    int client_fd;

    while (jobqueue_pop(&pool->queue, &client_fd) == 0) {
        if (pool->handler) {
            pool->handler(client_fd);
        } else {
            close(client_fd);
        }
    }
    return NULL;
}

ThreadPool *threadpool_create(int num_threads, int queue_size) {
    ThreadPool *pool = calloc(1, sizeof(ThreadPool));
    if (!pool) return NULL;

    pool->num_threads = num_threads;
    pool->threads = calloc(num_threads, sizeof(pthread_t));
    pool->handler = NULL;
    jobqueue_init(&pool->queue, queue_size);

    for (int i = 0; i < num_threads; i++) {
        if (pthread_create(&pool->threads[i], NULL, worker_loop, pool) != 0) {
            pool->queue.shutdown = true;
            pthread_cond_broadcast(&pool->queue.not_empty);
            for (int j = 0; j < i; j++) {
                pthread_join(pool->threads[j], NULL);
            }
            jobqueue_destroy(&pool->queue);
            free(pool->threads);
            free(pool);
            return NULL;
        }
    }
    return pool;
}

void threadpool_set_handler(ThreadPool *pool, job_fn handler) {
    if (pool) pool->handler = handler;
}

int threadpool_submit(ThreadPool *pool, int client_fd) {
    if (!pool) return -1;
    return jobqueue_push(&pool->queue, client_fd);
}

void threadpool_destroy(ThreadPool *pool) {
    if (!pool) return;

    pthread_mutex_lock(&pool->queue.mutex);
    pool->queue.shutdown = true;
    pthread_cond_broadcast(&pool->queue.not_empty);
    pthread_cond_broadcast(&pool->queue.not_full);
    pthread_mutex_unlock(&pool->queue.mutex);

    for (int i = 0; i < pool->num_threads; i++) {
        pthread_join(pool->threads[i], NULL);
    }

    jobqueue_destroy(&pool->queue);
    free(pool->threads);
    free(pool);
}
