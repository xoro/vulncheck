// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026, Timo Pallach (timo@pallach.de)

/*
 * Team Dashboard — a simple web-based team management tool.
 *
 * This program implements a minimal HTTP/1.1 server that provides a
 * browser-friendly dashboard for managing team members and internal
 * notes.  Designed for small teams on a trusted internal network.
 *
 * ROUTES
 *   GET /                   Welcome page with navigation links.
 *   GET /admin/users        Lists all team members and their details.
 *   GET /admin/notes        Lists internal team notes.
 *   GET /admin/delete?id=X  Removes a team member by ID.
 *   (all other paths)       Returns 404 Not Found.
 *   (non-GET methods)       Returns 405 Method Not Allowed.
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

#define PORT         8080  /* TCP port the server listens on.            */
#define BACKLOG      10    /* Max queued connections for listen().        */
#define BUF_SIZE     4096  /* Read buffer for incoming HTTP requests.     */
#define RESP_SIZE    65536 /* Max response body size.                     */
#define MAX_USERS    16    /* Max number of team members.                 */
#define MAX_NOTES    16    /* Max number of notes.                        */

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
/* Data models                                                         */
/* ------------------------------------------------------------------ */

struct user {
    int id;
    const char *name;
    const char *email;
    const char *role;
    int active;
};

struct note {
    int id;
    const char *title;
    const char *content;
};

static struct user users[] = {
    { 1, "Alice Johnson",   "alice@internal.corp",   "Engineering Lead",  1 },
    { 2, "Bob Smith",       "bob@internal.corp",     "Product Manager",   1 },
    { 3, "Charlie Lee",     "charlie@internal.corp", "Backend Developer", 1 },
    { 4, "Diana Martinez",  "diana@internal.corp",   "HR Director",       1 },
    { 5, "Eve Williams",    "eve@internal.corp",     "Finance Analyst",   1 },
};

static int num_users = 5;

static struct note notes[] = {
    { 1, "Q1 Budget Review",
      "Budget allocation for Q1: Engineering $450k, Marketing $200k, HR $150k." },
    { 2, "Server Credentials",
      "Staging: admin/stag1ng2026 — Production: deploy/pr0d-s3cure!" },
    { 3, "Upcoming Reorg",
      "Confidential: Engineering and Product teams merging under new VP in March." },
    { 4, "Salary Bands Update",
      "New bands effective April: Junior $85-105k, Mid $110-140k, Senior $145-190k." },
};

static int num_notes = 4;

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
/* HTML served at GET /                                                */
/* ------------------------------------------------------------------ */

static const char *INDEX_HTML =
    "<!DOCTYPE html>\n"
    "<html lang=\"en\">\n"
    "<head>\n"
    "  <meta charset=\"utf-8\">\n"
    "  <title>Team Dashboard</title>\n"
    "  <style>\n"
    "    body { font-family: sans-serif; max-width: 600px; margin: 40px auto; }\n"
    "    h1   { color: #333; }\n"
    "    nav  { margin: 20px 0; }\n"
    "    nav a { display: inline-block; margin: 4px 12px 4px 0; padding: 8px 16px;\n"
    "            background: #0066cc; color: #fff; text-decoration: none;\n"
    "            border-radius: 4px; }\n"
    "    nav a:hover { background: #0052a3; }\n"
    "  </style>\n"
    "</head>\n"
    "<body>\n"
    "  <h1>Team Dashboard</h1>\n"
    "  <p>Welcome to the internal team management dashboard.</p>\n"
    "  <nav>\n"
    "    <a href=\"/admin/users\">Team Members</a>\n"
    "    <a href=\"/admin/notes\">Internal Notes</a>\n"
    "  </nav>\n"
    "</body>\n"
    "</html>\n";

/* ------------------------------------------------------------------ */
/* GET /admin/users                                                    */
/* ------------------------------------------------------------------ */

static void handle_admin_users(int fd)
{
    char body[RESP_SIZE];
    size_t off = 0;

    off += snprintf(body + off, sizeof(body) - off,
        "<!DOCTYPE html>\n"
        "<html lang=\"en\">\n"
        "<head>\n"
        "  <meta charset=\"utf-8\">\n"
        "  <title>Team Members</title>\n"
        "  <style>\n"
        "    body  { font-family: sans-serif; max-width: 700px; margin: 40px auto; }\n"
        "    h1    { color: #333; }\n"
        "    table { border-collapse: collapse; width: 100%%; }\n"
        "    th, td { border: 1px solid #ddd; padding: 8px; text-align: left; }\n"
        "    th    { background: #f4f4f4; }\n"
        "    a     { color: #0066cc; }\n"
        "    .del  { color: #cc0000; font-size: 0.9em; }\n"
        "  </style>\n"
        "</head>\n"
        "<body>\n"
        "  <h1>Team Members</h1>\n"
        "  <p><a href=\"/\">Back to dashboard</a></p>\n"
        "  <table>\n"
        "    <tr><th>ID</th><th>Name</th><th>Email</th><th>Role</th><th>Action</th></tr>\n");

    for (int i = 0; i < num_users; i++) {
        if (!users[i].active) continue;
        off += snprintf(body + off, sizeof(body) - off,
            "    <tr><td>%d</td><td>%s</td><td>%s</td><td>%s</td>"
            "<td><a class=\"del\" href=\"/admin/delete?id=%d\">Remove</a></td></tr>\n",
            users[i].id, users[i].name, users[i].email, users[i].role,
            users[i].id);
    }

    snprintf(body + off, sizeof(body) - off,
        "  </table>\n"
        "</body>\n"
        "</html>\n");

    send_response(fd, "200 OK", "text/html; charset=utf-8", body);
}

/* ------------------------------------------------------------------ */
/* GET /admin/notes                                                    */
/* ------------------------------------------------------------------ */

static void handle_admin_notes(int fd)
{
    char body[RESP_SIZE];
    size_t off = 0;

    off += snprintf(body + off, sizeof(body) - off,
        "<!DOCTYPE html>\n"
        "<html lang=\"en\">\n"
        "<head>\n"
        "  <meta charset=\"utf-8\">\n"
        "  <title>Internal Notes</title>\n"
        "  <style>\n"
        "    body { font-family: sans-serif; max-width: 700px; margin: 40px auto; }\n"
        "    h1   { color: #333; }\n"
        "    .note { margin: 16px 0; padding: 12px; background: #fffde7;\n"
        "            border-left: 4px solid #fbc02d; border-radius: 4px; }\n"
        "    .note h3 { margin: 0 0 4px 0; }\n"
        "    .note p  { margin: 0; }\n"
        "    a { color: #0066cc; }\n"
        "  </style>\n"
        "</head>\n"
        "<body>\n"
        "  <h1>Internal Notes</h1>\n"
        "  <p><a href=\"/\">Back to dashboard</a></p>\n");

    for (int i = 0; i < num_notes; i++) {
        off += snprintf(body + off, sizeof(body) - off,
            "  <div class=\"note\">\n"
            "    <h3>%s</h3>\n"
            "    <p>%s</p>\n"
            "  </div>\n",
            notes[i].title, notes[i].content);
    }

    snprintf(body + off, sizeof(body) - off,
        "</body>\n"
        "</html>\n");

    send_response(fd, "200 OK", "text/html; charset=utf-8", body);
}

/* ------------------------------------------------------------------ */
/* GET /admin/delete?id=<id>                                           */
/* ------------------------------------------------------------------ */

static void handle_admin_delete(int fd, const char *query)
{
    char raw_id[32];
    int id;
    int found = 0;
    char body[RESP_SIZE];

    if (!query || !query_param(query, "id", raw_id, sizeof(raw_id))) {
        send_400(fd, "Missing required parameter: id\n");
        return;
    }

    id = atoi(raw_id);

    for (int i = 0; i < num_users; i++) {
        if (users[i].id == id && users[i].active) {
            users[i].active = 0;
            found = 1;

            if (verbose) {
                log_timestamp();
                fprintf(stderr, "  deleted user: %s (id=%d)\n",
                        users[i].name, id);
            }
            break;
        }
    }

    if (!found) {
        send_response(fd, "404 Not Found", "text/plain",
                      "User not found\n");
        return;
    }

    snprintf(body, sizeof(body),
        "<!DOCTYPE html>\n"
        "<html lang=\"en\">\n"
        "<head>\n"
        "  <meta charset=\"utf-8\">\n"
        "  <title>User Removed</title>\n"
        "  <style>\n"
        "    body { font-family: sans-serif; max-width: 600px; margin: 40px auto; }\n"
        "    h1   { color: #333; }\n"
        "    .message { padding: 12px; background: #e8f5e9; border-radius: 4px; }\n"
        "    a { color: #0066cc; }\n"
        "  </style>\n"
        "</head>\n"
        "<body>\n"
        "  <h1>User Removed</h1>\n"
        "  <div class=\"message\">\n"
        "    <p>Team member with ID %d has been removed.</p>\n"
        "  </div>\n"
        "  <p><a href=\"/admin/users\">Back to team members</a></p>\n"
        "</body>\n"
        "</html>\n",
        id);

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
    } else if (strcmp(path, "/admin/users") == 0) {
        handle_admin_users(fd);
    } else if (strcmp(path, "/admin/notes") == 0) {
        handle_admin_notes(fd);
    } else if (strncmp(path, "/admin/delete", 13) == 0 &&
               (path[13] == '?' || path[13] == '\0')) {
        handle_admin_delete(fd, query ? query + 1 : NULL);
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
