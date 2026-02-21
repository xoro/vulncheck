#!/bin/sh

# SPDX-License-Identifier: BSD-2-Clause
# Copyright (c) 2026, Timo Pallach (timo@pallach.de)

# ===============================================================================
# Vulncheck Code Formatting Script
# ===============================================================================
#
# This script formats all code files in the vulncheck codebase to ensure
# consistent formatting across different file types. It applies formatting
# rules to maintain code style standards throughout the project.
#
# Unified Code Formatting (via treefmt):
#   - Formats all code files using treefmt orchestration
#   - C source files: clang-format
#   - Shell scripts: shfmt (POSIX compliance, 4-space indent)
#   - TOML: taplo fmt
#   - Markdown: prettier
#   - Provides parallel execution and caching for improved performance
#
# Usage:
#   bin/format_code.sh
#
# Dependencies:
#   - clang-format (for C source files)
#   - prettier (for Markdown)
#   - shfmt (for shell scripts)
#   - taplo (for TOML formatting)
#   - treefmt (for unified formatting)
#
# Exit Codes:
#   0  - All formatting completed successfully
#   1  - Failed to run treefmt unified formatting
#
# ===============================================================================

script_name="$(basename "${0}")"

# Treefmt - unified formatting
step_text="Run treefmt for unified formatting"
printf "\n%b %b INFO:  ==>> STEP: %b:\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "${step_text}"
if ! treefmt; then
    printf "%b %b ERROR: ==>> FAILED: %b\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "${step_text}"
    exit 1
fi
printf "%b %b INFO:  ==>> SUCCEEDED: %b\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "${step_text}"

exit 0
