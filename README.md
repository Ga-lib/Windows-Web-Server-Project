# Windows Web Server (C + Winsock)

A minimal HTTP server written in C on the Windows Sockets (Winsock 2) API, built to learn how a web server works below any framework: socket creation, binding, listening, accepting connections and writing a raw HTTP response.

## What it does

- Initialises Winsock and opens a TCP socket on port **8080**
- Accepts client connections in a loop and logs each raw HTTP request
- Replies with a valid `HTTP/1.1 200 OK` response (`Hello, World!`)
- Handles errors at every step (`WSAStartup`, `socket`, `bind`, `listen`, `accept`) and cleans up sockets

## Build and run

Requires Windows and GCC (MinGW):

```bash
gcc -o WinsockServer server.c -lws2_32
./WinsockServer
```

Then open http://localhost:8080 or run `curl http://localhost:8080`.

## Next steps

- Serve static files from a folder, with correct `Content-Type` headers
- Handle each client on its own thread so slow clients do not block others
