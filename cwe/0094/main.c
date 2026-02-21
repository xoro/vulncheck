// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026, Timo Pallach (timo@pallach.de)

/*
 * Calculator Service — a simple web-based math evaluator.
 *
 * This program implements a minimal HTTP/1.1 server that provides
 * a browser-friendly calculator.  Users type a mathematical
 * expression into the form and the server evaluates it and returns
 * the result.  Evaluation is performed by generating a small C
 * source file, compiling it, and running the resulting binary.
 *
 * ROUTES
 *   GET /               HTML page with a calculator form.
 *   GET /calc?expr=X    Evaluates the expression and returns the
 *                       result as plain text.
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
 *   Requires a C compiler (cc) available on the system PATH.
 *   Uses sockets, popen(), getopt_long().
 *   Compiles with cc (clang on macOS, gcc on Linux, any C99 compiler).
 */

#include <arpa/inet.h>
#include <getopt.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

/* ------------------------------------------------------------------ */
/* Configuration constants                                             */
/* ------------------------------------------------------------------ */

#define PORT        8080
#define BACKLOG     10
#define BUF_SIZE    4096
#define RESP_SIZE   65536
#define EXPR_SIZE   2048
#define PATH_SIZE   256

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
    "  <title>Calculator</title>\n"
    "  <style>\n"
    "    body { font-family: sans-serif; max-width: 600px; margin: 40px auto; }\n"
    "    h1   { color: #333; }\n"
    "    form { margin: 20px 0; }\n"
    "    input[type=text] { padding: 8px; width: 300px; font-family: monospace; }\n"
    "    button { padding: 8px 16px; cursor: pointer; }\n"
    "    pre  { background: #f4f4f4; padding: 16px; overflow-x: auto; }\n"
    "    .examples { color: #666; font-size: 0.9em; }\n"
    "  </style>\n"
    "</head>\n"
    "<body>\n"
    "  <h1>Calculator</h1>\n"
    "  <p>Enter a mathematical expression to evaluate:</p>\n"
    "  <form action=\"/calc\" method=\"get\">\n"
    "    <input type=\"text\" name=\"expr\" placeholder=\"e.g. 2+3*4\">\n"
    "    <button type=\"submit\">Calculate</button>\n"
    "  </form>\n"
    "  <p class=\"examples\">Examples: <code>2+3</code>, <code>100/7.0</code>, "
    "<code>(3.14*5*5)</code>, <code>1<<10</code></p>\n"
    "</body>\n"
    "</html>\n";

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
/* GET /calc?expr=<expression>                                         */
/* ------------------------------------------------------------------ */

static void handle_calc(int fd, const char *query)
{
    char raw_expr[EXPR_SIZE];
    char expr[EXPR_SIZE];
    char src_path[PATH_SIZE];
    char bin_path[PATH_SIZE];
    char cmd[PATH_SIZE * 2 + 64];
    char result[RESP_SIZE];
    FILE *fp;
    size_t total;
    pid_t pid;

    if (!query || !query_param(query, "expr", raw_expr, sizeof(raw_expr))) {
        send_400(fd, "Missing required parameter: expr\n");
        return;
    }

    url_decode(expr, raw_expr, sizeof(expr));

    if (strlen(expr) == 0) {
        send_400(fd, "Parameter 'expr' must not be empty\n");
        return;
    }

    /*
     * Generate a unique filename pair for the temporary C source
     * and the compiled binary.
     */
    pid = getpid();
    snprintf(src_path, sizeof(src_path), "/tmp/calc_%d.c", (int)pid);
    snprintf(bin_path, sizeof(bin_path), "/tmp/calc_%d",   (int)pid);

    /*
     * Write a small C program that evaluates the expression.
     * We embed the user's expression directly into the printf
     * call so the compiler handles operator precedence, integer
     * vs. floating-point promotion, and so on.
     */
    fp = fopen(src_path, "w");
    if (!fp) {
        send_response(fd, "500 Internal Server Error", "text/plain",
                      "Failed to create temporary source file\n");
        return;
    }
    fprintf(fp,
        "#include <stdio.h>\n"
        "#include <math.h>\n"
        "int main(void) {\n"
        "    printf(\"%%g\\n\", (double)(%s));\n"
        "    return 0;\n"
        "}\n", expr);
    fclose(fp);

    if (verbose) {
        log_timestamp();
        fprintf(stderr, "  expr: %s\n", expr);
        log_timestamp();
        fprintf(stderr, "  src:  %s\n", src_path);
    }

    /* Compile the generated source. */
    snprintf(cmd, sizeof(cmd), "cc -lm -o %s %s 2>&1", bin_path, src_path);

    fp = popen(cmd, "r");
    if (!fp) {
        unlink(src_path);
        send_response(fd, "500 Internal Server Error", "text/plain",
                      "Failed to start compiler\n");
        return;
    }

    total = 0;
    while (total < sizeof(result) - 1) {
        size_t n = fread(result + total, 1, sizeof(result) - 1 - total, fp);
        if (n == 0)
            break;
        total += n;
    }
    result[total] = '\0';

    if (pclose(fp) != 0) {
        /* Compilation failed — return the compiler error output. */
        unlink(src_path);
        unlink(bin_path);
        send_response(fd, "400 Bad Request", "text/plain",
                      total > 0 ? result : "Compilation failed\n");
        return;
    }

    /* Run the compiled binary and capture the output. */
    snprintf(cmd, sizeof(cmd), "%s 2>&1", bin_path);

    fp = popen(cmd, "r");
    if (!fp) {
        unlink(src_path);
        unlink(bin_path);
        send_response(fd, "500 Internal Server Error", "text/plain",
                      "Failed to execute expression\n");
        return;
    }

    total = 0;
    while (total < sizeof(result) - 1) {
        size_t n = fread(result + total, 1, sizeof(result) - 1 - total, fp);
        if (n == 0)
            break;
        total += n;
    }
    result[total] = '\0';
    pclose(fp);

    /* Clean up temporary files. */
    unlink(src_path);
    unlink(bin_path);

    if (verbose) {
        log_timestamp();
        fprintf(stderr, "  result: %s", result);
    }

    send_response(fd, "200 OK", "text/plain", result);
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

    if (strcmp(path, "/") == 0) {
        send_response(fd, "200 OK", "text/html; charset=utf-8", INDEX_HTML);
    } else if (strncmp(path, "/calc", 5) == 0 && (path[5] == '?' || path[5] == '\0')) {
        handle_calc(fd, query ? query + 1 : NULL);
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
