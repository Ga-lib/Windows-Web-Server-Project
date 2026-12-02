/*
 * Minimal multithreaded static-file HTTP server for Windows (Winsock 2).
 *
 * Build:  gcc -O2 -Wall -o WinsockServer server.c -lws2_32
 * Run:    WinsockServer [port] [root]      (defaults: 8080 and ./public)
 */
#include <winsock2.h>
#include <windows.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma comment(lib, "ws2_32.lib")

#define REQ_MAX 8192
#define PATH_MAX_LEN 512

static char g_root[PATH_MAX_LEN] = "public";

static const char *mime_type(const char *path) {
    const char *dot = strrchr(path, '.');
    if (!dot) return "application/octet-stream";
    if (!_stricmp(dot, ".html") || !_stricmp(dot, ".htm")) return "text/html; charset=utf-8";
    if (!_stricmp(dot, ".css")) return "text/css; charset=utf-8";
    if (!_stricmp(dot, ".js")) return "text/javascript; charset=utf-8";
    if (!_stricmp(dot, ".json")) return "application/json";
    if (!_stricmp(dot, ".txt")) return "text/plain; charset=utf-8";
    if (!_stricmp(dot, ".png")) return "image/png";
    if (!_stricmp(dot, ".jpg") || !_stricmp(dot, ".jpeg")) return "image/jpeg";
    if (!_stricmp(dot, ".gif")) return "image/gif";
    if (!_stricmp(dot, ".svg")) return "image/svg+xml";
    if (!_stricmp(dot, ".ico")) return "image/x-icon";
    return "application/octet-stream";
}

static int send_all(SOCKET s, const char *buf, int len) {
    while (len > 0) {
        int n = send(s, buf, len, 0);
        if (n == SOCKET_ERROR) return -1;
        buf += n;
        len -= n;
    }
    return 0;
}

static void send_status(SOCKET s, int code, const char *reason, int head_only) {
    char body[128], hdr[256];
    int blen = snprintf(body, sizeof body, "%d %s\n", code, reason);
    int hlen = snprintf(hdr, sizeof hdr,
                        "HTTP/1.1 %d %s\r\nContent-Type: text/plain; charset=utf-8\r\n"
                        "Content-Length: %d\r\nConnection: close\r\n%s\r\n",
                        code, reason, blen, code == 405 ? "Allow: GET, HEAD\r\n" : "");
    send_all(s, hdr, hlen);
    if (!head_only) send_all(s, body, blen);
}

/* Decode %XX escapes in place. Returns 0 on success, -1 on a malformed escape. */
static int url_decode(char *s) {
    char *out = s;
    for (; *s; s++) {
        if (*s == '%') {
            int hi, lo;
            if (!s[1] || !s[2] || sscanf(s + 1, "%1x%1x", &hi, &lo) != 2) return -1;
            *out++ = (char)(hi * 16 + lo);
            s += 2;
        } else {
            *out++ = *s;
        }
    }
    *out = '\0';
    return 0;
}

/* Reject anything that could escape the web root. */
static int path_is_safe(const char *p) {
    if (strstr(p, "..") || strchr(p, '\\') || strchr(p, ':')) return 0;
    for (; *p; p++)
        if ((unsigned char)*p < 0x20) return 0;
    return 1;
}

static void serve_file(SOCKET s, const char *url_path, int head_only) {
    char rel[PATH_MAX_LEN], full[PATH_MAX_LEN * 2];
    snprintf(rel, sizeof rel, "%s", url_path);
    char *q = strpbrk(rel, "?#");
    if (q) *q = '\0';
    if (url_decode(rel) != 0 || !path_is_safe(rel)) {
        send_status(s, 400, "Bad Request", head_only);
        return;
    }
    if (rel[strlen(rel) - 1] == '/') strncat(rel, "index.html", sizeof rel - strlen(rel) - 1);
    snprintf(full, sizeof full, "%s%s", g_root, rel);

    FILE *f = fopen(full, "rb");
    if (!f) {
        send_status(s, 404, "Not Found", head_only);
        return;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);

    char hdr[256];
    int hlen = snprintf(hdr, sizeof hdr,
                        "HTTP/1.1 200 OK\r\nContent-Type: %s\r\nContent-Length: %ld\r\n"
                        "Connection: close\r\n\r\n",
                        mime_type(full), size);
    if (send_all(s, hdr, hlen) == 0 && !head_only) {
        char buf[16384];
        size_t n;
        while ((n = fread(buf, 1, sizeof buf, f)) > 0)
            if (send_all(s, buf, (int)n) != 0) break;
    }
    fclose(f);
}

static unsigned __stdcall handle_client(void *arg) {
    SOCKET s = (SOCKET)(UINT_PTR)arg;
    char req[REQ_MAX];
    int total = 0;

    /* Read until the end of the request headers (or the buffer is full). */
    while (total < REQ_MAX - 1) {
        int n = recv(s, req + total, REQ_MAX - 1 - total, 0);
        if (n <= 0) break;
        total += n;
        req[total] = '\0';
        if (strstr(req, "\r\n\r\n")) break;
    }
    if (total > 0) {
        req[total] = '\0';
        char method[16], path[PATH_MAX_LEN];
        if (sscanf(req, "%15s %511s", method, path) != 2 || path[0] != '/') {
            send_status(s, 400, "Bad Request", 0);
        } else if (!strcmp(method, "GET") || !strcmp(method, "HEAD")) {
            printf("[%lu] %s %s\n", GetCurrentThreadId(), method, path);
            serve_file(s, path, !strcmp(method, "HEAD"));
        } else {
            send_status(s, 405, "Method Not Allowed", 0);
        }
    }
    shutdown(s, SD_SEND);
    closesocket(s);
    return 0;
}

int main(int argc, char **argv) {
    int port = argc > 1 ? atoi(argv[1]) : 8080;
    if (argc > 2) snprintf(g_root, sizeof g_root, "%s", argv[2]);

    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        fprintf(stderr, "WSAStartup failed: %d\n", WSAGetLastError());
        return 1;
    }
    SOCKET srv = socket(AF_INET, SOCK_STREAM, 0);
    if (srv == INVALID_SOCKET) {
        fprintf(stderr, "socket failed: %d\n", WSAGetLastError());
        WSACleanup();
        return 1;
    }
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons((u_short)port);
    if (bind(srv, (struct sockaddr *)&addr, sizeof addr) == SOCKET_ERROR ||
        listen(srv, SOMAXCONN) == SOCKET_ERROR) {
        fprintf(stderr, "bind/listen failed: %d\n", WSAGetLastError());
        closesocket(srv);
        WSACleanup();
        return 1;
    }
    printf("Serving %s on http://localhost:%d\n", g_root, port);
    fflush(stdout);

    for (;;) {
        SOCKET c = accept(srv, NULL, NULL);
        if (c == INVALID_SOCKET) {
            fprintf(stderr, "accept failed: %d\n", WSAGetLastError());
            continue;
        }
        /* One thread per connection so a slow client cannot block the others. */
        HANDLE t = (HANDLE)_beginthreadex(NULL, 0, handle_client, (void *)(UINT_PTR)c, 0, NULL);
        if (t) CloseHandle(t);
        else closesocket(c);
    }
}
