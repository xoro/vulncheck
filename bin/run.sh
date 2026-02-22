#!/bin/sh

# SPDX-License-Identifier: BSD-2-Clause
# Copyright (c) 2026, Timo Pallach (timo@pallach.de)
#
# run.sh - Build (if needed) and start the server for a given check.
#
# If the a.out binary does not yet exist in the check directory, this
# script automatically invokes bin/build.sh first.  The server is then
# started via exec, replacing this shell process so that signals
# (e.g. Ctrl-C / SIGINT) are delivered directly to the server.
#
# Usage:
#   bin/run.sh <id>                        Start the server.
#   bin/run.sh <id> -v|--verbose           Start with verbose logging.
#   bin/run.sh -h|--help                   Show this help message.
#
# The CWE ID can be given with or without leading zeros (e.g. 78 or 0078).
#
# Exit codes:
#   0      Normal shutdown.
#   1      Build failed or invalid arguments.
#   130    Interrupted by Ctrl-C (SIGINT).

set -e

# shellcheck source=/dev/null
. "$(dirname "$0")/lib.sh"
VERBOSE=""

show_help() {
    printf "Usage: %s <id> [-v|--verbose] [-h|--help]\n" "$0"
    printf "  <id>              CWE ID (e.g. 78 or 0078)\n"
    printf "  -v, --verbose     Enable verbose request logging\n"
    printf "  -h, --help        Show this help message\n"
}

CHECK=""

for arg in "$@"; do
    case "$arg" in
    -h | --help)
        show_help
        exit 0
        ;;
    -v | --verbose) VERBOSE="--verbose" ;;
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

DIR="$ROOT/cwe/$CHECK"

if [ ! -d "$DIR" ]; then
    printf "Error: directory '%s' does not exist\n" "$DIR" >&2
    exit 1
fi

# Auto-build if the binary is missing.
if [ ! -f "$DIR/a.out" ]; then
    "$ROOT/bin/build.sh" "$CHECK"
fi

# Replace this shell with the server process.
exec "$DIR/a.out" $VERBOSE
