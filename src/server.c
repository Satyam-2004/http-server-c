#include "server.h"
#include "http.h"

/* Resolve path and ensure it stays under document root (path traversal protection) */
static int safe_path(const char *url_path, char *out, size_t outlen) {
    char decoded[MAX_PATH_LEN];
    char combined[PATH_MAX];
    char resolved_root[PATH_MAX];
    char resolved_file[PATH_MAX];

    /* Simple percent-decoding for %20 etc. (minimal) */
    size_t di = 0;
    for (size_t i = 0; url_path[i] && di < sizeof(decoded) - 1; i++) {
        if (url_path[i] == '%' && url_path[i+1] && url_path[i+2]) {
            char hex[3] = {url_path[i+1], url_path[i+2], 0};
            decoded[di++] = (char)strtol(hex, NULL, 16);
            i += 2;
        } else {
            decoded[di++] = url_path[i];
        }
    }
    decoded[di] = '\0';

    /* Default to index.html for "/" */
    if (strcmp(decoded, "/") == 0) {
        strncpy(decoded, "/index.html", sizeof(decoded) - 1);
    }

    /* Block null bytes and obvious traversal before join */
    if (strstr(decoded, "..") != NULL) {
        return -1;
    }

    if (realpath(g_config.root, resolved_root) == NULL) {
        return -1;
    }

    snprintf(combined, sizeof(combined), "%s%s", resolved_root, decoded);

    /* realpath will fail if file doesn't exist – that's ok, we still check prefix on the parent */
    if (realpath(combined, resolved_file) != NULL) {
        size_t root_len = strlen(resolved_root);
        if (strncmp(resolved_file, resolved_root, root_len) != 0) {
            return -1; /* escaped document root */
        }
        /* Require separator or end after root */
        if (resolved_file[root_len] != '\0' && resolved_file[root_len] != '/') {
            return -1;
        }
        strncpy(out, resolved_file, outlen - 1);
        out[outlen - 1] = '\0';
        return 0;
    }

    /* File doesn't exist yet – still reject if combined clearly escapes */
    if (strncmp(combined, resolved_root, strlen(resolved_root)) != 0) {
        return -1;
    }
    strncpy(out, combined, outlen - 1);
    out[outlen - 1] = '\0';
    return 0;
}

static void send_error(int fd, int status, bool keep_alive) {
    char body[256];
    int blen = snprintf(body, sizeof(body),
        "<html><body><h1>%d %s</h1></body></html>",
        status, http_status_text(status));

    HttpResponse res = {
        .status = status,
        .status_text = http_status_text(status),
        .content_type = "text/html; charset=utf-8",
        .content_length = (size_t)blen,
        .keep_alive = keep_alive
    };

    char headers[512];
    int hlen = http_build_headers(&res, headers, sizeof(headers));
    if (hlen > 0) {
        send(fd, headers, hlen, MSG_NOSIGNAL);
        send(fd, body, blen, MSG_NOSIGNAL);
    }
}

static void log_access(const char *method, const char *path, int status, size_t bytes) {
    time_t now = time(NULL);
    char tbuf[32];
    struct tm tm_now;
    localtime_r(&now, &tm_now);
    strftime(tbuf, sizeof(tbuf), "%Y-%m-%d %H:%M:%S", &tm_now);

    printf("[%s] \"%s %s\" %d %zu\n", tbuf, method, path, status, bytes);
    fflush(stdout);
}

void server_handle_client(int client_fd) {
    char buf[MAX_REQUEST_SIZE];
    ssize_t n = recv(client_fd, buf, sizeof(buf) - 1, 0);
    if (n <= 0) {
        close(client_fd);
        return;
    }
    buf[n] = '\0';

    HttpRequest req;
    if (http_parse_request(buf, (size_t)n, &req) != 0 || !req.valid) {
        send_error(client_fd, 400, false);
        log_access("?", "?", 400, 0);
        close(client_fd);
        return;
    }

    const char *method_str = (req.method == HTTP_GET) ? "GET" :
                             (req.method == HTTP_HEAD) ? "HEAD" : "OTHER";

    if (req.method == HTTP_UNSUPPORTED) {
        send_error(client_fd, 405, false);
        log_access(method_str, req.path, 405, 0);
        close(client_fd);
        return;
    }

    char filepath[PATH_MAX];
    if (safe_path(req.path, filepath, sizeof(filepath)) != 0) {
        send_error(client_fd, 403, req.keep_alive);
        log_access(method_str, req.path, 403, 0);
        close(client_fd);
        return;
    }

    struct stat st;
    if (stat(filepath, &st) != 0 || !S_ISREG(st.st_mode)) {
        send_error(client_fd, 404, req.keep_alive);
        log_access(method_str, req.path, 404, 0);
        close(client_fd);
        return;
    }

    int file_fd = open(filepath, O_RDONLY);
    if (file_fd < 0) {
        send_error(client_fd, 500, false);
        log_access(method_str, req.path, 500, 0);
        close(client_fd);
        return;
    }

    HttpResponse res = {
        .status = 200,
        .status_text = "OK",
        .content_type = http_mime_type(filepath),
        .content_length = (size_t)st.st_size,
        .keep_alive = false  /* simplify: close after response */
    };

    char headers[1024];
    int hlen = http_build_headers(&res, headers, sizeof(headers));
    if (hlen < 0) {
        close(file_fd);
        close(client_fd);
        return;
    }

    send(client_fd, headers, hlen, MSG_NOSIGNAL);

    if (req.method == HTTP_GET) {
        char filebuf[8192];
        ssize_t r;
        while ((r = read(file_fd, filebuf, sizeof(filebuf))) > 0) {
            ssize_t off = 0;
            while (off < r) {
                ssize_t s = send(client_fd, filebuf + off, r - off, MSG_NOSIGNAL);
                if (s < 0) break;
                off += s;
            }
        }
    }

    close(file_fd);
    log_access(method_str, req.path, 200, (size_t)st.st_size);
    close(client_fd);
}

int server_create_socket(int port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        perror("socket");
        return -1;
    }

    int opt = 1;
    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt");
        close(fd);
        return -1;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons((uint16_t)port);

    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind");
        close(fd);
        return -1;
    }

    if (listen(fd, LISTEN_BACKLOG) < 0) {
        perror("listen");
        close(fd);
        return -1;
    }

    return fd;
}

int server_run(int server_fd, ThreadPool *pool) {
    printf("chttp listening on port %d (root=%s, workers=%d)\n",
           g_config.port, g_config.root, g_config.workers);
    printf("Open → http://localhost:%d\n", g_config.port);
    printf("Press Ctrl+C to stop.\n\n");

    while (g_running) {
        struct sockaddr_in client_addr;
        socklen_t addrlen = sizeof(client_addr);
        int client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &addrlen);

        if (client_fd < 0) {
            if (errno == EINTR) continue;
            if (!g_running) break;
            perror("accept");
            continue;
        }

        if (g_config.verbose) {
            char ip[INET_ADDRSTRLEN];
            inet_ntop(AF_INET, &client_addr.sin_addr, ip, sizeof(ip));
            printf("Connection from %s:%d\n", ip, ntohs(client_addr.sin_port));
        }

        if (threadpool_submit(pool, client_fd) != 0) {
            /* queue full – reject */
            send_error(client_fd, 500, false);
            close(client_fd);
        }
    }

    return 0;
}
