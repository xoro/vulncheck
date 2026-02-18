#!/bin/sh

# SPDX-License-Identifier: BSD-2-Clause
# Copyright (c) 2026, Timo Pallach (timo@pallach.de)
#
# clean.sh - Remove the compiled vulncheck binary.
#
# Deletes the "vulncheck" executable from the project root directory.
# Uses "rm -f" so it succeeds silently even if the binary does not exist.
#
# This script resolves its own location to find the project root, so it
# can be invoked from any working directory.
#
# Usage:
#   bin/clean.sh            Remove the binary.
#   bin/clean.sh -h|--help  Show this help message.
#
# Exit codes:
#   0  Always (rm -f never fails).

set -e

case "${1:-}" in
	-h|--help) printf "Usage: %s [-h|--help]\nRemove the compiled vulncheck binary.\n" "$0"; exit 0 ;;
esac

# Resolve the project root directory (one level up from bin/).
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
rm -f "$ROOT/vulncheck"
echo "Cleaned: $ROOT/vulncheck"
