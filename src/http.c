#include "http.h"

const char *http_status_text(int code) {
    switch (code) {
        case 200: return "OK";
        case 400: return "Bad Request";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 413: return "Payload Too Large";
        case 500: return "Internal Server Error";
        default:  return "Unknown";
    }
}

const char *http_mime_type(const char *path) {
    const char *ext = strrchr(path, '.');
    if (!ext) return "application/octet-stream";
    ext++;

    if (strcmp(ext, "html") == 0 || strcmp(ext, "htm") == 0) return "text/html; charset=utf-8";
    if (strcmp(ext, "css")  == 0) return "text/css; charset=utf-8";
    if (strcmp(ext, "js")   == 0) return "application/javascript; charset=utf-8";
    if (strcmp(ext, "json") == 0) return "application/json; charset=utf-8";
    if (strcmp(ext, "png")  == 0) return "image/png";
    if (strcmp(ext, "jpg")  == 0 || strcmp(ext, "jpeg") == 0) return "image/jpeg";
    if (strcmp(ext, "gif")  == 0) return "image/gif";
    if (strcmp(ext, "svg")  == 0) return "image/svg+xml";
    if (strcmp(ext, "ico")  == 0) return "image/x-icon";
    if (strcmp(ext, "txt")  == 0) return "text/plain; charset=utf-8";
    if (strcmp(ext, "pdf")  == 0) return "application/pdf";
    if (strcmp(ext, "wasm") == 0) return "application/wasm";
    return "application/octet-stream";
}

int http_parse_request(const char *raw, size_t len, HttpRequest *req) {
    memset(req, 0, sizeof(*req));
    req->method = HTTP_UNSUPPORTED;
    req->valid = false;
    req->keep_alive = false;

    if (len == 0) return -1;

    /* Request line: METHOD SP PATH SP VERSION CRLF */
    const char *line_end = strstr(raw, "\r\n");
    if (!line_end) return -1;

    char method[16] = {0};
    char path[MAX_PATH_LEN] = {0};
    char version[16] = {0};

    if (sscanf(raw, "%15s %4095s %15s", method, path, version) != 3) {
        return -1;
    }

    if (strcmp(method, "GET") == 0) {
        req->method = HTTP_GET;
    } else if (strcmp(method, "HEAD") == 0) {
        req->method = HTTP_HEAD;
    } else {
        req->method = HTTP_UNSUPPORTED;
    }

    strncpy(req->path, path, MAX_PATH_LEN - 1);
    strncpy(req->version, version, sizeof(req->version) - 1);

    /* Default keep-alive for HTTP/1.1 */
    if (strncmp(version, "HTTP/1.1", 8) == 0) {
        req->keep_alive = true;
    }

    /* Scan headers for Connection: */
    const char *p = line_end + 2;
    while (p && *p) {
        const char *next = strstr(p, "\r\n");
        if (!next || next == p) break; /* empty line = end of headers */

        if (strncasecmp(p, "Connection:", 11) == 0) {
            const char *val = p + 11;
            while (*val == ' ') val++;
            if (strncasecmp(val, "close", 5) == 0) {
                req->keep_alive = false;
            } else if (strncasecmp(val, "keep-alive", 10) == 0) {
                req->keep_alive = true;
            }
        }
        p = next + 2;
    }

    req->valid = true;
    return 0;
}

int http_build_headers(const HttpResponse *res, char *buf, size_t bufsize) {
    time_t now = time(NULL);
    char date[64];
    struct tm tm_now;
    gmtime_r(&now, &tm_now);
    strftime(date, sizeof(date), "%a, %d %b %Y %H:%M:%S GMT", &tm_now);

    int n = snprintf(buf, bufsize,
        "HTTP/1.1 %d %s\r\n"
        "Date: %s\r\n"
        "Server: chttp/1.0\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %zu\r\n"
        "Connection: %s\r\n"
        "\r\n",
        res->status,
        res->status_text ? res->status_text : http_status_text(res->status),
        date,
        res->content_type ? res->content_type : "text/plain",
        res->content_length,
        res->keep_alive ? "keep-alive" : "close"
    );

    return (n > 0 && (size_t)n < bufsize) ? n : -1;
}
