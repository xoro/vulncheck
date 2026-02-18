#!/bin/sh

# SPDX-License-Identifier: BSD-2-Clause
# Copyright (c) 2026, Timo Pallach (timo@pallach.de)
#
# build.sh - Compile the vulncheck binary.
#
# Compiles main.c into the "vulncheck" executable in the project root
# directory using the system C compiler (cc).  Flags: -Wall -Wextra -O2.
#
# This script resolves its own location to find the project root, so it
# can be invoked from any working directory.
#
# Usage:
#   bin/build.sh            Compile the binary.
#   bin/build.sh -h|--help  Show this help message.
#
# Exit codes:
#   0  Build succeeded.
#   1  Compilation failed.

set -e

case "${1:-}" in
	-h|--help) printf "Usage: %s [-h|--help]\nCompile vulncheck from main.c.\n" "$0"; exit 0 ;;
esac

# Resolve the project root directory (one level up from bin/).
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cc -Wall -Wextra -O2 -o "$ROOT/vulncheck" "$ROOT/main.c"
echo "Built: $ROOT/vulncheck"
