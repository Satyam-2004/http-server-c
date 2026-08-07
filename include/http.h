#ifndef HTTP_H
#define HTTP_H

#include "common.h"

typedef enum {
    HTTP_GET,
    HTTP_HEAD,
    HTTP_UNSUPPORTED
} HttpMethod;

typedef struct {
    HttpMethod method;
    char path[MAX_PATH_LEN];
    char version[16];
    bool keep_alive;
    bool valid;
} HttpRequest;

typedef struct {
    int status;
    const char *status_text;
    const char *content_type;
    size_t content_length;
    bool keep_alive;
} HttpResponse;

/* Parse raw request buffer into HttpRequest */
int http_parse_request(const char *raw, size_t len, HttpRequest *req);

/* Build status line + headers into buffer, returns bytes written */
int http_build_headers(const HttpResponse *res, char *buf, size_t bufsize);

/* Map file extension to MIME type */
const char *http_mime_type(const char *path);

/* Status code to reason phrase */
const char *http_status_text(int code);

#endif
