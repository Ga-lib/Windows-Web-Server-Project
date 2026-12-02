# Windows Web Server (C + Winsock)

[![CI](https://github.com/Ga-lib/Windows-Web-Server-Project/actions/workflows/ci.yml/badge.svg)](https://github.com/Ga-lib/Windows-Web-Server-Project/actions/workflows/ci.yml)

A small multithreaded HTTP server written in C on the Windows Sockets (Winsock 2) API. It was built to understand what a web server does below any framework: sockets, request parsing, threads and safe file serving.

## What it does

- Serves static files from a web root (default `public/`), with `index.html` for directory paths
- Handles each connection on its own thread (`_beginthreadex`), so a slow client cannot block others
- Supports `GET` and `HEAD`; other methods get `405 Method Not Allowed`
- Sets `Content-Type` from the file extension (HTML, CSS, JS, JSON, images, SVG, icons)
- Blocks path traversal: `..`, backslashes, drive letters and control characters are rejected, including URL-encoded forms like `%2e%2e`
- Sends files in chunks with a correct `Content-Length`, and returns `400` / `404` for bad or missing paths

## Build and run

Requires Windows and GCC (MinGW):

```bash
gcc -O2 -Wall -o WinsockServer server.c -lws2_32
./WinsockServer              # port 8080, serves ./public
./WinsockServer 9000 site    # custom port and web root
```

Then open http://localhost:8080.

## Tests

Every push runs [CI](.github/workflows/ci.yml) on a Windows runner: it compiles with `-Wall -Wextra`, starts the server and checks status codes, MIME types, traversal attempts, `HEAD`, `405` and 20 parallel requests.

## Possible next steps

- A fixed-size thread pool instead of one thread per connection
- Keep-alive connections and request timeouts
