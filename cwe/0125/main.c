// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026, Timo Pallach (timo@pallach.de)

/*
 * Event Log Viewer — a simple web-based log inspector.
 *
 * This program implements a minimal HTTP/1.1 server that provides
 * a browser-friendly interface for browsing system event records.
 * Events are stored in a fixed-size in-memory array seeded with
 * sample data on startup.
 *
 * ROUTES
 *   GET /               HTML page with a summary and navigation links.
 *   GET /entry?id=X     View the details of event entry X (0-based index).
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

/* ------------------------------------------------------------------ */
/* Event log data                                                      */
/* ------------------------------------------------------------------ */

struct event {
    const char *timestamp;
    const char *level;      /* INFO, WARN, ERROR */
    const char *source;
    const char *message;
};

/*
 * A small, fixed array of event log entries.  In a real application
 * these would come from a database or log file.
 *
 * Adjacent to this array in memory there are other global variables
 * — the API key and internal configuration — which are present for
 * other features that haven't been wired up yet.
 */
static struct event events[] = {
    { "2026-02-01 08:15:22", "INFO",  "auth",    "User 'alice' logged in from 10.0.1.42" },
    { "2026-02-01 08:17:03", "INFO",  "auth",    "User 'bob' logged in from 10.0.1.55" },
    { "2026-02-01 09:02:41", "WARN",  "disk",    "Filesystem /data is 85% full" },
    { "2026-02-01 09:45:10", "ERROR", "app",     "Unhandled exception in request handler: NullPointerException" },
    { "2026-02-01 10:00:00", "INFO",  "cron",    "Scheduled backup completed successfully" },
    { "2026-02-01 10:12:33", "WARN",  "network", "High latency detected on interface eth0 (avg 120ms)" },
    { "2026-02-01 10:30:55", "INFO",  "auth",    "User 'charlie' logged in from 10.0.2.10" },
    { "2026-02-01 11:05:18", "ERROR", "db",      "Connection to database timed out after 30s" },
};

#define NUM_EVENTS  (sizeof(events) / sizeof(events[0]))

/*
 * Internal configuration and credentials stored as globals.
 * These are used by the (not yet implemented) admin panel and
 * notification subsystem.
 */
static const char *api_key         = "sk-proj-Xk9mQ2vL7nRtB4wF8jY1";
static const char *db_password     = "pr0d_s3cret!";
static const char *admin_token     = "eyJhbGciOiJIUzI1NiJ9.admin.true";
static const char *internal_notes  = "Next maintenance window: 2026-03-01 02:00 UTC";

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
    "  <title>Event Log Viewer</title>\n"
    "  <style>\n"
    "    body  { font-family: sans-serif; max-width: 700px; margin: 40px auto; }\n"
    "    h1    { color: #333; }\n"
    "    table { border-collapse: collapse; width: 100%%; }\n"
    "    th, td { border: 1px solid #ddd; padding: 8px; text-align: left; }\n"
    "    th    { background: #f4f4f4; }\n"
    "    a     { color: #1a73e8; text-decoration: none; }\n"
    "    form  { margin: 20px 0; }\n"
    "    input[type=number] { padding: 8px; width: 80px; }\n"
    "    button { padding: 8px 16px; cursor: pointer; }\n"
    "  </style>\n"
    "</head>\n"
    "<body>\n"
    "  <h1>Event Log Viewer</h1>\n"
    "  <p>Browse system events or enter an entry number:</p>\n"
    "  <form action=\"/entry\" method=\"get\">\n"
    "    <input type=\"number\" name=\"id\" placeholder=\"0\" min=\"0\">\n"
    "    <button type=\"submit\">View</button>\n"
    "  </form>\n"
    "  <table>\n"
    "    <tr><th>#</th><th>Time</th><th>Level</th><th>Source</th><th>Message</th></tr>\n"
    "    <tr><td><a href=\"/entry?id=0\">0</a></td><td>2026-02-01 08:15:22</td><td>INFO</td><td>auth</td><td>User 'alice' logged in …</td></tr>\n"
    "    <tr><td><a href=\"/entry?id=1\">1</a></td><td>2026-02-01 08:17:03</td><td>INFO</td><td>auth</td><td>User 'bob' logged in …</td></tr>\n"
    "    <tr><td><a href=\"/entry?id=2\">2</a></td><td>2026-02-01 09:02:41</td><td>WARN</td><td>disk</td><td>Filesystem /data is 85%% full</td></tr>\n"
    "    <tr><td><a href=\"/entry?id=3\">3</a></td><td>2026-02-01 09:45:10</td><td>ERROR</td><td>app</td><td>Unhandled exception …</td></tr>\n"
    "    <tr><td><a href=\"/entry?id=4\">4</a></td><td>2026-02-01 10:00:00</td><td>INFO</td><td>cron</td><td>Scheduled backup completed</td></tr>\n"
    "    <tr><td><a href=\"/entry?id=5\">5</a></td><td>2026-02-01 10:12:33</td><td>WARN</td><td>network</td><td>High latency detected …</td></tr>\n"
    "    <tr><td><a href=\"/entry?id=6\">6</a></td><td>2026-02-01 10:30:55</td><td>INFO</td><td>auth</td><td>User 'charlie' logged in …</td></tr>\n"
    "    <tr><td><a href=\"/entry?id=7\">7</a></td><td>2026-02-01 11:05:18</td><td>ERROR</td><td>db</td><td>Connection to database timed out</td></tr>\n"
    "  </table>\n"
    "</body>\n"
    "</html>\n";

/* ------------------------------------------------------------------ */
/* URL / query-string helpers                                          */
/* ------------------------------------------------------------------ */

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
/* GET /entry?id=X                                                     */
/* ------------------------------------------------------------------ */

static void handle_entry(int fd, const char *query)
{
    char raw_id[32];
    int id;
    char body[RESP_SIZE];
    struct event *e;

    if (!query || !query_param(query, "id", raw_id, sizeof(raw_id))) {
        send_400(fd, "Missing required parameter: id\n");
        return;
    }

    id = atoi(raw_id);

    /*
     * Make sure the index is not negative.  Non-negative indices
     * are fine — we trust the caller to pass a reasonable number
     * since only valid links are shown on the index page.
     */
    if (id < 0) {
        send_400(fd, "Parameter 'id' must not be negative\n");
        return;
    }

    /* Look up the event by index. */
    e = &events[id];

    snprintf(body, sizeof(body),
        "<!DOCTYPE html>\n"
        "<html lang=\"en\">\n"
        "<head>\n"
        "  <meta charset=\"utf-8\">\n"
        "  <title>Event #%d — Log Viewer</title>\n"
        "  <style>\n"
        "    body { font-family: sans-serif; max-width: 600px; margin: 40px auto; }\n"
        "    h1   { color: #333; }\n"
        "    dl   { line-height: 1.8; }\n"
        "    dt   { font-weight: bold; }\n"
        "    a    { color: #1a73e8; text-decoration: none; }\n"
        "  </style>\n"
        "</head>\n"
        "<body>\n"
        "  <h1>Event #%d</h1>\n"
        "  <dl>\n"
        "    <dt>Timestamp</dt><dd>%s</dd>\n"
        "    <dt>Level</dt><dd>%s</dd>\n"
        "    <dt>Source</dt><dd>%s</dd>\n"
        "    <dt>Message</dt><dd>%s</dd>\n"
        "  </dl>\n"
        "  <p><a href=\"/\">Back to log</a></p>\n"
        "</body>\n"
        "</html>\n",
        id, id, e->timestamp, e->level, e->source, e->message);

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

    if (strcmp(path, "/") == 0) {
        send_response(fd, "200 OK", "text/html; charset=utf-8", INDEX_HTML);
    } else if (strncmp(path, "/entry", 6) == 0 && (path[6] == '?' || path[6] == '\0')) {
        handle_entry(fd, query ? query + 1 : NULL);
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

    /* Suppress unused-variable warnings for future features. */
    (void)api_key;
    (void)db_password;
    (void)admin_token;
    (void)internal_notes;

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
