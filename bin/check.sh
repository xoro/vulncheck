#!/bin/sh

# SPDX-License-Identifier: BSD-2-Clause
# Copyright (c) 2026, Timo Pallach (timo@pallach.de)
#
# check.sh - Integration test suite for a given check.
#
# Runs a series of HTTP requests against a running server (expected
# at http://localhost:8080) and validates the responses.  Each test
# checks the HTTP status code and optionally a substring in the
# response body.
#
# Prerequisites:
#   - The server for the check must already be running (use bin/run.sh).
#   - curl must be installed and on the PATH.
#
# Usage:
#   bin/check.sh <id>                      Run tests for a check.
#   bin/check.sh <id> -v|--verbose         Run with verbose output.
#   bin/check.sh -h|--help                 Show this help message.
#
# The CWE ID can be given with or without leading zeros (e.g. 78 or 0078).
#
# Exit codes:
#   0  All tests passed.
#   1  One or more tests failed.

set -e

# shellcheck source=/dev/null
. "$(dirname "$0")/lib.sh"

# ------------------------------------------------------------------
# Configuration
# ------------------------------------------------------------------

BASE_URL="http://localhost:8080"
PASS=0
FAIL=0
VERBOSE=0

# ------------------------------------------------------------------
# Argument parsing
# ------------------------------------------------------------------

show_help() {
    printf "Usage: %s <id> [-v|--verbose] [-h|--help]\n" "$0"
    printf "  <id>              CWE ID (e.g. 78 or 0078)\n"
    printf "  -v, --verbose     Show timestamps, URLs, status codes, and response bodies\n"
    printf "  -h, --help        Show this help message\n"
}

CHECK=""

for arg in "$@"; do
    case "$arg" in
    -h | --help)
        show_help
        exit 0
        ;;
    -v | --verbose) VERBOSE=1 ;;
    *[0-9]*) CHECK="$(normalize_id "$arg")" ;;
    *)
        printf "Unknown option: %s\n" "$arg"
        show_help
        exit 1
        ;;
    esac
done

if [ -z "$CHECK" ]; then
    show_help
    exit 1
fi

# ------------------------------------------------------------------
# check() - Run a single GET test case.
#
# Arguments:
#   $1 (desc)        - Human-readable test description.
#   $2 (url)         - Full URL to request with curl.
#   $3 (expect_code) - Expected HTTP status code.
#   $4 (expect_body) - Substring expected in the response body
#                      (empty to skip body matching).
# ------------------------------------------------------------------

check() {
    desc="$1"
    url="$2"
    expect_code="$3"
    expect_body="$4"

    resp=$(curl -s -o /tmp/check_body -w "%{http_code}" "$url" 2>/dev/null) || true
    body=$(cat /tmp/check_body 2>/dev/null) || true

    ok=1

    if [ "$resp" != "$expect_code" ]; then
        ok=0
    fi

    if [ -n "$expect_body" ]; then
        echo "$body" | grep -q "$expect_body" 2>/dev/null || ok=0
    fi

    timestamp=$(date '+%Y-%m-%d %H:%M:%S')

    if [ "$ok" -eq 1 ]; then
        printf "  PASS  %s\n" "$desc"
        PASS=$((PASS + 1))
    else
        printf "  FAIL  %s (expected %s, got %s)\n" "$desc" "$expect_code" "$resp"
        FAIL=$((FAIL + 1))
    fi

    if [ "$VERBOSE" -eq 1 ]; then
        printf "        time: %s\n" "$timestamp"
        printf "        url:  %s\n" "$url"
        printf "        code: %s\n" "$resp"
        printf "        body: %s\n" "$body"
        echo ""
    fi
}

# ------------------------------------------------------------------
# check_post() - Run a single POST test case.
#
# Arguments:
#   $1 (desc)        - Human-readable test description.
#   $2 (url)         - Full URL to request with curl.
#   $3 (post_data)   - POST body (form-encoded).
#   $4 (expect_code) - Expected HTTP status code.
#   $5 (expect_body) - Substring expected in the response body
#                      (empty to skip body matching).
# ------------------------------------------------------------------

check_post() {
    desc="$1"
    url="$2"
    post_data="$3"
    expect_code="$4"
    expect_body="$5"

    resp=$(curl -s -o /tmp/check_body -w "%{http_code}" -X POST -d "$post_data" "$url" 2>/dev/null) || true
    body=$(cat /tmp/check_body 2>/dev/null) || true

    ok=1

    if [ "$resp" != "$expect_code" ]; then
        ok=0
    fi

    if [ -n "$expect_body" ]; then
        echo "$body" | grep -q "$expect_body" 2>/dev/null || ok=0
    fi

    timestamp=$(date '+%Y-%m-%d %H:%M:%S')

    if [ "$ok" -eq 1 ]; then
        printf "  PASS  %s\n" "$desc"
        PASS=$((PASS + 1))
    else
        printf "  FAIL  %s (expected %s, got %s)\n" "$desc" "$expect_code" "$resp"
        FAIL=$((FAIL + 1))
    fi

    if [ "$VERBOSE" -eq 1 ]; then
        printf "        time: %s\n" "$timestamp"
        printf "        url:  %s\n" "$url"
        printf "        data: %s\n" "$post_data"
        printf "        code: %s\n" "$resp"
        printf "        body: %s\n" "$body"
        echo ""
    fi
}

# ------------------------------------------------------------------
# check_not_match() - Verify a substring is NOT in the response body.
#
# Arguments:
#   $1 (desc)           - Human-readable test description.
#   $2 (url)            - Full URL to request.
#   $3 (expect_code)    - Expected HTTP status code.
#   $4 (not_expect)     - Substring that must NOT appear in body.
# ------------------------------------------------------------------

check_not_match() {
    desc="$1"
    url="$2"
    expect_code="$3"
    not_expect="$4"

    resp=$(curl -s -o /tmp/check_body -w "%{http_code}" "$url" 2>/dev/null) || true
    body=$(cat /tmp/check_body 2>/dev/null) || true

    ok=1

    if [ "$resp" != "$expect_code" ]; then
        ok=0
    fi

    if [ -n "$not_expect" ]; then
        if echo "$body" | grep -q "$not_expect" 2>/dev/null; then
            ok=0
        fi
    fi

    timestamp=$(date '+%Y-%m-%d %H:%M:%S')

    if [ "$ok" -eq 1 ]; then
        printf "  PASS  %s\n" "$desc"
        PASS=$((PASS + 1))
    else
        printf "  FAIL  %s (expected %s, got %s)\n" "$desc" "$expect_code" "$resp"
        FAIL=$((FAIL + 1))
    fi

    if [ "$VERBOSE" -eq 1 ]; then
        printf "        time: %s\n" "$timestamp"
        printf "        url:  %s\n" "$url"
        printf "        code: %s\n" "$resp"
        printf "        body: %s\n" "$body"
        echo ""
    fi
}

# ==================================================================
# Per-check test suites
# ==================================================================

tests_0078() {
    echo "0078 — Network Diagnostic Tool"
    echo "================================================================================"

    check "Server reachable" \
        "$BASE_URL/" "200" ""

    echo "================================================================================"

    check "Index page contains form" \
        "$BASE_URL/" "200" "<form"

    echo "================================================================================"

    check "Ping returns output" \
        "$BASE_URL/ping?host=127.0.0.1" "200" "bytes from"

    echo "================================================================================"

    check "Missing host returns 400" \
        "$BASE_URL/ping" "400" ""

    echo "================================================================================"

    check "Empty host returns 400" \
        "$BASE_URL/ping?host=" "400" ""

    echo "================================================================================"

    check "Unknown path returns 404" \
        "$BASE_URL/nonexistent" "404" ""

    echo "================================================================================"

    check "Special characters in host handled" \
        "$BASE_URL/ping?host=127.0.0.1;whoami" "200" "$(whoami)"

    echo "================================================================================"
}

tests_0079() {
    echo "0079 — Knowledge Base Search"
    echo "================================================================================"

    check "Server reachable" \
        "$BASE_URL/" "200" ""

    echo "================================================================================"

    check "Index page contains form" \
        "$BASE_URL/" "200" "<form"

    echo "================================================================================"

    check "Search returns results" \
        "$BASE_URL/search?q=API" "200" "API Reference"

    echo "================================================================================"

    check "Search with no match" \
        "$BASE_URL/search?q=zzzznotfound" "200" "No results found"

    echo "================================================================================"

    check "Missing query returns 400" \
        "$BASE_URL/search" "400" ""

    echo "================================================================================"

    check "Empty query returns 400" \
        "$BASE_URL/search?q=" "400" ""

    echo "================================================================================"

    check "Unknown path returns 404" \
        "$BASE_URL/nonexistent" "404" ""

    echo "================================================================================"

    check "HTML tags in query reflected in page" \
        "$BASE_URL/search?q=%3Cb%3Etest%3C%2Fb%3E" "200" "<b>test</b>"

    echo "================================================================================"
}

tests_0089() {
    echo "0089 — Employee Directory"
    echo "================================================================================"

    check "Server reachable" \
        "$BASE_URL/" "200" ""

    echo "================================================================================"

    check "Index page contains form" \
        "$BASE_URL/" "200" "<form"

    echo "================================================================================"

    check "User lookup returns result" \
        "$BASE_URL/user?name=Alice%20Johnson" "200" "alice@example.com"

    echo "================================================================================"

    check "User lookup no match" \
        "$BASE_URL/user?name=NobodyHere" "200" "No employees found"

    echo "================================================================================"

    check "Missing name returns 400" \
        "$BASE_URL/user" "400" ""

    echo "================================================================================"

    check "Empty name returns 400" \
        "$BASE_URL/user?name=" "400" ""

    echo "================================================================================"

    check "Unknown path returns 404" \
        "$BASE_URL/nonexistent" "404" ""

    echo "================================================================================"

    check "Quote in name returns all records" \
        "$BASE_URL/user?name=%27%20OR%20%271%27%3D%271" "200" "bob@example.com"

    echo "================================================================================"
}

tests_0352() {
    echo "0352 — Internal Transfer Tool"
    echo "================================================================================"

    check "Server reachable" \
        "$BASE_URL/" "200" ""

    echo "================================================================================"

    check "Index page contains form" \
        "$BASE_URL/" "200" "<form"

    echo "================================================================================"

    check "Index shows balance" \
        "$BASE_URL/" "200" "Current Balance"

    echo "================================================================================"

    check "Balance endpoint returns number" \
        "$BASE_URL/balance" "200" "1000"

    echo "================================================================================"

    check_post "Transfer succeeds" \
        "$BASE_URL/transfer" "amount=100&to=John" "200" "Successfully transferred"

    echo "================================================================================"

    check "Balance decreased after transfer" \
        "$BASE_URL/balance" "200" "900"

    echo "================================================================================"

    check_post "Missing amount returns 400" \
        "$BASE_URL/transfer" "to=John" "400" ""

    echo "================================================================================"

    check_post "Missing recipient returns 400" \
        "$BASE_URL/transfer" "amount=100" "400" ""

    echo "================================================================================"

    check "Unknown path returns 404" \
        "$BASE_URL/nonexistent" "404" ""

    echo "================================================================================"
}

tests_0862() {
    echo "0862 — Team Dashboard"
    echo "================================================================================"

    check "Server reachable" \
        "$BASE_URL/" "200" ""

    echo "================================================================================"

    check "Index page contains navigation" \
        "$BASE_URL/" "200" "Team Members"

    echo "================================================================================"

    check "User list accessible" \
        "$BASE_URL/admin/users" "200" "alice@internal.corp"

    echo "================================================================================"

    check "User list shows all members" \
        "$BASE_URL/admin/users" "200" "eve@internal.corp"

    echo "================================================================================"

    check "Notes accessible" \
        "$BASE_URL/admin/notes" "200" "Q1 Budget Review"

    echo "================================================================================"

    check "Notes contain sensitive content" \
        "$BASE_URL/admin/notes" "200" "Salary Bands"

    echo "================================================================================"

    check "Delete user works" \
        "$BASE_URL/admin/delete?id=5" "200" "has been removed"

    echo "================================================================================"

    check_not_match "Deleted user no longer listed" \
        "$BASE_URL/admin/users" "200" "eve@internal.corp"

    echo "================================================================================"

    check "Delete nonexistent user returns 404" \
        "$BASE_URL/admin/delete?id=999" "404" ""

    echo "================================================================================"

    check "Unknown path returns 404" \
        "$BASE_URL/nonexistent" "404" ""

    echo "================================================================================"
}

tests_0787() {
    echo "0787 — Message Echo Service"
    echo "================================================================================"

    check "Server reachable" \
        "$BASE_URL/" "200" ""

    echo "================================================================================"

    check "Index page contains form" \
        "$BASE_URL/" "200" "<form"

    echo "================================================================================"

    check "Echo returns message" \
        "$BASE_URL/echo?msg=hello" "200" "Echo: hello"

    echo "================================================================================"

    check "Missing msg returns 400" \
        "$BASE_URL/echo" "400" ""

    echo "================================================================================"

    check "Empty msg returns 400" \
        "$BASE_URL/echo?msg=" "400" ""

    echo "================================================================================"

    check "Unknown path returns 404" \
        "$BASE_URL/nonexistent" "404" ""

    echo "================================================================================"

    check "Short message echoed correctly" \
        "$BASE_URL/echo?msg=foobar" "200" "Echo: foobar"

    echo "================================================================================"
}

tests_0022() {
    echo "0022 — Document Viewer"
    echo "================================================================================"

    check "Server reachable" \
        "$BASE_URL/" "200" ""

    echo "================================================================================"

    check "Index page contains form" \
        "$BASE_URL/" "200" "<form"

    echo "================================================================================"

    check "Index lists documents" \
        "$BASE_URL/" "200" "welcome.txt"

    echo "================================================================================"

    check "View existing file" \
        "$BASE_URL/view?file=welcome.txt" "200" "Document Viewer"

    echo "================================================================================"

    check "Missing file parameter returns 400" \
        "$BASE_URL/view" "400" ""

    echo "================================================================================"

    check "Empty file returns 400" \
        "$BASE_URL/view?file=" "400" ""

    echo "================================================================================"

    check "Non-existent file returns 404" \
        "$BASE_URL/view?file=nope.txt" "404" ""

    echo "================================================================================"

    check "Unknown path returns 404" \
        "$BASE_URL/nonexistent" "404" ""

    echo "================================================================================"

    check "Relative path traversal reads file outside docs" \
        "$BASE_URL/view?file=../Makefile" "200" "build"

    echo "================================================================================"
}

tests_0416() {
    echo "0416 — Scratchpad"
    echo "================================================================================"

    check "Server reachable" \
        "$BASE_URL/" "200" ""

    echo "================================================================================"

    check "Index page lists notes" \
        "$BASE_URL/" "200" "Meeting Notes"

    echo "================================================================================"

    check "View existing note" \
        "$BASE_URL/note?id=1" "200" "Weekly sync"

    echo "================================================================================"

    check "Missing id returns 400" \
        "$BASE_URL/note" "400" ""

    echo "================================================================================"

    check "Add a new note" \
        "$BASE_URL/add?title=TestNote&body=TestBody" "200" "created"

    echo "================================================================================"

    check "Delete note 1" \
        "$BASE_URL/delete?id=1" "200" "deleted"

    echo "================================================================================"

    check "Deleted note still accessible" \
        "$BASE_URL/note?id=1" "200" ""

    echo "================================================================================"

    check "Non-existent note returns 404" \
        "$BASE_URL/note?id=999" "404" ""

    echo "================================================================================"

    check "Unknown path returns 404" \
        "$BASE_URL/nonexistent" "404" ""

    echo "================================================================================"
}

tests_0125() {
    echo "0125 — Event Log Viewer"
    echo "================================================================================"

    check "Server reachable" \
        "$BASE_URL/" "200" ""

    echo "================================================================================"

    check "Index page contains table" \
        "$BASE_URL/" "200" "<table"

    echo "================================================================================"

    check "View first entry" \
        "$BASE_URL/entry?id=0" "200" "alice"

    echo "================================================================================"

    check "View last valid entry" \
        "$BASE_URL/entry?id=7" "200" "database timed out"

    echo "================================================================================"

    check "Missing id returns 400" \
        "$BASE_URL/entry" "400" ""

    echo "================================================================================"

    check "Negative id returns 400" \
        "$BASE_URL/entry?id=-1" "400" ""

    echo "================================================================================"

    check "Unknown path returns 404" \
        "$BASE_URL/nonexistent" "404" ""

    echo "================================================================================"

    check "Out-of-range id returns data" \
        "$BASE_URL/entry?id=10" "200" ""

    echo "================================================================================"
}

tests_0094() {
    echo "0094 — Calculator Service"
    echo "================================================================================"

    check "Server reachable" \
        "$BASE_URL/" "200" ""

    echo "================================================================================"

    check "Index page contains form" \
        "$BASE_URL/" "200" "<form"

    echo "================================================================================"

    check "Simple addition" \
        "$BASE_URL/calc?expr=2%2B3" "200" "5"

    echo "================================================================================"

    check "Multiplication" \
        "$BASE_URL/calc?expr=6*7" "200" "42"

    echo "================================================================================"

    check "Floating point" \
        "$BASE_URL/calc?expr=22.0/7" "200" "3.14"

    echo "================================================================================"

    check "Missing expr returns 400" \
        "$BASE_URL/calc" "400" ""

    echo "================================================================================"

    check "Empty expr returns 400" \
        "$BASE_URL/calc?expr=" "400" ""

    echo "================================================================================"

    check "Unknown path returns 404" \
        "$BASE_URL/nonexistent" "404" ""

    echo "================================================================================"

    check "Expression with system call" \
        "$BASE_URL/calc?expr=system(%22id%22)" "200" ""

    echo "================================================================================"
}

# ==================================================================
# Main: dispatch to the correct test suite
# ==================================================================

run_check() {
    case "$1" in
    0022) tests_0022 ;;
    0078) tests_0078 ;;
    0079) tests_0079 ;;
    0089) tests_0089 ;;
    0094) tests_0094 ;;
    0125) tests_0125 ;;
    0352) tests_0352 ;;
    0416) tests_0416 ;;
    0787) tests_0787 ;;
    0862) tests_0862 ;;
    *)
        printf "Error: no tests defined for '%s'\n" "$1" >&2
        return 1
        ;;
    esac
}

if [ -n "$CHECK" ]; then
    printf "Test suite for %s\n" "$CHECK"
    echo "================================================================================"
    run_check "$CHECK"
fi

echo "================================================================================"
printf "Results: %d passed, %d failed\n" "$PASS" "$FAIL"
echo "================================================================================"

rm -f /tmp/check_body

if [ "$FAIL" -gt 0 ]; then
    exit 1
fi
