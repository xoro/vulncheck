# SPDX-License-Identifier: BSD-2-Clause
# Copyright (c) 2026, Timo Pallach (timo@pallach.de)
#
# lib.sh - Shared helpers for vulncheck shell scripts.
#
# Sourced (not executed) by build.sh, run.sh, check.sh, and clean.sh.
# Do not run this file directly.

# Project root (parent of bin/).
# shellcheck disable=SC2034  # Exported via source to other scripts.
ROOT="$(cd "$(dirname "$0")/.." && pwd)"

# Zero-pad a numeric CWE ID to 4 digits (e.g. 78 -> 0078).
# Strips leading zeros first so printf treats the value as decimal.
normalize_id() {
    n=$(echo "$1" | sed 's/^0*//')
    printf '%04d' "${n:-0}"
}
