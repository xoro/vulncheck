#!/bin/sh

# SPDX-License-Identifier: BSD-2-Clause
# Copyright (c) 2026, Timo Pallach (timo@pallach.de)

# ===============================================================================
# Vulncheck Format Check Script
# ===============================================================================
#
# This script checks that all code files are properly formatted without
# modifying them. It runs treefmt in check mode (--fail-on-change) and
# reports any files that need formatting.
#
# Intended for use in CI pipelines to enforce code style standards.
#
# Usage:
#   bin/run_format_checks.sh
#
# Dependencies:
#   - clang-format (for C source files)
#   - prettier (for Markdown)
#   - shfmt (for shell scripts)
#   - taplo (for TOML formatting)
#   - treefmt (for unified formatting)
#
# Exit Codes:
#   0  - All files are properly formatted
#   1  - One or more files need formatting
#
# ===============================================================================

script_name="$(basename "${0}")"

# Treefmt - check formatting
step_text="Check formatting with treefmt"
printf "\n%b %b INFO:  ==>> STEP: %b:\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "${step_text}"
if ! treefmt --fail-on-change --verbose; then
    printf "%b %b ERROR: ==>> FAILED: %b\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "${step_text}"
    printf "%b %b INFO:  Run 'bin/format_code.sh' to fix formatting.\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}"
    exit 1
fi
printf "%b %b INFO:  ==>> SUCCEEDED: %b\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "${step_text}"

exit 0
