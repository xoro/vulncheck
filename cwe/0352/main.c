// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026, Timo Pallach (timo@pallach.de)

/*
 * Internal Transfer Tool — a simple web-based funds transfer utility.
 *
 * This program implements a minimal HTTP/1.1 server that provides a
 * browser-friendly interface for transferring funds between accounts.
 * The server maintains an in-memory account balance (starting at 1000)
 * and allows transfers via a web form.
 *
 * ROUTES
 *   GET  /               HTML page showing current balance and a
 *                        transfer form.
 *   GET  /balance        Returns the current balance as plain text.
 *   POST /transfer       Processes a transfer.  Expects form-encoded
 *                        body: amount=<int>&to=<recipient>.
 *   (all other paths)    Returns 404 Not Found.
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
#include <stdlib.h>       /* strtol, atoi, exit                */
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
static int balance = 1000;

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
    while (*p && *p != '&' && *p != ' ' && *p != '\r' && *p != '\n'
           && i < value_size - 1)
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
/* Build the index page with current balance                           */
/* ------------------------------------------------------------------ */

static void send_index(int fd)
{
    char body[RESP_SIZE];

    snprintf(body, sizeof(body),
        "<!DOCTYPE html>\n"
        "<html lang=\"en\">\n"
        "<head>\n"
        "  <meta charset=\"utf-8\">\n"
        "  <title>Internal Transfer Tool</title>\n"
        "  <style>\n"
        "    body { font-family: sans-serif; max-width: 600px; margin: 40px auto; }\n"
        "    h1   { color: #333; }\n"
        "    form { margin: 20px 0; }\n"
        "    label { display: block; margin: 8px 0 4px; }\n"
        "    input[type=text], input[type=number] { padding: 8px; width: 300px; }\n"
        "    button { padding: 8px 16px; cursor: pointer; margin-top: 12px; }\n"
        "    .balance { font-size: 1.4em; color: #006600; margin: 16px 0; }\n"
        "    .message { padding: 12px; background: #e8f5e9; border-radius: 4px; }\n"
        "  </style>\n"
        "</head>\n"
        "<body>\n"
        "  <h1>Internal Transfer Tool</h1>\n"
        "  <p class=\"balance\">Current Balance: $%d</p>\n"
        "  <form action=\"/transfer\" method=\"post\">\n"
        "    <label for=\"to\">Recipient:</label>\n"
        "    <input type=\"text\" id=\"to\" name=\"to\" placeholder=\"e.g. John\">\n"
        "    <label for=\"amount\">Amount ($):</label>\n"
        "    <input type=\"number\" id=\"amount\" name=\"amount\" placeholder=\"100\" min=\"1\">\n"
        "    <br>\n"
        "    <button type=\"submit\">Transfer</button>\n"
        "  </form>\n"
        "</body>\n"
        "</html>\n",
        balance);

    send_response(fd, "200 OK", "text/html; charset=utf-8", body);
}

/* ------------------------------------------------------------------ */
/* POST /transfer                                                      */
/* ------------------------------------------------------------------ */

static void handle_transfer(int fd, const char *body_data)
{
    char raw_amount[64];
    char raw_to[256];
    char to[256];
    int amount;
    char resp[RESP_SIZE];

    if (!body_data || strlen(body_data) == 0) {
        send_400(fd, "Missing form data\n");
        return;
    }

    if (!query_param(body_data, "amount", raw_amount, sizeof(raw_amount))) {
        send_400(fd, "Missing required parameter: amount\n");
        return;
    }

    if (!query_param(body_data, "to", raw_to, sizeof(raw_to))) {
        send_400(fd, "Missing required parameter: to\n");
        return;
    }

    url_decode(to, raw_to, sizeof(to));
    amount = atoi(raw_amount);

    if (amount <= 0) {
        send_400(fd, "Amount must be a positive number\n");
        return;
    }

    if (amount > balance) {
        send_400(fd, "Insufficient funds\n");
        return;
    }

    balance -= amount;

    if (verbose) {
        log_timestamp();
        fprintf(stderr, "  transfer: $%d to %s (new balance: $%d)\n",
                amount, to, balance);
    }

    snprintf(resp, sizeof(resp),
        "<!DOCTYPE html>\n"
        "<html lang=\"en\">\n"
        "<head>\n"
        "  <meta charset=\"utf-8\">\n"
        "  <title>Transfer Complete</title>\n"
        "  <style>\n"
        "    body { font-family: sans-serif; max-width: 600px; margin: 40px auto; }\n"
        "    h1   { color: #333; }\n"
        "    .message { padding: 12px; background: #e8f5e9; border-radius: 4px; }\n"
        "    .balance { font-size: 1.4em; color: #006600; margin: 16px 0; }\n"
        "    a { color: #0066cc; }\n"
        "  </style>\n"
        "</head>\n"
        "<body>\n"
        "  <h1>Transfer Complete</h1>\n"
        "  <div class=\"message\">\n"
        "    <p>Successfully transferred <strong>$%d</strong> to <strong>%s</strong>.</p>\n"
        "  </div>\n"
        "  <p class=\"balance\">Remaining Balance: $%d</p>\n"
        "  <p><a href=\"/\">Back to dashboard</a></p>\n"
        "</body>\n"
        "</html>\n",
        amount, to, balance);

    send_response(fd, "200 OK", "text/html; charset=utf-8", resp);
}

/* ------------------------------------------------------------------ */
/* GET /balance                                                        */
/* ------------------------------------------------------------------ */

static void handle_balance(int fd)
{
    char body[64];
    snprintf(body, sizeof(body), "%d\n", balance);
    send_response(fd, "200 OK", "text/plain", body);
}

/* ------------------------------------------------------------------ */
/* Request router                                                      */
/* ------------------------------------------------------------------ */

static void handle_request(int fd, const char *method, const char *path,
                           const char *body_data)
{
    if (strcmp(method, "GET") == 0) {
        if (strcmp(path, "/") == 0) {
            send_index(fd);
        } else if (strcmp(path, "/balance") == 0) {
            handle_balance(fd);
        } else {
            send_404(fd);
        }
    } else if (strcmp(method, "POST") == 0) {
        if (strcmp(path, "/transfer") == 0) {
            handle_transfer(fd, body_data);
        } else {
            send_404(fd);
        }
    } else {
        send_response(fd, "405 Method Not Allowed", "text/plain",
                      "Method not supported\n");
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
            char *body_data = NULL;

            buf[n] = '\0';

            if (sscanf(buf, "%15s %2047s", method, path) == 2) {
                /* Find the request body (after the blank line). */
                body_data = strstr(buf, "\r\n\r\n");
                if (body_data)
                    body_data += 4;

                if (verbose) {
                    log_timestamp();
                    fprintf(stderr, "%s %s\n", method, path);
                }
                handle_request(client_fd, method, path, body_data);
            }
        }

        close(client_fd);
    }

    close(server_fd);
    return 0;
}
