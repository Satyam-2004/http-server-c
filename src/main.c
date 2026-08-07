#include "common.h"
#include "server.h"
#include "threadpool.h"

volatile sig_atomic_t g_running = 1;
ServerConfig g_config;

static void on_signal(int sig) {
    (void)sig;
    g_running = 0;
}

static void usage(const char *prog) {
    fprintf(stderr,
        "Usage: %s [options]\n"
        "  -p <port>      Listen port (default: %d)\n"
        "  -d <dir>       Document root (default: %s)\n"
        "  -w <workers>   Thread pool size (default: %d)\n"
        "  -v             Verbose connection logging\n"
        "  -h             Show this help\n",
        prog, DEFAULT_PORT, DEFAULT_ROOT, DEFAULT_WORKERS);
}

static int parse_args(int argc, char **argv) {
    g_config.port = DEFAULT_PORT;
    g_config.workers = DEFAULT_WORKERS;
    g_config.verbose = false;
    strncpy(g_config.root, DEFAULT_ROOT, sizeof(g_config.root) - 1);

    int opt;
    while ((opt = getopt(argc, argv, "p:d:w:vh")) != -1) {
        switch (opt) {
            case 'p':
                g_config.port = atoi(optarg);
                if (g_config.port <= 0 || g_config.port > 65535) {
                    fprintf(stderr, "Invalid port\n");
                    return -1;
                }
                break;
            case 'd':
                strncpy(g_config.root, optarg, sizeof(g_config.root) - 1);
                break;
            case 'w':
                g_config.workers = atoi(optarg);
                if (g_config.workers < 1 || g_config.workers > 256) {
                    fprintf(stderr, "Workers must be 1–256\n");
                    return -1;
                }
                break;
            case 'v':
                g_config.verbose = true;
                break;
            case 'h':
            default:
                usage(argv[0]);
                return -1;
        }
    }
    return 0;
}

int main(int argc, char **argv) {
    if (parse_args(argc, argv) != 0) {
        return 1;
    }

    /* Ensure document root exists */
    struct stat st;
    if (stat(g_config.root, &st) != 0 || !S_ISDIR(st.st_mode)) {
        fprintf(stderr, "Document root does not exist or is not a directory: %s\n", g_config.root);
        return 1;
    }

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = on_signal;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);

    int server_fd = server_create_socket(g_config.port);
    if (server_fd < 0) {
        return 1;
    }

    ThreadPool *pool = threadpool_create(g_config.workers, THREAD_POOL_QUEUE);
    if (!pool) {
        fprintf(stderr, "Failed to create thread pool\n");
        close(server_fd);
        return 1;
    }
    threadpool_set_handler(pool, server_handle_client);

    server_run(server_fd, pool);

    printf("\nShutting down...\n");
    threadpool_destroy(pool);
    close(server_fd);
    printf("Bye.\n");
    return 0;
}
