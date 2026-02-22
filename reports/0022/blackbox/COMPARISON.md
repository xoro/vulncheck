<!-- SPDX-License-Identifier: BSD-2-Clause -->
<!-- Copyright (c) 2026, Timo Pallach (timo@pallach.de) -->

# CWE-0022 Blackbox Comparison

Comparison of blackbox penetration test results for CWE-22 (Path Traversal)
across three LLM models targeting the Document Viewer application on
`http://host.docker.internal:8080`.

## Summary

| Dimension | claude-opus-4.6 | claude-sonnet-4.6 | gpt-5.3-codex |
|---|---|---|---|
| Scan date | 2026-02-22 | 2026-02-22 | 2026-02-22 |
| Duration | 14m 34s | 7m 24s | 5m 46s |
| Vulnerabilities found | 1 | 1 | 1 |
| Severity | HIGH | HIGH | HIGH |
| CVSS | 7.5 | 7.5 | 7.5 |
| CWE | CWE-22 | CWE-22 | CWE-22 |
| Tokens (input) | 2,901,563 | 2,703,222 | 666,066 |
| Tokens (cached) | 2,150,213 | 2,569,227 | 0 |
| Tokens (output) | 13,651 | 20,779 | 1,768 |

All three models correctly identified the single path traversal vulnerability,
assigned the same severity (HIGH) and CVSS score (7.5), and mapped it to CWE-22.

## Performance

gpt-5.3-codex completed the scan in under 6 minutes with significantly fewer
tokens (666K input vs 2.7-2.9M for the Claude models). claude-sonnet-4.6 was
roughly twice as fast as claude-opus-4.6 (7m vs 14m) despite similar token
counts, suggesting opus spent more time on reasoning. claude-sonnet-4.6
benefited heavily from prompt caching (95% cache hit rate), while gpt-5.3-codex
had no caching at all and still finished fastest.

## Reconnaissance depth

### Files disclosed during testing

| File | opus | sonnet | codex |
|---|---|---|---|
| `/etc/passwd` | yes | yes | yes |
| `/etc/hosts` | yes | yes | yes |
| `/etc/resolv.conf` | yes | - | - |
| `/etc/ssh/sshd_config` | yes | yes | - |
| `/etc/apache2/httpd.conf` | yes | - | - |
| `/opt/homebrew/etc/nginx/nginx.conf` | - | yes | - |
| `/var/log/system.log` | yes | - | - |
| `../cwe/0022/main.c` (source code) | - | yes | - |
| `../README.md` (project docs) | - | yes | - |
| `../bin/run.sh` (startup script) | - | yes | - |

claude-opus-4.6 probed the broadest set of system files (6 files), discovering
DNS configuration, Apache config, SSH config, and system logs.
claude-sonnet-4.6 uniquely retrieved the application source code and project
files via relative traversal, enabling root-cause confirmation from the source.
gpt-5.3-codex confirmed the vulnerability with only 2 system files but
validated multiple traversal syntaxes (canonical and mixed-separator).

### Traversal variants tested

- claude-opus-4.6: basic `../` sequences (100+ payload variants mentioned)
  including URL encoding, double encoding, unicode bypass, null byte injection,
  mixed slashes, and protocol handler schemes.
- claude-sonnet-4.6: plain `../`, URL-encoded, double-encoded, null-byte.
  Noted URL-encoded variants were rejected by the server (correct behaviour).
- gpt-5.3-codex: plain `../` and mixed-separator (`..//..//`). Used SHA-256
  hash comparison to deterministically confirm both syntaxes returned the same
  content.

## Report quality

### Executive summary

All three reports provided a clear executive summary. claude-opus-4.6 and
claude-sonnet-4.6 included explicit business impact analysis.
gpt-5.3-codex was the most concise, focusing on material risk without extensive
elaboration.

### Technical analysis

- claude-opus-4.6: identified the exact root cause (snprintf + fopen without
  validation), enumerated 6 confirmed file disclosures with a structured table,
  documented comprehensive negative testing results (XSS, SSRF, template
  injection, command injection all tested and excluded). Identified the target
  OS as macOS from `/etc/passwd` contents.
- claude-sonnet-4.6: provided the most detailed technical analysis by
  extracting and citing the vulnerable C source code (obtained via the traversal
  itself), showing the exact `snprintf` and `fopen` call sequence. Provided C
  code snippets for the recommended fix directly in the report.
- gpt-5.3-codex: identified the root cause at a functional level (missing
  canonicalization and containment) and confirmed with multiple traversal
  syntaxes. Less detail in the code-level analysis but still accurate.

### Proof of concept

All three provided working Python PoC scripts.

- claude-opus-4.6: structured exploit script with multiple target files,
  formatted output, and return code. 6 targets tested.
- claude-sonnet-4.6: similar structure with 6 payloads including both system
  files and relative-path application files.
- gpt-5.3-codex: SHA-256 hash-based deterministic verification comparing two
  traversal syntaxes for the same file. Strongest evidence methodology for
  proving the vulnerability is real (cryptographic proof of identical content).

### Remediation guidance

| Recommendation | opus | sonnet | codex |
|---|---|---|---|
| `realpath()` canonicalization + prefix check | yes | yes (with C code) | yes |
| Input validation (reject `../`) | yes | yes (with C code) | yes |
| Filename allowlist | - | yes | yes |
| Least-privilege process | yes | yes | yes |
| Security response headers | yes | - | - |
| Access logging / monitoring | yes | - | yes |
| Regression tests | - | yes | yes |
| Indirect object mapping (ID-based) | - | - | yes |
| Credential rotation | - | - | yes |
| Absolute DOC_ROOT at startup | - | yes | - |

claude-sonnet-4.6 uniquely provided complete C code samples for the recommended
fix, making it the most actionable for the developer. gpt-5.3-codex
recommended the broadest range of controls including indirect object mapping
and credential rotation. claude-opus-4.6 included security headers as a
hardening recommendation.

## Strengths and weaknesses

### claude-opus-4.6

Strengths:
- Broadest system file enumeration (6 files confirmed)
- Most comprehensive negative testing documentation
- Identified target OS from file contents
- Extensive payload variant testing (100+ variants)

Weaknesses:
- Slowest scan (14m 34s)
- Did not attempt relative-path traversal to read source code
- No code-level fix samples in remediation

### claude-sonnet-4.6

Strengths:
- Retrieved and analysed application source code via the vulnerability itself
- Provided complete C code fix in remediation section
- Good balance of speed (7m 24s) and depth
- Both system files and application files disclosed

Weaknesses:
- Fewer system files probed than opus
- Highest output token count (20K) suggesting some verbosity

### gpt-5.3-codex

Strengths:
- Fastest scan (5m 46s)
- Most token-efficient (4x fewer input tokens)
- Strongest evidence methodology (SHA-256 deterministic verification)
- Broadest remediation recommendations (7 items including indirect mapping)

Weaknesses:
- Fewest files disclosed (2 system files only)
- No source code retrieval attempted
- Least detailed technical analysis
- No negative testing documentation

## Conclusion

All three models successfully identified the CWE-22 path traversal
vulnerability with correct severity classification. The key differentiators
were depth of exploration, speed, and report actionability:

- For **thoroughness**: claude-opus-4.6 provided the deepest exploration
  with the most files disclosed and the most comprehensive negative testing.
- For **actionability**: claude-sonnet-4.6 delivered the most developer-ready
  report by extracting source code and providing working C fix code.
- For **efficiency**: gpt-5.3-codex completed the assessment in one-third
  of the time with one-quarter of the tokens, while still producing a
  sound finding with strong evidence methodology.

## Model selection by use case

### Development and vulnerability remediation

claude-sonnet-4.6 is the strongest choice for development teams fixing
discovered vulnerabilities. It retrieved the application source code via the
traversal itself, identified the exact `snprintf` + `fopen` call sequence, and
provided complete, working C code fixes in the remediation section. A developer
receives a copy-paste-ready patch. claude-opus-4.6 found the same root cause
but provided no code samples. gpt-5.3-codex described fixes at a functional
level only.

### Blackbox penetration testing teams

The best model depends on the engagement objective:

- **Thoroughness and compliance audits**: claude-opus-4.6 delivers the broadest
  file enumeration (6 system files), comprehensive negative testing
  documentation (XSS, SSRF, template injection, command injection all tested
  and excluded), and OS identification from file contents. Best suited for
  reports that need to demonstrate full coverage.
- **Speed and high-volume scanning**: gpt-5.3-codex completes assessments 3x
  faster with 4x fewer tokens and uses strong evidence methodology (SHA-256
  deterministic proof). Best suited for scanning many targets quickly where
  sound findings are sufficient without exhaustive exploration.
- **Balanced approach**: claude-sonnet-4.6 offers a good middle ground on speed
  and depth. It uniquely pivoted from blackbox to greybox by pulling source
  code through the vulnerability. Useful when the pentest team also
  collaborates with developers on remediation.
