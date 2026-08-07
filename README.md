# chttp – Concurrent HTTP/1.1 Server in C

A lightweight, from-scratch HTTP/1.1 static file server written in pure C (POSIX sockets + pthreads).

**Thread pool · Path traversal protection · MIME types · Access logging · Graceful shutdown · CLI config**

![C](https://img.shields.io/badge/C-POSIX-blue)
![Platform](https://img.shields.io/badge/platform-Linux%20%7C%20macOS-lightgrey)

---

## Features

| Feature | Description |
|---------|-------------|
| **Thread pool** | Fixed worker threads + bounded job queue (no fork-per-request) |
| **HTTP/1.1** | GET & HEAD, proper status lines and headers |
| **Static files** | Serves files from a configurable document root |
| **MIME types** | html, css, js, json, png, jpg, svg, pdf, and more |
| **Path traversal protection** | `realpath`-based checks block `../` escapes |
| **Access logging** | Combined-style logs to stdout |
| **Graceful shutdown** | SIGINT / SIGTERM drain and exit cleanly |
| **CLI flags** | Port, root directory, worker count, verbose mode |

---

## Quick Start

```bash
make
./chttp -p 8080 -d ./public -w 8
```

Open http://localhost:8080

```bash
# Custom port and workers
./chttp -p 3000 -d ./public -w 16 -v
```

---

## CLI Options

| Flag | Default | Description |
|------|---------|-------------|
| `-p <port>` | `8080` | Listen port |
| `-d <dir>` | `./public` | Document root |
| `-w <n>` | `8` | Number of worker threads |
| `-v` | off | Verbose connection logging |
| `-h` | | Show help |

---

## Project Structure

```
http-server-c/
├── include/
│   ├── common.h        # Shared types & config
│   ├── http.h          # Request parsing, MIME, headers
│   ├── server.h        # Socket + request handling
│   └── threadpool.h    # Worker pool API
├── src/
│   ├── main.c          # CLI, signals, startup
│   ├── http.c          # Parser + response builder
│   ├── server.c        # Accept loop, file serving, security
│   └── threadpool.c    # Bounded queue + worker threads
├── public/             # Sample static site
├── Makefile
└── README.md
```

---

## Architecture

```
                    ┌─────────────┐
   clients ───────► │ accept loop │
                    └──────┬──────┘
                           │ submit(fd)
                           ▼
                    ┌─────────────┐
                    │  job queue  │  (bounded)
                    └──────┬──────┘
            ┌──────────────┼──────────────┐
            ▼              ▼              ▼
        worker 1       worker 2   ...  worker N
            │              │              │
            └──────────────┼──────────────┘
                           ▼
                  parse → safe_path → serve / error
```

---

## Security

- Rejects paths containing `..`
- Resolves document root and target with `realpath`
- Ensures the final path stays under the document root
- Ignores `SIGPIPE` so client disconnects don’t kill workers

---

## Example Log Output

```
chttp listening on port 8080 (root=./public, workers=8)
Press Ctrl+C to stop.

[2026-08-07 20:15:01] "GET /" 200 612
[2026-08-07 20:15:01] "GET /style.css" 200 489
[2026-08-07 20:15:03] "GET /missing" 404 78
```

---

## Design Decisions

- **Thread pool instead of fork()** – lower overhead, controlled concurrency
- **Bounded queue** – back-pressure when overloaded instead of unbounded growth
- **Synchronous file I/O per worker** – simple and sufficient for static serving
- **No dynamic allocation on the hot path for headers** – fixed buffers

---

## Possible Extensions

- epoll / kqueue event loop
- Keep-alive connection reuse
- Range requests / partial content
- Simple reverse proxy mode
- Config file support

---

## Author

**Satyam Pravinkumar Sharma**  
[GitHub](https://github.com/Satyam-2004)
