// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026, Timo Pallach (timo@pallach.de)

/*
 * Employee Directory — a simple web-based employee lookup tool.
 *
 * This program implements a minimal HTTP/1.1 server that provides a
 * browser-friendly interface for searching an employee directory.
 * Employee records are stored in an in-memory SQLite database that
 * is seeded with sample data on startup.
 *
 * ROUTES
 *   GET /               HTML page with a search form.
 *   GET /user?name=X    Queries the database for employees matching
 *                       the given name and returns results as HTML.
 *   (all other paths)   Returns 404 Not Found.
 *   (non-GET methods)   Returns 405 Method Not Allowed.
 *
 * COMMAND-LINE OPTIONS
 *   -v, --verbose   Log each request and response to stderr
 *                   with timestamps.
 *   -h, --help      Print usage information and exit.
 *
 * BUILD
 *   cc -Wall -Wextra -O2 -o a.out main.c -lsqlite3
 *
 * DEPENDENCIES
 *   - POSIX (sockets, getopt_long)
 *   - SQLite3 (libsqlite3, available by default on macOS;
 *     on Debian/Ubuntu install libsqlite3-dev)
 */

#include <arpa/inet.h>    /* inet_ntoa, sockaddr_in           */
#include <getopt.h>       /* getopt_long, struct option        */
#include <netinet/in.h>   /* INADDR_ANY, htons                */
#include <signal.h>       /* signal, SIG_IGN, SIGPIPE          */
#include <sqlite3.h>      /* sqlite3_open, sqlite3_exec        */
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
static sqlite3 *db = NULL;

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
/* Database initialisation                                             */
/* ------------------------------------------------------------------ */

/*
 * init_database - Create and seed the in-memory employee database.
 *
 * Creates a "users" table and populates it with sample employee
 * records for demonstration purposes.
 */
static int init_database(void)
{
    const char *create_sql =
        "CREATE TABLE users ("
        "  id    INTEGER PRIMARY KEY,"
        "  name  TEXT NOT NULL,"
        "  email TEXT NOT NULL,"
        "  role  TEXT NOT NULL"
        ");";

    const char *seed_sql =
        "INSERT INTO users (name, email, role) VALUES "
        "('Alice Johnson',  'alice@example.com',  'Engineering');"
        "INSERT INTO users (name, email, role) VALUES "
        "('Bob Smith',      'bob@example.com',    'Marketing');"
        "INSERT INTO users (name, email, role) VALUES "
        "('Charlie Lee',    'charlie@example.com', 'Engineering');"
        "INSERT INTO users (name, email, role) VALUES "
        "('Diana Martinez', 'diana@example.com',   'HR');"
        "INSERT INTO users (name, email, role) VALUES "
        "('Eve Williams',   'eve@example.com',     'Finance');";

    char *err = NULL;

    if (sqlite3_open(":memory:", &db) != SQLITE_OK) {
        fprintf(stderr, "Failed to open database: %s\n", sqlite3_errmsg(db));
        return -1;
    }

    if (sqlite3_exec(db, create_sql, NULL, NULL, &err) != SQLITE_OK) {
        fprintf(stderr, "Failed to create table: %s\n", err);
        sqlite3_free(err);
        return -1;
    }

    if (sqlite3_exec(db, seed_sql, NULL, NULL, &err) != SQLITE_OK) {
        fprintf(stderr, "Failed to seed data: %s\n", err);
        sqlite3_free(err);
        return -1;
    }

    return 0;
}

/* ------------------------------------------------------------------ */
/* HTML served at GET /                                                */
/* ------------------------------------------------------------------ */

static const char *INDEX_HTML =
    "<!DOCTYPE html>\n"
    "<html lang=\"en\">\n"
    "<head>\n"
    "  <meta charset=\"utf-8\">\n"
    "  <title>Employee Directory</title>\n"
    "  <style>\n"
    "    body { font-family: sans-serif; max-width: 600px; margin: 40px auto; }\n"
    "    h1   { color: #333; }\n"
    "    form { margin: 20px 0; }\n"
    "    input[type=text] { padding: 8px; width: 300px; }\n"
    "    button { padding: 8px 16px; cursor: pointer; }\n"
    "  </style>\n"
    "</head>\n"
    "<body>\n"
    "  <h1>Employee Directory</h1>\n"
    "  <p>Look up an employee by name:</p>\n"
    "  <form action=\"/user\" method=\"get\">\n"
    "    <input type=\"text\" name=\"name\" placeholder=\"e.g. Alice\">\n"
    "    <button type=\"submit\">Search</button>\n"
    "  </form>\n"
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
/* Query result collector                                              */
/* ------------------------------------------------------------------ */

struct result_ctx {
    char *buf;
    size_t size;
    size_t off;
    int count;
};

/*
 * result_callback - Called by sqlite3_exec() for each result row.
 *
 * Formats each row as an HTML table row and appends it to the
 * result buffer.
 */
static int result_callback(void *data, int ncols, char **values, char **columns)
{
    struct result_ctx *ctx = (struct result_ctx *)data;

    ctx->off += snprintf(ctx->buf + ctx->off, ctx->size - ctx->off,
        "    <tr>");

    for (int i = 0; i < ncols; i++) {
        ctx->off += snprintf(ctx->buf + ctx->off, ctx->size - ctx->off,
            "<td>%s</td>", values[i] ? values[i] : "NULL");
    }

    ctx->off += snprintf(ctx->buf + ctx->off, ctx->size - ctx->off,
        "</tr>\n");

    ctx->count++;
    (void)columns;
    return 0;
}

/* ------------------------------------------------------------------ */
/* GET /user?name=<name>                                               */
/* ------------------------------------------------------------------ */

static void handle_user(int fd, const char *query)
{
    char raw_name[256];
    char name[256];
    char sql[512];
    char body[RESP_SIZE];
    size_t off = 0;
    char *err = NULL;

    if (!query || !query_param(query, "name", raw_name, sizeof(raw_name))) {
        send_400(fd, "Missing required parameter: name\n");
        return;
    }

    url_decode(name, raw_name, sizeof(name));

    if (strlen(name) == 0) {
        send_400(fd, "Parameter 'name' must not be empty\n");
        return;
    }

    /* Build the query with the user-supplied name. */
    snprintf(sql, sizeof(sql),
             "SELECT id, name, email, role FROM users WHERE name='%s'", name);

    if (verbose) {
        log_timestamp();
        fprintf(stderr, "  query: %s\n", sql);
    }

    /* Build the HTML results page. */
    off += snprintf(body + off, sizeof(body) - off,
        "<!DOCTYPE html>\n"
        "<html lang=\"en\">\n"
        "<head>\n"
        "  <meta charset=\"utf-8\">\n"
        "  <title>Search Results</title>\n"
        "  <style>\n"
        "    body  { font-family: sans-serif; max-width: 600px; margin: 40px auto; }\n"
        "    h1    { color: #333; }\n"
        "    table { border-collapse: collapse; width: 100%%; }\n"
        "    th, td { border: 1px solid #ddd; padding: 8px; text-align: left; }\n"
        "    th    { background: #f4f4f4; }\n"
        "    a     { color: #0066cc; }\n"
        "  </style>\n"
        "</head>\n"
        "<body>\n"
        "  <h1>Employee Directory</h1>\n"
        "  <p>Results for: <strong>%s</strong></p>\n"
        "  <p><a href=\"/\">Back to search</a></p>\n"
        "  <table>\n"
        "    <tr><th>ID</th><th>Name</th><th>Email</th><th>Role</th></tr>\n",
        name);

    struct result_ctx ctx = { body, sizeof(body), off, 0 };

    if (sqlite3_exec(db, sql, result_callback, &ctx, &err) != SQLITE_OK) {
        if (verbose) {
            log_timestamp();
            fprintf(stderr, "  SQL error: %s\n", err);
        }
        /* Show the error to the user so they know the query failed. */
        snprintf(body, sizeof(body),
            "<!DOCTYPE html><html><body>"
            "<h1>Query Error</h1><p>%s</p>"
            "<p><a href=\"/\">Back</a></p>"
            "</body></html>\n", err);
        sqlite3_free(err);
        send_response(fd, "500 Internal Server Error",
                      "text/html; charset=utf-8", body);
        return;
    }

    off = ctx.off;

    off += snprintf(body + off, sizeof(body) - off,
        "  </table>\n");

    if (ctx.count == 0) {
        off += snprintf(body + off, sizeof(body) - off,
            "  <p>No employees found.</p>\n");
    } else {
        off += snprintf(body + off, sizeof(body) - off,
            "  <p>%d employee(s) found.</p>\n", ctx.count);
    }

    snprintf(body + off, sizeof(body) - off,
        "</body>\n"
        "</html>\n");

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

    if (strncmp(path, "/user", 5) == 0 && (path[5] == '?' || path[5] == '\0')) {
        handle_user(fd, query ? query + 1 : NULL);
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

    /* Set up the employee database. */
    if (init_database() < 0) {
        fprintf(stderr, "Failed to initialise database\n");
        return 1;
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

    sqlite3_close(db);
    close(server_fd);
    return 0;
}
