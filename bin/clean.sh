#!/bin/sh

# SPDX-License-Identifier: BSD-2-Clause
# Copyright (c) 2026, Timo Pallach (timo@pallach.de)
#
# clean.sh - Remove compiled binaries from CWE check directories.
#
# Finds a.out binaries in cwe/ directories and removes them.
#
# Usage:
#   bin/clean.sh                  Remove all binaries.
#   bin/clean.sh <id>             Remove binary for a single check.
#   bin/clean.sh -h|--help        Show this help message.
#
# The CWE ID can be given with or without leading zeros (e.g. 78 or 0078).
#
# Exit codes:
#   0  Always.

set -e

# shellcheck source=/dev/null
. "$(dirname "$0")/lib.sh"

show_help() {
    printf "Usage: %s [id] [-h|--help]\n" "$0"
    printf "  [id]           CWE ID (e.g. 78 or 0078).\n"
    printf "                 If omitted, all checks are cleaned.\n"
    printf "  -h, --help     Show this help message\n"
}

clean_one() {
    binary="$ROOT/cwe/$1/a.out"
    if [ -f "$binary" ]; then
        rm -f "$binary"
        printf "Removed: %s\n" "$binary"
    else
        printf "Nothing to clean for %s.\n" "$1"
    fi
}

clean_all() {
    found=0
    for binary in "$ROOT"/cwe/*/a.out; do
        if [ -f "$binary" ]; then
            rm -f "$binary"
            printf "Removed: %s\n" "$binary"
            found=$((found + 1))
        fi
    done

    if [ "$found" -eq 0 ]; then
        echo "Nothing to clean."
    else
        printf "Cleaned %d binary(ies).\n" "$found"
    fi
}

case "${1:-}" in
-h | --help)
    show_help
    exit 0
    ;;
"")
    clean_all
    ;;
*)
    clean_one "$(normalize_id "$1")"
    ;;
esac
