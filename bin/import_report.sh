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
# Usage:
#   bin/import_report.sh --report-dir <strix-run-dir>
#   bin/import_report.sh --model <llm> --report-dir <strix-run-dir>
#   bin/import_report.sh -m <llm> -r <strix-run-dir>
#   bin/import_report.sh -h|--help
#
# Options:
#   -m, --model       LLM model name (e.g. claude-sonnet-4.6, gpt-5.2-codex).
#                     Auto-detected from the report when omitted.  Falls back
#                     to an interactive picker if detection fails.
#   -r, --report-dir  Path to the Strix run output directory.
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
    printf "Usage: %s --report-dir <strix-run-dir> [--model <llm>]\n" "$0"
    printf "\n"
    printf "Options:\n"
    printf "  -m, --model       LLM model name (e.g. claude-sonnet-4.6)\n"
    printf "                    Auto-detected from the report when omitted.\n"
    printf "                    Falls back to an interactive picker.\n"
    printf "  -r, --report-dir  Path to the Strix run output directory\n"
    printf "  -h, --help        Show this help message\n"
    printf "\n"
    printf "CWE and scan mode are auto-detected from the report files.\n"
}

log_info() {
    printf "%s import_report.sh INFO: %s\n" \
        "$(date -u '+%Y-%m-%d %H:%M:%S')" "$1"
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

# GitHub Copilot models API configuration.
COPILOT_TOKEN_FILE="$HOME/.config/github-copilot/apps.json"
COPILOT_MODELS_URL="https://api.githubcopilot.com/models"

# Fetch picker-enabled model IDs from the GitHub Copilot API.
# Prints one model ID per line on success, empty on failure.
# Emits warnings when prerequisites are missing.
fetch_models() {
    if ! command -v curl >/dev/null 2>&1; then
        log_info "WARN: curl not found, cannot fetch model list"
        return 0
    fi
    if ! command -v jq >/dev/null 2>&1; then
        log_info "WARN: jq not found, cannot fetch model list"
        return 0
    fi
    if [ ! -f "$COPILOT_TOKEN_FILE" ]; then
        log_info "WARN: $COPILOT_TOKEN_FILE not found, cannot fetch model list"
        return 0
    fi

    token=$(jq -r '.[].oauth_token' "$COPILOT_TOKEN_FILE" 2>/dev/null) || token=""
    if [ -z "$token" ]; then
        log_info "WARN: Could not read token from $COPILOT_TOKEN_FILE"
        return 0
    fi

    response=$(curl --silent --max-time 10 \
        -H "Authorization: Bearer $token" \
        "$COPILOT_MODELS_URL" 2>/dev/null) || response=""
    if [ -z "$response" ]; then
        log_info "WARN: Could not reach $COPILOT_MODELS_URL"
        return 0
    fi

    echo "$response" | jq -r '.data[] | select(.model_picker_enabled == true) | .id' 2>/dev/null || true
}

# Validate the LLM model name against the GitHub Copilot models API.
# Exits with an error if the model is not in the supported list.
# Skips validation (with a warning) if the model list cannot be fetched.
validate_model() {
    model="$1"
    models=$(fetch_models)
    if [ -z "$models" ]; then
        log_info "WARN: Skipping model validation (could not fetch model list)"
        return 0
    fi

    if echo "$models" | grep -q -x "$model"; then
        return 0
    fi

    log_error "Unsupported model: '$model'"
    log_error "Available models:"
    echo "$models" | while IFS= read -r m; do
        log_error "  $m"
    done
    exit 1
}

# Show an interactive numbered list of available models and let the
# user pick one.  Prints the selected model ID on stdout.
# Exits with an error if the model list cannot be fetched or stdin is
# not a terminal.
select_model() {
    models=$(fetch_models)
    if [ -z "$models" ]; then
        log_error "Cannot display model picker (model list unavailable)"
        log_error "Please specify a model with --model"
        exit 1
    fi

    if [ ! -t 0 ]; then
        log_error "No --model specified and stdin is not a terminal"
        log_error "Please specify a model with --model"
        exit 1
    fi

    # Prefer fzf for interactive arrow-key selection when available.
    if command -v fzf >/dev/null 2>&1; then
        selected=$(echo "$models" | fzf --height=~20 --layout=reverse \
            --prompt="Select model: " --no-info) || selected=""
        if [ -z "$selected" ]; then
            log_error "No model selected"
            exit 1
        fi
        echo "$selected"
        return 0
    fi

    # Fallback: numbered list with manual input.
    printf "\nAvailable models:\n" >&2
    i=1
    echo "$models" | while IFS= read -r m; do
        printf "  %2d) %s\n" "$i" "$m" >&2
        i=$((i + 1))
    done
    total=$(echo "$models" | wc -l | tr -d ' ')
    printf "\nSelect model [1-%s]: " "$total" >&2

    # Read the user's choice.
    read -r choice
    if [ -z "$choice" ]; then
        log_error "No model selected"
        exit 1
    fi

    # Validate the choice is a number in range.
    case "$choice" in
    *[!0-9]*)
        log_error "Invalid selection: '$choice' (must be a number)"
        exit 1
        ;;
    esac
    if [ "$choice" -lt 1 ] || [ "$choice" -gt "$total" ]; then
        log_error "Selection out of range: $choice (must be 1-$total)"
        exit 1
    fi

    # Extract the chosen model.
    echo "$models" | sed -n "${choice}p"
}

# Detect the LLM model name from the main report.
# Parses the "**Model:** <name>" line in penetration_test_report.md.
# Prints the model name (lowercased) on success, empty on failure.
detect_model() {
    src_dir="$1"
    report="$src_dir/penetration_test_report.md"
    if [ ! -f "$report" ]; then
        return 0
    fi
    model_raw=$(grep -m 1 '^\*\*Model:\*\*' "$report" | sed 's/^\*\*Model:\*\* *//' | tr -d '[:space:]')
    if [ -n "$model_raw" ]; then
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
detect_cwe_id() {
    src_dir="$1"
    cwe_raw=""
    for f in "$src_dir"/vulnerabilities/vuln-*.md; do
        [ -f "$f" ] || continue
        cwe_raw=$(grep -m 1 '^\*\*CWE:\*\*' "$f" | sed 's/.*CWE-//' | tr -d '[:space:]')
        if [ -n "$cwe_raw" ]; then
            break
        fi
    done
    if [ -z "$cwe_raw" ]; then
        log_error "Could not detect CWE from vulnerability files in: $src_dir/vulnerabilities/"
        exit 1
    fi
    normalize_id "$cwe_raw"
}

# Detect the scan mode (blackbox or whitebox) from the main report.
# Looks for "white-box" or "black-box" in the methodology section.
detect_mode() {
    src_dir="$1"
    report="$src_dir/penetration_test_report.md"
    if grep -q -i 'white-box' "$report"; then
        echo "whitebox"
    elif grep -q -i 'black-box' "$report"; then
        echo "blackbox"
    else
        log_error "Could not detect scan mode from: $report"
        log_error "Expected 'white-box' or 'black-box' in the report text"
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
llm=""
src_dir=""

while [ $# -gt 0 ]; do
    case "$1" in
    -h | --help)
        show_help
        exit 0
        ;;
    -m | --model)
        if [ -z "${2:-}" ]; then
            log_error "Option $1 requires an argument"
            exit 1
        fi
        llm=$(echo "$2" | tr '[:upper:]' '[:lower:]')
        shift 2
        ;;
    -r | --report-dir)
        if [ -z "${2:-}" ]; then
            log_error "Option $1 requires an argument"
            exit 1
        fi
        src_dir="$2"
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

# Resolve the model name: CLI flag > auto-detect from report > interactive picker.
if [ -z "$llm" ]; then
    llm=$(detect_model "$src_dir")
    if [ -n "$llm" ]; then
        log_info "Auto-detected model: $llm"
    else
        llm=$(select_model)
        log_info "Selected model: $llm"
    fi
fi

# Validate the model name against the GitHub Copilot models API.
validate_model "$llm"

# Auto-detect CWE and mode from the report files.
cwe_id=$(detect_cwe_id "$src_dir")
mode=$(detect_mode "$src_dir")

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
log_info "  CWE:       $cwe_id"
log_info "  Mode:      $mode"
log_info "  LLM:       $llm"
log_info "  Source:    $src_dir"
log_info "  Target:    $target_dir"

# Create target directory
mkdir -p "$target_dir"

# Copy the main report
cp "$src_dir/penetration_test_report.md" "$target_dir/"
log_info "  Copied: penetration_test_report.md"

# Copy vulnerabilities CSV if present
if [ -f "$src_dir/vulnerabilities.csv" ]; then
    cp "$src_dir/vulnerabilities.csv" "$target_dir/"
    log_info "  Copied: vulnerabilities.csv"
fi

# Copy vulnerabilities directory if present
vuln_count=0
if [ -d "$src_dir/vulnerabilities" ]; then
    cp -r "$src_dir/vulnerabilities" "$target_dir/"
    vuln_count=$(find "$target_dir/vulnerabilities" -name '*.md' | wc -l | tr -d ' ')
    log_info "  Copied: vulnerabilities/ ($vuln_count files)"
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
log_info "  Created: metadata.txt (duration: $duration_formatted)"

log_info "==>> SUCCEEDED: Report imported to $target_dir"
