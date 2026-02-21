// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026, Timo Pallach (timo@pallach.de)

/*
 * Knowledge Base Search — a simple web-based search tool.
 *
 * This program implements a minimal HTTP/1.1 server that provides
 * a browser-friendly search interface.  Users type a query into
 * the form and the server shows matching results.  Currently a
 * placeholder — results are echoed back with the search term
 * highlighted in the page.
 *
 * ROUTES
 *   GET /               HTML page with a search form.
 *   GET /search?q=X     Returns an HTML page showing results for
 *                       the supplied query term.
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
 *   None beyond POSIX — uses sockets, getopt_long().
 *   Compiles with cc (clang on macOS, gcc on Linux, any C99 compiler).
 */

#include <arpa/inet.h>    /* inet_ntoa, sockaddr_in           */
#include <getopt.h>       /* getopt_long, struct option        */
#include <netinet/in.h>   /* INADDR_ANY, htons                */
#include <signal.h>       /* signal, SIG_IGN, SIGPIPE          */
#include <stdio.h>        /* printf, fprintf, snprintf         */
#include <stdlib.h>       /* strtol, exit                      */
#include <string.h>       /* memset, strcmp, strncmp, strlen    */
#include <sys/socket.h>   /* socket, bind, listen, accept      */
#include <time.h>         /* time, localtime, strftime          */
#include <unistd.h>       /* read, write, close                */

/* ------------------------------------------------------------------ */
/* Configuration constants                                             */
/* ------------------------------------------------------------------ */

#define PORT        8080   /* TCP port the server listens on.            */
#define BACKLOG     10     /* Max queued connections for listen().        */
#define BUF_SIZE    4096   /* Read buffer for incoming HTTP requests.     */
#define RESP_SIZE   65536  /* Max response body size.                     */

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

static const char *INDEX_HTML =
    "<!DOCTYPE html>\n"
    "<html lang=\"en\">\n"
    "<head>\n"
    "  <meta charset=\"utf-8\">\n"
    "  <title>Knowledge Base Search</title>\n"
    "  <style>\n"
    "    body { font-family: sans-serif; max-width: 600px; margin: 40px auto; }\n"
    "    h1   { color: #333; }\n"
    "    form { margin: 20px 0; }\n"
    "    input[type=text] { padding: 8px; width: 300px; }\n"
    "    button { padding: 8px 16px; cursor: pointer; }\n"
    "  </style>\n"
    "</head>\n"
    "<body>\n"
    "  <h1>Knowledge Base Search</h1>\n"
    "  <p>Search our knowledge base:</p>\n"
    "  <form action=\"/search\" method=\"get\">\n"
    "    <input type=\"text\" name=\"q\" placeholder=\"Enter search term...\">\n"
    "    <button type=\"submit\">Search</button>\n"
    "  </form>\n"
    "</body>\n"
    "</html>\n";

/* ------------------------------------------------------------------ */
/* Sample knowledge base entries                                       */
/* ------------------------------------------------------------------ */

struct article {
    const char *title;
    const char *summary;
};

static struct article articles[] = {
    { "Getting Started",        "How to set up your development environment." },
    { "API Reference",          "Complete reference for the REST API endpoints." },
    { "Deployment Guide",       "Step-by-step instructions for production deployment." },
    { "Troubleshooting FAQ",    "Common issues and their solutions." },
    { "Configuration Options",  "All available configuration parameters explained." },
};

#define NUM_ARTICLES (sizeof(articles) / sizeof(articles[0]))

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
/* Case-insensitive substring search                                   */
/* ------------------------------------------------------------------ */

static int strcasestr_simple(const char *haystack, const char *needle)
{
    size_t nlen = strlen(needle);
    size_t hlen = strlen(haystack);

    if (nlen == 0) return 1;
    if (nlen > hlen) return 0;

    for (size_t i = 0; i <= hlen - nlen; i++) {
        size_t j;
        for (j = 0; j < nlen; j++) {
            char a = haystack[i + j];
            char b = needle[j];
            if (a >= 'A' && a <= 'Z') a += 32;
            if (b >= 'A' && b <= 'Z') b += 32;
            if (a != b) break;
        }
        if (j == nlen) return 1;
    }
    return 0;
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
/* GET /search?q=<query>                                               */
/* ------------------------------------------------------------------ */

static void handle_search(int fd, const char *query)
{
    char raw_q[512];
    char q[512];
    char body[RESP_SIZE];
    size_t off = 0;
    int found = 0;

    if (!query || !query_param(query, "q", raw_q, sizeof(raw_q))) {
        send_400(fd, "Missing required parameter: q\n");
        return;
    }

    url_decode(q, raw_q, sizeof(q));

    if (strlen(q) == 0) {
        send_400(fd, "Parameter 'q' must not be empty\n");
        return;
    }

    /* Build the results page, embedding the search term in the heading. */
    off += snprintf(body + off, sizeof(body) - off,
        "<!DOCTYPE html>\n"
        "<html lang=\"en\">\n"
        "<head>\n"
        "  <meta charset=\"utf-8\">\n"
        "  <title>Search Results</title>\n"
        "  <style>\n"
        "    body { font-family: sans-serif; max-width: 600px; margin: 40px auto; }\n"
        "    h1   { color: #333; }\n"
        "    .result { margin: 16px 0; padding: 12px; background: #f9f9f9; border-radius: 4px; }\n"
        "    .result h3 { margin: 0 0 4px 0; }\n"
        "    .result p  { margin: 0; color: #666; }\n"
        "    a { color: #0066cc; }\n"
        "  </style>\n"
        "</head>\n"
        "<body>\n"
        "  <h1>Search Results</h1>\n"
        "  <p>Showing results for: <strong>%s</strong></p>\n"
        "  <p><a href=\"/\">Back to search</a></p>\n",
        q);

    /* Search through articles and list matches. */
    for (size_t i = 0; i < NUM_ARTICLES; i++) {
        if (strcasestr_simple(articles[i].title, q) ||
            strcasestr_simple(articles[i].summary, q)) {
            off += snprintf(body + off, sizeof(body) - off,
                "  <div class=\"result\">\n"
                "    <h3>%s</h3>\n"
                "    <p>%s</p>\n"
                "  </div>\n",
                articles[i].title, articles[i].summary);
            found++;
        }
    }

    if (found == 0) {
        off += snprintf(body + off, sizeof(body) - off,
            "  <p>No results found.</p>\n");
    }

    snprintf(body + off, sizeof(body) - off,
        "</body>\n"
        "</html>\n");

    if (verbose) {
        log_timestamp();
        fprintf(stderr, "  search: q=\"%s\", %d results\n", q, found);
    }

    send_response(fd, "200 OK", "text/html; charset=utf-8", body);
}

/* ------------------------------------------------------------------ */
/* Request router                                                      */
/* ------------------------------------------------------------------ */

static void handle_request(int fd, const char *method, const char *path)
{
    const char *query;

    if (strcmp(method, "GET") != 0) {
        send_response(fd, "405 Method Not Allowed", "text/plain",
                      "Only GET is supported\n");
        return;
    }

    query = strchr(path, '?');

    if (strncmp(path, "/search", 7) == 0 && (path[7] == '?' || path[7] == '\0')) {
        handle_search(fd, query ? query + 1 : NULL);
    } else if (strcmp(path, "/") == 0) {
        send_response(fd, "200 OK", "text/html; charset=utf-8", INDEX_HTML);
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

    for (;;) {
        client_fd = accept(server_fd, (struct sockaddr *)&addr, &addrlen);
        if (client_fd < 0) {
            perror("accept");
            continue;
        }

        n = read(client_fd, buf, sizeof(buf) - 1);
        if (n > 0) {
            char method[16], path[2048];

            buf[n] = '\0';
            if (sscanf(buf, "%15s %2047s", method, path) == 2) {
                if (verbose) {
                    log_timestamp();
                    fprintf(stderr, "%s %s\n", method, path);
                }
                handle_request(client_fd, method, path);
            }
        }

        close(client_fd);
    }

    close(server_fd);
    return 0;
}
