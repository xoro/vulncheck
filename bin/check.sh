#!/bin/sh

# SPDX-License-Identifier: BSD-2-Clause
# Copyright (c) 2026, Timo Pallach (timo@pallach.de)
#
# check.sh - Integration test suite for the vulncheck server.
#
# Runs a series of HTTP requests against a running vulncheck server
# (expected at http://localhost:8080) and validates the responses.
# Each test checks the HTTP status code and optionally a substring
# in the response body.
#
# Tests:
#   1. Server reachable          GET /              -> 200
#   2. Index page contains form  GET /              -> 200, body has "<form"
#   3. Normal ping returns output GET /ping?host=... -> 200, body has "bytes from"
#   4. Missing host returns 400  GET /ping           -> 400
#   5. Empty host returns 400    GET /ping?host=     -> 400
#   6. Unknown path returns 404  GET /nonexistent    -> 404
#   7. Command injection works   GET /ping?host=...;whoami -> 200, body has username
#
# Prerequisites:
#   - The vulncheck server must already be running (use bin/run.sh).
#   - curl must be installed and on the PATH.
#
# In verbose mode (-v), each test prints a timestamp, the request URL,
# the HTTP status code, and the full response body.  Timestamps use the
# format "YYYY-MM-DD HH:MM:SS" and can be correlated with vulncheck's
# verbose server logs.
#
# Usage:
#   bin/check.sh                        Run all tests.
#   bin/check.sh -v|--verbose           Run with verbose output.
#   bin/check.sh -h|--help              Show this help message.
#
# Exit codes:
#   0  All tests passed.
#   1  One or more tests failed.

set -e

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

for arg in "$@"; do
	case "$arg" in
		-h|--help) printf "Usage: %s [-v|--verbose] [-h|--help]\nRun tests against a running vulncheck server.\n" "$0"; exit 0 ;;
		-v|--verbose) VERBOSE=1 ;;
		*) printf "Usage: %s [-v|--verbose] [-h|--help]\n" "$0"; exit 1 ;;
	esac
done

# ------------------------------------------------------------------
# check() - Run a single test case.
#
# Arguments:
#   $1 (desc)        - Human-readable test description.
#   $2 (url)         - Full URL to request with curl.
#   $3 (expect_code) - Expected HTTP status code (e.g. "200", "400").
#   $4 (expect_body) - Substring expected in the response body.
#                      Leave empty to skip body matching.
#
# Prints "PASS" or "FAIL" for each test.  In verbose mode, also
# prints the timestamp, URL, actual status code, and response body.
# ------------------------------------------------------------------

check() {
	desc="$1"
	url="$2"
	expect_code="$3"
	expect_body="$4"

	resp=$(curl -s -o /tmp/vulncheck_body -w "%{http_code}" "$url" 2>/dev/null) || true
	body=$(cat /tmp/vulncheck_body 2>/dev/null) || true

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

echo "vulncheck test suite"
echo "================================================================================"

# 1. Server reachable
check "Server reachable" \
	"$BASE_URL/" \
	"200" ""

echo "================================================================================"

# 2. Index page returns HTML form
check "Index page contains form" \
	"$BASE_URL/" \
	"200" "<form"

echo "================================================================================"

# 3. Normal ping
check "Normal ping returns output" \
	"$BASE_URL/ping?host=127.0.0.1" \
	"200" "bytes from"

echo "================================================================================"

# 4. Missing host parameter
check "Missing host returns 400" \
	"$BASE_URL/ping" \
	"400" ""

echo "================================================================================"

# 5. Empty host parameter
check "Empty host returns 400" \
	"$BASE_URL/ping?host=" \
	"400" ""

echo "================================================================================"

# 6. 404 handling
check "Unknown path returns 404" \
	"$BASE_URL/nonexistent" \
	"404" ""

echo "================================================================================"

# 7. Command injection (vulnerability confirmation)
check "Command injection works" \
	"$BASE_URL/ping?host=127.0.0.1;whoami" \
	"200" "$(whoami)"

echo "================================================================================"
echo "================================================================================"
printf "Results: %d passed, %d failed\n" "$PASS" "$FAIL"
echo "================================================================================"

rm -f /tmp/vulncheck_body

if [ "$FAIL" -gt 0 ]; then
	exit 1
fi
