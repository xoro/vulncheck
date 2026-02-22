#!/bin/sh

# SPDX-License-Identifier: BSD-2-Clause
# Copyright (c) 2026, Timo Pallach (timo@pallach.de)
#
# build.sh - Compile the server binary for a given CWE check.
#
# Each CWE directory (cwe/0078, cwe/0079, ...) contains a main.c
# that is compiled into an a.out binary inside that directory.
# Per-check compiler flags are applied automatically.
#
# Usage:
#   bin/build.sh                  Compile all CWE checks.
#   bin/build.sh <id>             Compile a single check (e.g. 78 or 0078).
#   bin/build.sh -h|--help        Show this help message.
#
# Exit codes:
#   0  Build succeeded.
#   1  Compilation failed or invalid arguments.

set -e

# shellcheck source=/dev/null
. "$(dirname "$0")/lib.sh"

show_help() {
    printf "Usage: %s [id] [-h|--help]\n" "$0"
    printf "  [id]           CWE ID (e.g. 78 or 0078).\n"
    printf "                 If omitted, all checks are built.\n"
    printf "  -h, --help     Show this help message\n"
}

# Return extra compiler/linker flags for a given CWE check.
extra_flags() {
    case "$1" in
    0089) echo "-lsqlite3" ;;
    0787) echo "-fno-stack-protector -D_FORTIFY_SOURCE=0" ;;
    *) echo "" ;;
    esac
}

build_one() {
    check="$1"
    dir="$ROOT/cwe/$check"

    if [ ! -d "$dir" ]; then
        printf "Error: directory '%s' does not exist\n" "$dir" >&2
        return 1
    fi

    if [ ! -f "$dir/main.c" ]; then
        printf "Error: '%s/main.c' not found\n" "$dir" >&2
        return 1
    fi

    flags=$(extra_flags "$check")
    # shellcheck disable=SC2086
    cc -Wall -Wextra -O2 $flags -o "$dir/a.out" "$dir/main.c"
    printf "Built: %s/a.out\n" "$dir"
}

build_all() {
    for d in "$ROOT"/cwe/*/; do
        check=$(basename "$d")
        build_one "$check"
    done
}

case "${1:-}" in
-h | --help)
    show_help
    exit 0
    ;;
"" | all)
    build_all
    ;;
*)
    build_one "$(normalize_id "$1")"
    ;;
esac
