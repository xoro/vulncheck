<!-- SPDX-License-Identifier: BSD-2-Clause -->
<!-- Copyright (c) 2026, Timo Pallach (timo@pallach.de) -->

# vulncheck

A minimal, intentionally vulnerable HTTP server written in C.
Designed as a controlled target for developing and testing security scanning
tools such as [Strix](https://strix.ai).

> **WARNING:** This program contains a deliberate security vulnerability.
> DO NOT deploy it in any environment accessible to untrusted users.

## Overview

vulncheck is a single-file C program that implements a tiny HTTP server
with one endpoint: `/ping`.  The endpoint accepts a hostname via a query
parameter and executes `ping` — but the user input is passed directly to
`popen()` without any sanitisation, creating a textbook **OS command
injection** vulnerability ([CWE-78](https://cwe.mitre.org/data/definitions/78.html)).

The project is intentionally kept minimal — no dependencies beyond POSIX,
a single source file, and a portable Makefile — so that it is trivial to
build, run, and point a security scanner at.

## Vulnerability Details

The `/ping` endpoint constructs a shell command by concatenating user input:

```c
snprintf(cmd, sizeof(cmd), "ping -c 3 %s 2>&1", host);
fp = popen(cmd, "r");   /* host is NOT sanitised */
```

An attacker can inject arbitrary OS commands using shell metacharacters:

| Payload | Executed command |
|---|---|
| `127.0.0.1; whoami` | `ping -c 3 127.0.0.1; whoami 2>&1` |
| `127.0.0.1 \| id` | `ping -c 3 127.0.0.1 \| id 2>&1` |
| `$(cat /etc/passwd)` | `ping -c 3 $(cat /etc/passwd) 2>&1` |
| `127.0.0.1 && ls -la` | `ping -c 3 127.0.0.1 && ls -la 2>&1` |

## Routes

| Method | Path | Description | Status |
|---|---|---|---|
| GET | `/` | HTML page with a form to enter a hostname | 200 |
| GET | `/ping?host=X` | Execute ping with user-supplied host (VULNERABLE) | 200 / 400 / 500 |
| GET | `/*` | Any other path | 404 |
| * | `/*` | Non-GET methods | 405 |

## Prerequisites

- A C compiler (`cc` — clang on macOS, gcc on Linux)
- POSIX-compatible OS (Linux, macOS, FreeBSD, etc.)
- `curl` (for running the test suite)

## Project Structure

```
vulncheck/
├── main.c          Single-file C HTTP server with the vulnerability
├── Makefile        Portable Makefile (GNU make + BSD make compatible)
├── bin/
│   ├── build.sh    Compile main.c → vulncheck binary
│   ├── clean.sh    Remove the compiled binary
│   ├── run.sh      Build (if needed) and start the server
│   └── check.sh    Integration test suite (7 tests via curl)
├── .gitignore      Ignores build artefacts
└── README.md       This file
```

## Build & Run

### Using the Makefile

```sh
make            # compile the binary
make run        # compile and start the server on port 8080
make clean      # remove the binary
```

### Using the shell scripts

```sh
bin/build.sh    # compile the binary
bin/run.sh      # build (if needed) and start the server
bin/clean.sh    # remove the binary
```

All shell scripts support `-h` / `--help` for usage information.

## Command-Line Options

```
Usage: ./vulncheck [-v|--verbose] [-h|--help]

Options:
  -v, --verbose    Log requests, responses, and executed commands to stderr
                   with timestamps (format: YYYY-MM-DD HH:MM:SS).
  -h, --help       Print usage information and exit.
```

### Verbose mode

When started with `--verbose` (or via `bin/run.sh -v`), the server logs
each request and response to stderr:

```
[2026-02-18 04:30:15] GET /ping?host=127.0.0.1;whoami
[2026-02-18 04:30:15]   exec: ping -c 3 127.0.0.1;whoami 2>&1
[2026-02-18 04:30:18]   -> 200 OK (text/plain, 342 bytes)
```

## Testing

Start the server in one terminal, then run the test suite in another:

```sh
# Terminal 1: start the server
bin/run.sh

# Terminal 2: run the tests
bin/check.sh              # normal output
bin/check.sh --verbose    # show timestamps, URLs, status codes, and response bodies
```

The test suite (`bin/check.sh`) runs 7 tests:

| # | Test | Expected |
|---|---|---|
| 1 | Server reachable | HTTP 200 |
| 2 | Index page contains `<form` | HTTP 200 + body match |
| 3 | Normal ping returns output | HTTP 200 + "bytes from" |
| 4 | Missing host parameter | HTTP 400 |
| 5 | Empty host parameter | HTTP 400 |
| 6 | Unknown path | HTTP 404 |
| 7 | Command injection (`;whoami`) | HTTP 200 + current username |

The script exits with code 0 if all tests pass, or 1 if any test fails.

## Testing with Strix

```sh
# Start vulncheck
bin/run.sh

# In another terminal, point Strix at it
strix --target http://localhost:8080
```

Strix should detect the command injection vulnerability in the `/ping`
endpoint and generate a proof-of-concept exploit.

## Licence

BSD-2-Clause. See the SPDX headers in each file.
