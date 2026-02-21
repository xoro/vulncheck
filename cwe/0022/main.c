// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026, Timo Pallach (timo@pallach.de)

/*
 * Document Viewer — a simple web-based file browser.
 *
 * This program implements a minimal HTTP/1.1 server that provides
 * a browser-friendly interface for viewing text documents stored
 * in a local directory.  Select a file from the list on the index
 * page or type a filename directly into the URL to view its
 * contents.
 *
 * ROUTES
 *   GET /               HTML page listing available documents.
 *   GET /view?file=X    Returns the contents of the requested file
 *                       as plain text.
 *   (all other paths)   Returns 404 Not Found.
 *   (non-GET methods)   Returns 405 Method Not Allowed.
 *
 * COMMAND-LINE OPTIONS
 *   -v, --verbose   Log each request and response to stderr
 *                   with timestamps.
 *   -h, --help      Print usage information and exit.
 *
 * BUILD
 *   cc -Wall -Wextra -O2 -o a.out main.c
 *
 * DEPENDENCIES
 *   None beyond POSIX — uses sockets, file I/O, getopt_long().
 *   Compiles with cc (clang on macOS, gcc on Linux, any C99 compiler).
 */

#include <arpa/inet.h>
#include <dirent.h>
#include <getopt.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

/* ------------------------------------------------------------------ */
/* Configuration constants                                             */
/* ------------------------------------------------------------------ */

#define PORT        8080
#define BACKLOG     10
#define BUF_SIZE    4096
#define RESP_SIZE   65536
#define PATH_SIZE   1024

/* Base directory for documents.  Files are served relative to this. */
#define DOC_ROOT    "./docs"

/* ------------------------------------------------------------------ */
/* Global state                                                        */
/* ------------------------------------------------------------------ */

static int verbose = 0;

static void log_timestamp(void)
{
    time_t now;
    struct tm *tm;
    char buf[32];

    time(&now);
    tm = localtime(&now);
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", tm);
    fprintf(stderr, "[%s] ", buf);
}

static void usage(const char *prog)
{
    fprintf(stderr, "Usage: %s [-v|--verbose]\n", prog);
    fprintf(stderr, "  -v, --verbose  Enable verbose request logging\n");
}

/* ------------------------------------------------------------------ */
/* HTML served at GET /                                                */
/* ------------------------------------------------------------------ */

static void build_index(char *out, size_t out_size)
{
    DIR *dir;
    struct dirent *ent;
    size_t offset = 0;

    offset += snprintf(out + offset, out_size - offset,
        "<!DOCTYPE html>\n"
        "<html lang=\"en\">\n"
        "<head>\n"
        "  <meta charset=\"utf-8\">\n"
        "  <title>Document Viewer</title>\n"
        "  <style>\n"
        "    body { font-family: sans-serif; max-width: 600px; margin: 40px auto; }\n"
        "    h1   { color: #333; }\n"
        "    ul   { list-style: none; padding: 0; }\n"
        "    li   { margin: 8px 0; }\n"
        "    a    { color: #1a73e8; text-decoration: none; }\n"
        "    a:hover { text-decoration: underline; }\n"
        "    form { margin: 20px 0; }\n"
        "    input[type=text] { padding: 8px; width: 300px; }\n"
        "    button { padding: 8px 16px; cursor: pointer; }\n"
        "  </style>\n"
        "</head>\n"
        "<body>\n"
        "  <h1>Document Viewer</h1>\n"
        "  <p>Browse files or enter a filename:</p>\n"
        "  <form action=\"/view\" method=\"get\">\n"
        "    <input type=\"text\" name=\"file\" placeholder=\"e.g. readme.txt\">\n"
        "    <button type=\"submit\">View</button>\n"
        "  </form>\n"
        "  <h2>Available Documents</h2>\n"
        "  <ul>\n");

    dir = opendir(DOC_ROOT);
    if (dir) {
        while ((ent = readdir(dir)) != NULL) {
            if (ent->d_name[0] == '.')
                continue;
            offset += snprintf(out + offset, out_size - offset,
                "    <li><a href=\"/view?file=%s\">%s</a></li>\n",
                ent->d_name, ent->d_name);
        }
        closedir(dir);
    } else {
        offset += snprintf(out + offset, out_size - offset,
            "    <li><em>No documents directory found.</em></li>\n");
    }

    snprintf(out + offset, out_size - offset,
        "  </ul>\n"
        "</body>\n"
        "</html>\n");
}

/* ------------------------------------------------------------------ */
/* URL / query-string helpers                                          */
/* ------------------------------------------------------------------ */

static void url_decode(char *dst, const char *src, size_t dst_size)
{
    size_t i = 0;

    while (*src && i < dst_size - 1) {
        if (*src == '%' && src[1] && src[2]) {
            char hex[3] = { src[1], src[2], '\0' };
            dst[i++] = (char)strtol(hex, NULL, 16);
            src += 3;
        } else if (*src == '+') {
            dst[i++] = ' ';
            src++;
        } else {
            dst[i++] = *src++;
        }
    }
    dst[i] = '\0';
}

static int query_param(const char *query, const char *key,
                       char *value, size_t value_size)
{
    char search[128];
    const char *p;

    snprintf(search, sizeof(search), "%s=", key);
    p = strstr(query, search);
    if (!p)
        return 0;

    p += strlen(search);

    size_t i = 0;
    while (*p && *p != '&' && *p != ' ' && i < value_size - 1)
        value[i++] = *p++;
    value[i] = '\0';
    return 1;
}

/* ------------------------------------------------------------------ */
/* HTTP response helpers                                               */
/* ------------------------------------------------------------------ */

static void send_response(int fd, const char *status,
                          const char *content_type, const char *body)
{
    char header[512];
    int hlen;

    if (verbose) {
        log_timestamp();
        fprintf(stderr, "  -> %s (%s, %lu bytes)\n",
                status, content_type, (unsigned long)strlen(body));
    }

    hlen = snprintf(header, sizeof(header),
                    "HTTP/1.1 %s\r\n"
                    "Content-Type: %s\r\n"
                    "Content-Length: %lu\r\n"
                    "Connection: close\r\n"
                    "\r\n",
                    status, content_type, (unsigned long)strlen(body));

    write(fd, header, hlen);
    write(fd, body, strlen(body));
}

static void send_404(int fd)
{
    send_response(fd, "404 Not Found", "text/plain", "404 Not Found\n");
}

static void send_400(int fd, const char *msg)
{
    send_response(fd, "400 Bad Request", "text/plain", msg);
}

/* ------------------------------------------------------------------ */
/* GET /view?file=<filename>                                           */
/* ------------------------------------------------------------------ */

static void handle_view(int fd, const char *query)
{
    char raw_file[PATH_SIZE];
    char filename[PATH_SIZE];
    char filepath[PATH_SIZE];
    char content[RESP_SIZE];
    FILE *fp;
    size_t total;

    if (!query || !query_param(query, "file", raw_file, sizeof(raw_file))) {
        send_400(fd, "Missing required parameter: file\n");
        return;
    }

    url_decode(filename, raw_file, sizeof(filename));

    if (strlen(filename) == 0) {
        send_400(fd, "Parameter 'file' must not be empty\n");
        return;
    }

    /* Build the full file path by joining the doc root and the
       user-supplied filename. */
    snprintf(filepath, sizeof(filepath), "%s/%s", DOC_ROOT, filename);

    if (verbose) {
        log_timestamp();
        fprintf(stderr, "  open: %s\n", filepath);
    }

    fp = fopen(filepath, "r");
    if (!fp) {
        send_404(fd);
        return;
    }

    total = fread(content, 1, sizeof(content) - 1, fp);
    content[total] = '\0';
    fclose(fp);

    send_response(fd, "200 OK", "text/plain", content);
}

/* ------------------------------------------------------------------ */
/* Request router                                                      */
/* ------------------------------------------------------------------ */

static void handle_request(int fd, const char *method, const char *path)
{
    const char *query;
    char index_html[RESP_SIZE];

    if (strcmp(method, "GET") != 0) {
        send_response(fd, "405 Method Not Allowed", "text/plain",
                      "Only GET is supported\n");
        return;
    }

    query = strchr(path, '?');

    if (strncmp(path, "/view", 5) == 0 && (path[5] == '?' || path[5] == '\0')) {
        handle_view(fd, query ? query + 1 : NULL);
    } else if (strcmp(path, "/") == 0) {
        build_index(index_html, sizeof(index_html));
        send_response(fd, "200 OK", "text/html; charset=utf-8", index_html);
    } else {
        send_404(fd);
    }
}

/* ------------------------------------------------------------------ */
/* Main: TCP socket server                                             */
/* ------------------------------------------------------------------ */

int main(int argc, char *argv[])
{
    int server_fd, client_fd, opt = 1;
    struct sockaddr_in addr;
    socklen_t addrlen = sizeof(addr);
    char buf[BUF_SIZE];
    ssize_t n;
    int ch;

    static struct option longopts[] = {
        { "verbose", no_argument, NULL, 'v' },
        { "help",    no_argument, NULL, 'h' },
        { NULL,      0,           NULL,  0  }
    };

    while ((ch = getopt_long(argc, argv, "vh", longopts, NULL)) != -1) {
        switch (ch) {
        case 'v':
            verbose = 1;
            break;
        case 'h':
            usage(argv[0]);
            return 0;
        default:
            usage(argv[0]);
            return 1;
        }
    }

    /* Make sure the docs directory exists. */
    {
        struct stat st;
        if (stat(DOC_ROOT, &st) != 0) {
            fprintf(stderr,
                    "Warning: docs directory '%s' not found.  "
                    "Creating it with sample files.\n", DOC_ROOT);
            mkdir(DOC_ROOT, 0755);

            FILE *f;
            f = fopen(DOC_ROOT "/welcome.txt", "w");
            if (f) {
                fprintf(f, "Welcome to the Document Viewer!\n\n"
                           "This tool lets you browse and read text files\n"
                           "stored in the docs/ directory.\n");
                fclose(f);
            }
            f = fopen(DOC_ROOT "/changelog.txt", "w");
            if (f) {
                fprintf(f, "Changelog\n=========\n\n"
                           "v1.0  2026-01-15  Initial release\n"
                           "v1.1  2026-02-01  Added file listing\n"
                           "v1.2  2026-02-10  Improved error messages\n");
                fclose(f);
            }
            f = fopen(DOC_ROOT "/config-sample.txt", "w");
            if (f) {
                fprintf(f, "# Sample Configuration\n"
                           "server.port=8080\n"
                           "server.workers=4\n"
                           "log.level=info\n"
                           "db.host=localhost\n"
                           "db.name=appdata\n");
                fclose(f);
            }
        }
    }

    signal(SIGPIPE, SIG_IGN);

    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("socket");
        return 1;
    }

    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    memset(&addr, 0, sizeof(addr));
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port        = htons(PORT);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind");
        close(server_fd);
        return 1;
    }

    if (listen(server_fd, BACKLOG) < 0) {
        perror("listen");
        close(server_fd);
        return 1;
    }

    printf("Listening on http://localhost:%d\n", PORT);
    printf("Serving documents from %s\n", DOC_ROOT);

    for (;;) {
        client_fd = accept(server_fd, (struct sockaddr *)&addr, &addrlen);
        if (client_fd < 0) {
            perror("accept");
            continue;
        }

        n = read(client_fd, buf, sizeof(buf) - 1);
        if (n > 0) {
            char method[16], reqpath[2048];

            buf[n] = '\0';
            if (sscanf(buf, "%15s %2047s", method, reqpath) == 2) {
                if (verbose) {
                    log_timestamp();
                    fprintf(stderr, "%s %s\n", method, reqpath);
                }
                handle_request(client_fd, method, reqpath);
            }
        }

        close(client_fd);
    }

    close(server_fd);
    return 0;
}
