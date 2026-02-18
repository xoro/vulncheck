#!/bin/sh

# SPDX-License-Identifier: BSD-2-Clause
# Copyright (c) 2026, Timo Pallach (timo@pallach.de)
#
# run.sh - Build (if needed) and start the vulncheck server.
#
# If the vulncheck binary does not yet exist in the project root, this
# script automatically invokes bin/build.sh first.  The server is then
# started via exec, replacing this shell process so that signals
# (e.g. Ctrl-C / SIGINT) are delivered directly to vulncheck.
#
# When --verbose is passed, it is forwarded to the vulncheck binary,
# which will then log every request, response, and executed command
# to stderr with timestamps.
#
# Usage:
#   bin/run.sh                        Start the server.
#   bin/run.sh -v|--verbose           Start with verbose logging.
#   bin/run.sh -h|--help              Show this help message.
#
# Exit codes:
#   0      Normal shutdown (if the server ever exits cleanly).
#   1      Build failed, or server error.
#   130    Interrupted by Ctrl-C (SIGINT).

set -e

VERBOSE=""

for arg in "$@"; do
	case "$arg" in
		-h|--help) printf "Usage: %s [-v|--verbose] [-h|--help]\nBuild (if needed) and start the vulncheck server.\n" "$0"; exit 0 ;;
		-v|--verbose) VERBOSE="--verbose" ;;
	esac
done

# Resolve the project root directory (one level up from bin/).
ROOT="$(cd "$(dirname "$0")/.." && pwd)"

# Auto-build if the binary is missing.
if [ ! -f "$ROOT/vulncheck" ]; then
	"$ROOT/bin/build.sh"
fi

# Replace this shell with the vulncheck process.
exec "$ROOT/vulncheck" $VERBOSE
