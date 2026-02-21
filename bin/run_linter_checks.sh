#!/bin/sh

# SPDX-License-Identifier: BSD-2-Clause
# Copyright (c) 2026, Timo Pallach (timo@pallach.de)

# ===============================================================================
# Vulncheck Linter Checks Script
# ===============================================================================
#
# This script runs various linters and static analysis tools on the vulncheck
# codebase to ensure code quality, consistency, and identify potential issues.
#
# The script performs the following checks:
# 1. C Static Analysis:
#    - Runs cppcheck on all CWE main.c files
#    - Detects bugs, undefined behaviour, and suspicious constructs
#
# 2. Shell Script Linting:
#    - Runs shellcheck on all bin/*.sh scripts
#    - Validates POSIX compliance and best practices
#
# 3. Markdown Linting:
#    - Runs markdownlint to check Markdown file quality
#    - Validates syntax and style guidelines
#
# 4. TOML Linting:
#    - Runs taplo lint on TOML configuration files
#    - Validates syntax and schema
#
# 5. Makefile Linting:
#    - Runs checkmake to lint the Makefile
#    - Validates Makefile best practices
#
# 6. REUSE Compliance:
#    - Runs reuse lint to verify SPDX license headers
#    - Validates REUSE Specification v3.3 compliance
#
# Usage:
#   bin/run_linter_checks.sh
#
# Dependencies:
#   - checkmake (for Makefile linting)
#   - cppcheck (for C static analysis)
#   - markdownlint (for Markdown files)
#   - reuse (for SPDX license compliance)
#   - shellcheck (for shell scripts)
#   - taplo (for TOML files)
#
# Exit Codes:
#   0  - All linter checks passed successfully
#   1  - cppcheck failed
#   2  - shellcheck failed
#   3  - markdownlint failed
#   4  - taplo lint failed
#   5  - checkmake failed
#   6  - reuse lint failed
#
# ===============================================================================

script_name="$(basename "${0}")"

printf "%b %b DEBUG: cppcheck version:       <%b>\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "$(cppcheck --version 2>&1)"
printf "%b %b DEBUG: shellcheck version:     <%b>\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "$(shellcheck --version 2>&1 | grep version: | cut -d " " -f 2)"
printf "%b %b DEBUG: markdownlint version:   <%b>\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "$(markdownlint --version 2>&1)"
printf "%b %b DEBUG: taplo version:          <%b>\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "$(taplo --version 2>&1 | cut -d " " -f 2)"
printf "%b %b DEBUG: checkmake version:      <%b>\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "$(checkmake --version 2>&1 | head -1)"
printf "%b %b DEBUG: reuse version:          <%b>\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "$(reuse --version 2>&1 | head -1 | cut -d ' ' -f 3)"
printf "\n"

# C static analysis
step_text="Run cppcheck"
printf "\n%b %b INFO:  ==>> STEP: %b:\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "${step_text}"
if ! cppcheck --error-exitcode=1 --inline-suppr --quiet cwe/*/main.c; then
    printf "%b %b ERROR: ==>> FAILED: %b\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "${step_text}"
    exit 1
fi
printf "%b %b INFO:  ==>> SUCCEEDED: %b\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "${step_text}"

# Shell script linter
step_text="Run shellcheck"
printf "\n%b %b INFO:  ==>> STEP: %b:\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "${step_text}"
if ! shellcheck --norc --shell=sh bin/*.sh; then
    printf "%b %b ERROR: ==>> FAILED: %b\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "${step_text}"
    exit 2
fi
printf "%b %b INFO:  ==>> SUCCEEDED: %b\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "${step_text}"

# Markdown file linter
step_text="Run markdownlint"
printf "\n%b %b INFO:  ==>> STEP: %b:\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "${step_text}"
if ! markdownlint "*.md" --config .markdownlint.json; then
    printf "%b %b ERROR: ==>> FAILED: %b\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "${step_text}"
    exit 3
fi
printf "%b %b INFO:  ==>> SUCCEEDED: %b\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "${step_text}"

# TOML file linter
step_text="Run taplo lint"
printf "\n%b %b INFO:  ==>> STEP: %b:\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "${step_text}"
if ! taplo lint; then
    printf "%b %b ERROR: ==>> FAILED: %b\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "${step_text}"
    exit 4
fi
printf "%b %b INFO:  ==>> SUCCEEDED: %b\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "${step_text}"

# Makefile linter
step_text="Run checkmake"
printf "\n%b %b INFO:  ==>> STEP: %b:\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "${step_text}"
if ! checkmake Makefile; then
    printf "%b %b ERROR: ==>> FAILED: %b\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "${step_text}"
    exit 5
fi
printf "%b %b INFO:  ==>> SUCCEEDED: %b\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "${step_text}"

# REUSE license compliance
step_text="Run reuse lint"
printf "\n%b %b INFO:  ==>> STEP: %b:\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "${step_text}"
if ! reuse lint; then
    printf "%b %b ERROR: ==>> FAILED: %b\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "${step_text}"
    exit 6
fi
printf "%b %b INFO:  ==>> SUCCEEDED: %b\n" "$(date "+%Y-%m-%d %H:%M:%S")" "${script_name}" "${step_text}"

exit 0
