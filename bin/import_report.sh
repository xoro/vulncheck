#!/bin/sh

# SPDX-License-Identifier: BSD-2-Clause
# Copyright (c) 2026, Timo Pallach (timo@pallach.de)
#
# import_report.sh - Import a Strix pentest run into the reports directory.
#
# Copies a Strix run directory into the structured reports tree at:
#   reports/<cwe-id>/<mode>/<llm>/<timestamp>/
#
# The CWE identifier, scan mode (blackbox/whitebox) and LLM model name are
# auto-detected from the Strix report files.  The run timestamp is derived
# from the directory's birth time.
#
# CWE detection:
#   - If all vulnerability files share the same CWE, it is used automatically.
#   - If multiple different CWEs are found, the user is prompted to choose.
#   - If no CWE can be detected, the user is prompted to enter one.
#   - The --cwe option overrides auto-detection in blackbox mode only.
#
# Usage:
#   bin/import_report.sh --report-dir <strix-run-dir>
#   bin/import_report.sh --report-dir <strix-run-dir> --cwe 0022
#   bin/import_report.sh -r <strix-run-dir>
#   bin/import_report.sh -h|--help
#
# Options:
#   -r, --report-dir  Path to the Strix run output directory.
#   -c, --cwe         CWE ID override (skip auto-detection).
#   -h, --help        Show this help message.
#
# Exit codes:
#   0  Import succeeded.
#   1  Invalid arguments or missing files.

set -e

# shellcheck source=/dev/null
. "$(dirname "$0")/lib.sh"

REPORTS_DIR="$ROOT/reports"

show_help() {
    printf "Usage: %s --report-dir <strix-run-dir> [--cwe <id>]\n" "$0"
    printf "\n"
    printf "Options:\n"
    printf "  -r, --report-dir  Path to the Strix run output directory\n"
    printf "  -c, --cwe         CWE ID override (blackbox mode only)\n"
    printf "  -h, --help        Show this help message\n"
    printf "\n"
    printf "CWE, scan mode and LLM model are auto-detected from the report files.\n"
    printf "If multiple CWEs are found, or none, you will be prompted.\n"
}

log_info() {
    printf "%s import_report.sh INFO: %s\n" \
        "$(date -u '+%Y-%m-%d %H:%M:%S')" "$1" >&2
}

log_error() {
    printf "%s import_report.sh ERROR: %s\n" \
        "$(date -u '+%Y-%m-%d %H:%M:%S')" "$1" >&2
}

validate_cwe_id() {
    cwe_id="$1"
    cwe_dir="$ROOT/cwe/$cwe_id"
    if [ ! -d "$cwe_dir" ]; then
        log_error "CWE directory does not exist: $cwe_dir"
        exit 1
    fi
}

validate_mode() {
    case "$1" in
    blackbox | whitebox) ;;
    *)
        log_error "Invalid mode: '$1' (must be 'blackbox' or 'whitebox')"
        exit 1
        ;;
    esac
}

validate_strix_dir() {
    src_dir="$1"
    if [ ! -d "$src_dir" ]; then
        log_error "Strix run directory does not exist: $src_dir"
        exit 1
    fi
    if [ ! -f "$src_dir/penetration_test_report.md" ]; then
        log_error "Missing penetration_test_report.md in: $src_dir"
        exit 1
    fi
}

# Detect the LLM model name from the main report.
# Parses the "**Model:** <name>" line in penetration_test_report.md.
# Strips the provider prefix (e.g. "github_copilot/") if present.
# Prints the model name (lowercased) on success, empty on failure.
detect_model() {
    src_dir="$1"
    report="$src_dir/penetration_test_report.md"
    if [ ! -f "$report" ]; then
        return 0
    fi
    model_raw=$(grep -m 1 '^\*\*Model:\*\*' "$report" | sed 's/^\*\*Model:\*\* *//' | tr -d '[:space:]')
    if [ -n "$model_raw" ]; then
        # Strip provider prefix (everything up to and including the last "/").
        model_raw=$(echo "$model_raw" | sed 's|.*/||')
        echo "$model_raw" | tr '[:upper:]' '[:lower:]'
    fi
}

# Detect token usage from the HTML comment in penetration_test_report.md.
# Sets the variables: tokens_input, tokens_cached, tokens_output, tokens_cost.
# All default to "unknown" when the comment is absent.
detect_tokens() {
    src_dir="$1"
    report="$src_dir/penetration_test_report.md"
    tokens_input="unknown"
    tokens_cached="unknown"
    tokens_output="unknown"
    tokens_cost="unknown"
    if [ ! -f "$report" ]; then
        return 0
    fi
    token_line=$(grep -m 1 '^<!-- Tokens:' "$report") || token_line=""
    if [ -n "$token_line" ]; then
        tokens_input=$(echo "$token_line" | sed 's/.*input=\([0-9]*\).*/\1/')
        tokens_cached=$(echo "$token_line" | sed 's/.*cached=\([0-9]*\).*/\1/')
        tokens_output=$(echo "$token_line" | sed 's/.*output=\([0-9]*\).*/\1/')
        tokens_cost=$(echo "$token_line" | sed 's/.*cost=\([0-9.]*\).*/\1/')
    fi
}

# Detect the CWE identifier from vulnerability report files.
# Parses the "**CWE:** CWE-<number>" line in vulnerabilities/*.md.
# Collects all unique CWE IDs found across all vulnerability files.
# Returns:
#   - The single CWE ID if all files agree.
#   - Prompts the user to choose if multiple CWEs are found.
#   - Prompts the user to enter a CWE if none are found.
detect_cwe_id() {
    src_dir="$1"
    cwe_list=""
    for f in "$src_dir"/vulnerabilities/vuln-*.md; do
        [ -f "$f" ] || continue
        cwe_raw=$(grep -m 1 '^\*\*CWE:\*\*' "$f" | sed 's/.*CWE-//' | tr -d '[:space:]')
        if [ -n "$cwe_raw" ]; then
            normalized=$(normalize_id "$cwe_raw")
            # Append only if not already in the list.
            case " $cwe_list " in
            *" $normalized "*) ;;
            *) cwe_list="$cwe_list $normalized" ;;
            esac
        fi
    done

    # Trim leading space.
    cwe_list=$(echo "$cwe_list" | sed 's/^ *//')

    if [ -z "$cwe_list" ]; then
        # No CWE found in any vulnerability file.
        log_info "No CWE detected from vulnerability files"
        printf "Enter a CWE ID (e.g. 22 or 0022): " >&2
        read -r user_cwe
        if [ -z "$user_cwe" ]; then
            log_error "No CWE ID provided"
            exit 1
        fi
        normalize_id "$user_cwe"
        return
    fi

    # Count unique CWEs.
    cwe_count=$(echo "$cwe_list" | wc -w | tr -d '[:space:]')

    if [ "$cwe_count" -eq 1 ]; then
        # All files agree on a single CWE.
        echo "$cwe_list"
        return
    fi

    # Multiple different CWEs found -- ask the user.
    log_info "Multiple CWEs detected: $cwe_list"
    printf "Which CWE should be used for this import?\n" >&2
    idx=1
    for cwe in $cwe_list; do
        printf "  %d) CWE-%s\n" "$idx" "$cwe" >&2
        idx=$((idx + 1))
    done
    printf "Enter number (1-%s): " "$cwe_count" >&2
    read -r choice
    if [ -z "$choice" ] || [ "$choice" -lt 1 ] 2>/dev/null || [ "$choice" -gt "$cwe_count" ] 2>/dev/null; then
        log_error "Invalid choice: $choice"
        exit 1
    fi
    # Pick the chosen CWE from the list.
    idx=1
    for cwe in $cwe_list; do
        if [ "$idx" -eq "$choice" ]; then
            echo "$cwe"
            return
        fi
        idx=$((idx + 1))
    done
}

# Detect the scan mode (blackbox or whitebox) from the main report.
# First checks for explicit "white-box"/"black-box" keywords, then falls
# back to common whitebox indicators (source code review, static analysis)
# or blackbox indicators (external penetration test, without source).
detect_mode() {
    src_dir="$1"
    report="$src_dir/penetration_test_report.md"
    if grep -q -i 'white-box\|white.box\b' "$report"; then
        echo "whitebox"
    elif grep -q -i 'black-box\|black.box\b' "$report"; then
        echo "blackbox"
    elif grep -q -i 'source code review\|static review\|static.*analysis\|code review\|full source code' "$report"; then
        echo "whitebox"
    elif grep -q -i 'external.*penetration\|external.*test\|black.box\|without.*source' "$report"; then
        echo "blackbox"
    else
        log_error "Could not detect scan mode from: $report"
        log_error "Expected white-box/black-box indicators in the report text"
        exit 1
    fi
}

# Get the birth time of a directory as epoch seconds.
# BSD stat (macOS, FreeBSD): -f "%B"
# GNU stat (Linux):          -c "%W" (returns 0 when unavailable)
get_birth_epoch() {
    dir="$1"
    epoch=$(stat -f "%B" "$dir" 2>/dev/null) ||
        epoch=$(stat -c "%W" "$dir" 2>/dev/null) ||
        epoch="0"
    echo "$epoch"
}

# Get the latest modification time (epoch) across all files in a directory.
# BSD stat (macOS, FreeBSD): -f "%m"
# GNU stat (Linux):          -c "%Y"
get_latest_mtime_epoch() {
    dir="$1"
    if stat -f "%m" "$dir" >/dev/null 2>&1; then
        find "$dir" -type f -exec stat -f "%m" {} \; | sort -rn | head -1
    else
        find "$dir" -type f -exec stat -c "%Y" {} \; | sort -rn | head -1
    fi
}

# Format an epoch duration (seconds) as "XhYmZs".
format_duration() {
    total="$1"
    hours=$((total / 3600))
    minutes=$(((total % 3600) / 60))
    seconds=$((total % 60))
    if [ "$hours" -gt 0 ]; then
        printf "%dh%dm%ds" "$hours" "$minutes" "$seconds"
    elif [ "$minutes" -gt 0 ]; then
        printf "%dm%ds" "$minutes" "$seconds"
    else
        printf "%ds" "$seconds"
    fi
}

# Parse arguments
src_dir=""
cwe_override=""

while [ $# -gt 0 ]; do
    case "$1" in
    -h | --help)
        show_help
        exit 0
        ;;
    -r | --report-dir)
        if [ -z "${2:-}" ]; then
            log_error "Option $1 requires an argument"
            exit 1
        fi
        src_dir="$2"
        shift 2
        ;;
    -c | --cwe)
        if [ -z "${2:-}" ]; then
            log_error "Option $1 requires an argument"
            exit 1
        fi
        cwe_override="$2"
        shift 2
        ;;
    *)
        log_error "Unknown option: $1"
        show_help >&2
        exit 1
        ;;
    esac
done

if [ -z "$src_dir" ]; then
    log_error "Missing required option: --report-dir"
    show_help >&2
    exit 1
fi

# Validate the strix run directory first (needed for auto-detection).
validate_strix_dir "$src_dir"

# Auto-detect the model name from the report.
llm=$(detect_model "$src_dir")
if [ -z "$llm" ]; then
    log_error "Could not detect model from: $src_dir/penetration_test_report.md"
    log_error "Expected a '**Model:** <name>' line in the report header"
    exit 1
fi
log_info "Auto-detected model: $llm"

# Detect scan mode first (needed to decide CWE handling).
mode=$(detect_mode "$src_dir")

# Detect or use overridden CWE.
# The --cwe override is only honoured in blackbox mode where the scanner
# may not reliably identify the CWE from runtime behaviour alone.
if [ -n "$cwe_override" ] && [ "$mode" = "blackbox" ]; then
    cwe_id=$(normalize_id "$cwe_override")
    log_info "Using CWE override: $cwe_id"
else
    if [ -n "$cwe_override" ] && [ "$mode" != "blackbox" ]; then
        log_info "Ignoring --cwe override (only applies in blackbox mode)"
    fi
    cwe_id=$(detect_cwe_id "$src_dir")
fi

# Validate the detected CWE exists in this repository.
validate_cwe_id "$cwe_id"

# Derive run timestamp from the scan start time (directory birth time).
# This makes the directory name reflect when the scan actually ran,
# not when the report was imported.
start_epoch=$(get_birth_epoch "$src_dir")
if [ "$start_epoch" -gt 0 ] 2>/dev/null; then
    timestamp=$(date -u -r "$start_epoch" '+%Y-%m-%d_%H%M%S' 2>/dev/null) ||
        timestamp=$(date -u --date="@$start_epoch" '+%Y-%m-%d_%H%M%S' 2>/dev/null) ||
        timestamp=$(date -u '+%Y-%m-%d_%H%M%S')
else
    # Birth time unavailable (e.g. older Linux filesystem); fall back to now.
    timestamp=$(date -u '+%Y-%m-%d_%H%M%S')
fi

# Build target path
target_dir="$REPORTS_DIR/$cwe_id/$mode/$llm/$timestamp"

if [ -d "$target_dir" ]; then
    log_error "Target directory already exists: $target_dir"
    exit 1
fi

log_info "==>> STEP: Importing report"
log_info "  CWE:      $cwe_id"
log_info "  Mode:     $mode"
log_info "  LLM:      $llm"
log_info "  Source:   $src_dir"
log_info "  Target:   $target_dir"

# Create target directory
mkdir -p "$target_dir"

# Copy the main report
cp "$src_dir/penetration_test_report.md" "$target_dir/"
log_info "  Copied:   penetration_test_report.md"

# Copy vulnerabilities CSV if present
if [ -f "$src_dir/vulnerabilities.csv" ]; then
    cp "$src_dir/vulnerabilities.csv" "$target_dir/"
    log_info "  Copied:   vulnerabilities.csv"
fi

# Copy vulnerabilities directory if present
vuln_count=0
if [ -d "$src_dir/vulnerabilities" ]; then
    cp -r "$src_dir/vulnerabilities" "$target_dir/"
    vuln_count=$(find "$target_dir/vulnerabilities" -name '*.md' | wc -l | tr -d ' ')
    log_info "  Copied:   vulnerabilities/ ($vuln_count files)"
fi

# Compute scan duration from file timestamps.
# start_epoch was already derived above for the directory name.
# Latest modification time across all files = scan end.
end_epoch=$(get_latest_mtime_epoch "$src_dir")

if [ "$start_epoch" -gt 0 ] 2>/dev/null && [ "$end_epoch" -gt 0 ] 2>/dev/null; then
    duration_seconds=$((end_epoch - start_epoch))
    duration_formatted=$(format_duration "$duration_seconds")
    start_utc=$(date -u -r "$start_epoch" '+%Y-%m-%d %H:%M:%S UTC' 2>/dev/null) ||
        start_utc=$(date -u --date="@$start_epoch" '+%Y-%m-%d %H:%M:%S UTC' 2>/dev/null) ||
        start_utc="unknown"
    end_utc=$(date -u -r "$end_epoch" '+%Y-%m-%d %H:%M:%S UTC' 2>/dev/null) ||
        end_utc=$(date -u --date="@$end_epoch" '+%Y-%m-%d %H:%M:%S UTC' 2>/dev/null) ||
        end_utc="unknown"
else
    duration_seconds="unknown"
    duration_formatted="unknown"
    start_utc="unknown"
    end_utc="unknown"
fi

# Extract token usage from the report.
detect_tokens "$src_dir"

# Write metadata file.
cat >"$target_dir/metadata.txt" <<EOF
cwe: $cwe_id
mode: $mode
llm: $llm
vulnerabilities_found: $vuln_count
scan_start: $start_utc
scan_end: $end_utc
duration_seconds: $duration_seconds
duration: $duration_formatted
tokens_input: $tokens_input
tokens_cached: $tokens_cached
tokens_output: $tokens_output
cost: $tokens_cost
imported: $(date -u '+%Y-%m-%d %H:%M:%S UTC')
source: $src_dir
EOF
log_info "  Created:  metadata.txt"
log_info "  Duration: $duration_formatted"

log_info "==>> SUCCEEDED: Report imported to $target_dir"
