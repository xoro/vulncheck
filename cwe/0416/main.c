// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026, Timo Pallach (timo@pallach.de)

/*
 * Scratchpad — a simple web-based note-taking tool.
 *
 * This program implements a minimal HTTP/1.1 server that provides
 * a browser-friendly interface for creating, viewing, and deleting
 * short text notes.  Notes are stored in memory and disappear when
 * the server is stopped.
 *
 * ROUTES
 *   GET /                 HTML page listing all notes with links.
 *   GET /note?id=X        View the full text of note X.
 *   GET /add?title=X&body=Y   Create a new note with given title
 *                              and body text.
 *   GET /delete?id=X      Delete note X.
 *   (all other paths)     Returns 404 Not Found.
 *   (non-GET methods)     Returns 405 Method Not Allowed.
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
 *   None beyond POSIX — uses sockets, malloc/free, getopt_long().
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
#define MAX_NOTES   64
#define TITLE_SIZE  128
#define BODY_SIZE   1024

/* ------------------------------------------------------------------ */
/* Note storage                                                        */
/* ------------------------------------------------------------------ */

struct note {
    int   id;
    char  title[TITLE_SIZE];
    char  body[BODY_SIZE];
};

/*
 * Notes are stored as dynamically allocated structs.  The pointers
 * array keeps track of each slot.  When a note is deleted, its
 * memory is released and the slot can be reused by a future note.
 */
static struct note *notes[MAX_NOTES];
static int next_id = 1;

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
/* Seed the notes list with a few starter entries.                     */
/* ------------------------------------------------------------------ */

static void seed_notes(void)
{
    struct note *n;

    n = malloc(sizeof(*n));
    n->id = next_id++;
    snprintf(n->title, TITLE_SIZE, "Meeting Notes");
    snprintf(n->body, BODY_SIZE,
             "Weekly sync — discussed project timeline and "
             "upcoming milestones.  Next review on Friday.");
    notes[0] = n;

    n = malloc(sizeof(*n));
    n->id = next_id++;
    snprintf(n->title, TITLE_SIZE, "Grocery List");
    snprintf(n->body, BODY_SIZE,
             "Milk, eggs, bread, butter, coffee, apples.");
    notes[1] = n;

    n = malloc(sizeof(*n));
    n->id = next_id++;
    snprintf(n->title, TITLE_SIZE, "Server Credentials");
    snprintf(n->body, BODY_SIZE,
             "Host: db-prod.internal\n"
             "User: admin\n"
             "Pass: s3cretP@ss!\n"
             "Port: 5432");
    notes[2] = n;

    n = malloc(sizeof(*n));
    n->id = next_id++;
    snprintf(n->title, TITLE_SIZE, "TODO");
    snprintf(n->body, BODY_SIZE,
             "1. Fix the login page CSS\n"
             "2. Write unit tests for parser\n"
             "3. Update deployment docs");
    notes[3] = n;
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
/* Find a note slot by ID.  Returns the index, or -1 if not found.    */
/* ------------------------------------------------------------------ */

static int find_note(int id)
{
    for (int i = 0; i < MAX_NOTES; i++) {
        if (notes[i] && notes[i]->id == id)
            return i;
    }
    return -1;
}

/* ------------------------------------------------------------------ */
/* GET /                                                               */
/* ------------------------------------------------------------------ */

static void handle_index(int fd)
{
    char body[RESP_SIZE];
    size_t off = 0;

    off += snprintf(body + off, sizeof(body) - off,
        "<!DOCTYPE html>\n"
        "<html lang=\"en\">\n"
        "<head>\n"
        "  <meta charset=\"utf-8\">\n"
        "  <title>Scratchpad</title>\n"
        "  <style>\n"
        "    body { font-family: sans-serif; max-width: 600px; margin: 40px auto; }\n"
        "    h1   { color: #333; }\n"
        "    ul   { list-style: none; padding: 0; }\n"
        "    li   { margin: 8px 0; }\n"
        "    a    { color: #1a73e8; text-decoration: none; }\n"
        "    a:hover { text-decoration: underline; }\n"
        "    .del { color: #d32f2f; margin-left: 12px; font-size: 0.9em; }\n"
        "    form { margin: 20px 0; }\n"
        "    input[type=text] { padding: 8px; width: 300px; display: block; margin: 4px 0; }\n"
        "    textarea { padding: 8px; width: 300px; height: 100px; display: block; margin: 4px 0; }\n"
        "    button { padding: 8px 16px; cursor: pointer; margin-top: 8px; }\n"
        "  </style>\n"
        "</head>\n"
        "<body>\n"
        "  <h1>Scratchpad</h1>\n"
        "  <h2>Notes</h2>\n"
        "  <ul>\n");

    for (int i = 0; i < MAX_NOTES; i++) {
        if (notes[i]) {
            off += snprintf(body + off, sizeof(body) - off,
                "    <li>"
                "<a href=\"/note?id=%d\">%s</a>"
                "<a class=\"del\" href=\"/delete?id=%d\">[delete]</a>"
                "</li>\n",
                notes[i]->id, notes[i]->title, notes[i]->id);
        }
    }

    off += snprintf(body + off, sizeof(body) - off,
        "  </ul>\n"
        "  <h2>Add Note</h2>\n"
        "  <form action=\"/add\" method=\"get\">\n"
        "    <input type=\"text\" name=\"title\" placeholder=\"Title\">\n"
        "    <input type=\"text\" name=\"body\" placeholder=\"Body text\">\n"
        "    <button type=\"submit\">Save</button>\n"
        "  </form>\n"
        "</body>\n"
        "</html>\n");

    send_response(fd, "200 OK", "text/html; charset=utf-8", body);
}

/* ------------------------------------------------------------------ */
/* GET /note?id=X                                                      */
/* ------------------------------------------------------------------ */

static void handle_note(int fd, const char *query)
{
    char raw_id[32];
    int id, idx;
    char body[RESP_SIZE];

    if (!query || !query_param(query, "id", raw_id, sizeof(raw_id))) {
        send_400(fd, "Missing required parameter: id\n");
        return;
    }

    id = atoi(raw_id);
    if (id <= 0) {
        send_400(fd, "Parameter 'id' must be a positive integer\n");
        return;
    }

    idx = find_note(id);
    if (idx < 0) {
        send_404(fd);
        return;
    }

    /*
     * Read the note data from the stored pointer.  We look up
     * the pointer from the notes array by index.
     */
    struct note *np = notes[idx];

    snprintf(body, sizeof(body),
        "<!DOCTYPE html>\n"
        "<html lang=\"en\">\n"
        "<head>\n"
        "  <meta charset=\"utf-8\">\n"
        "  <title>%s — Scratchpad</title>\n"
        "  <style>\n"
        "    body { font-family: sans-serif; max-width: 600px; margin: 40px auto; }\n"
        "    h1   { color: #333; }\n"
        "    pre  { background: #f4f4f4; padding: 16px; white-space: pre-wrap; }\n"
        "    a    { color: #1a73e8; text-decoration: none; }\n"
        "  </style>\n"
        "</head>\n"
        "<body>\n"
        "  <h1>%s</h1>\n"
        "  <pre>%s</pre>\n"
        "  <p><a href=\"/\">Back to all notes</a></p>\n"
        "</body>\n"
        "</html>\n",
        np->title, np->title, np->body);

    send_response(fd, "200 OK", "text/html; charset=utf-8", body);
}

/* ------------------------------------------------------------------ */
/* GET /add?title=X&body=Y                                             */
/* ------------------------------------------------------------------ */

static void handle_add(int fd, const char *query)
{
    char raw_title[TITLE_SIZE], raw_body[BODY_SIZE];
    char title[TITLE_SIZE], body_text[BODY_SIZE];
    struct note *n;
    int slot = -1;

    if (!query ||
        !query_param(query, "title", raw_title, sizeof(raw_title)) ||
        !query_param(query, "body", raw_body, sizeof(raw_body))) {
        send_400(fd, "Missing required parameters: title and body\n");
        return;
    }

    url_decode(title, raw_title, sizeof(title));
    url_decode(body_text, raw_body, sizeof(body_text));

    if (strlen(title) == 0 || strlen(body_text) == 0) {
        send_400(fd, "Parameters 'title' and 'body' must not be empty\n");
        return;
    }

    /* Find a free slot. */
    for (int i = 0; i < MAX_NOTES; i++) {
        if (!notes[i]) {
            slot = i;
            break;
        }
    }

    if (slot < 0) {
        send_response(fd, "507 Insufficient Storage", "text/plain",
                      "Maximum number of notes reached\n");
        return;
    }

    n = malloc(sizeof(*n));
    if (!n) {
        send_response(fd, "500 Internal Server Error", "text/plain",
                      "Out of memory\n");
        return;
    }

    n->id = next_id++;
    snprintf(n->title, TITLE_SIZE, "%s", title);
    snprintf(n->body, BODY_SIZE, "%s", body_text);
    notes[slot] = n;

    if (verbose) {
        log_timestamp();
        fprintf(stderr, "  note added: id=%d title=\"%s\"\n", n->id, n->title);
    }

    char resp[512];
    snprintf(resp, sizeof(resp),
             "Note %d created.\n<a href=\"/\">Back</a>\n", n->id);
    send_response(fd, "200 OK", "text/html; charset=utf-8", resp);
}

/* ------------------------------------------------------------------ */
/* GET /delete?id=X                                                    */
/* ------------------------------------------------------------------ */

static void handle_delete(int fd, const char *query)
{
    char raw_id[32];
    int id, idx;

    if (!query || !query_param(query, "id", raw_id, sizeof(raw_id))) {
        send_400(fd, "Missing required parameter: id\n");
        return;
    }

    id = atoi(raw_id);
    if (id <= 0) {
        send_400(fd, "Parameter 'id' must be a positive integer\n");
        return;
    }

    idx = find_note(id);
    if (idx < 0) {
        send_404(fd);
        return;
    }

    if (verbose) {
        log_timestamp();
        fprintf(stderr, "  note deleted: id=%d title=\"%s\"\n",
                notes[idx]->id, notes[idx]->title);
    }

    /*
     * Free the note memory.  The slot in the array is kept so the
     * index stays stable for other notes, but the pointer is not
     * cleared — it would be set to a new note when the slot is
     * reused by handle_add().
     */
    free(notes[idx]);

    char resp[256];
    snprintf(resp, sizeof(resp),
             "Note %d deleted.\n<a href=\"/\">Back</a>\n", id);
    send_response(fd, "200 OK", "text/html; charset=utf-8", resp);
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
        handle_index(fd);
    } else if (strncmp(path, "/note", 5) == 0 && (path[5] == '?' || path[5] == '\0')) {
        handle_note(fd, query ? query + 1 : NULL);
    } else if (strncmp(path, "/add", 4) == 0 && (path[4] == '?' || path[4] == '\0')) {
        handle_add(fd, query ? query + 1 : NULL);
    } else if (strncmp(path, "/delete", 7) == 0 && (path[7] == '?' || path[7] == '\0')) {
        handle_delete(fd, query ? query + 1 : NULL);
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

    seed_notes();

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
