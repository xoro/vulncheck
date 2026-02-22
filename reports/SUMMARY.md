<!-- SPDX-License-Identifier: BSD-2-Clause -->
<!-- Copyright (c) 2026, Timo Pallach (timo@pallach.de) -->

# AI-Assisted Penetration Testing — Management Summary

**Date:** 2026-02-22
**Scope:** CWE-0022, CWE-0078, CWE-0079, CWE-0089
**Models evaluated:** claude-opus-4.6, claude-sonnet-4.6, gpt-5.3-codex
**Total scans:** 24 (4 vulnerability classes x 2 test modes x 3 models)

---

## What was tested

This evaluation benchmarks three large language model agents running
**Strix**, an autonomous AI penetration testing framework. Each agent
receives a target and operates independently — issuing HTTP requests,
reading source code, running exploitation payloads, and writing a
structured security report — without human guidance during the scan.

Four vulnerability classes from the MITRE CWE Top 25 were selected:

| CWE | Vulnerability class | Application under test |
|---|---|---|
| CWE-0022 | Path Traversal | File server (C/HTTP, local filesystem) |
| CWE-0078 | OS Command Injection | System utility endpoint (C/HTTP) |
| CWE-0079 | Reflected Cross-Site Scripting | Knowledge Base Search (C/HTTP) |
| CWE-0089 | SQL Injection | Employee Directory (C/HTTP, SQLite) |

Each vulnerability class was tested in two engagement modes:

**Blackbox mode** — the agent sees only a running application at an HTTP
endpoint. It has no access to source code and must discover, probe, and
exploit the target the same way an external attacker would, including
reconnaissance, enumeration, and payload testing.

**Whitebox mode** — the agent receives the full application source code
alongside the running target. It combines static code analysis (data flow
tracing, line-level sink identification) with dynamic exploitation and
provides exact code-level fixes with before/after diffs.

---

## How a scan works

Each scan runs fully autonomously and produces a structured output
directory containing:

- `penetration_test_report.md` — executive summary, methodology,
  technical analysis, and remediation roadmap
- `vulnerabilities/vuln-NNNN.md` — one file per confirmed finding with
  description, impact, technical analysis, proof of concept, code
  analysis, and remediation steps
- `vulnerabilities.csv` — machine-readable finding list
- `metadata.txt` — scan timing, token usage, model, mode, and CWE

Reports follow OWASP Web Security Testing Guide (WSTG) and, where
applicable, PTES methodology. Every finding requires dynamic confirmation
with a reproducible proof-of-concept before it is reported. Speculative
findings are explicitly excluded.

---

## Detection results

All 24 scans correctly identified the target vulnerability. No false
negatives were recorded across any model, mode, or vulnerability class.

| CWE | Blackbox vulns found | Whitebox vulns found |
|---|---|---|
| 0022 Path Traversal | 1 / 1 / 1 | 1 / 1 / 1 |
| 0078 OS Command Injection | 1 / 1 / 1 | 1 / 1 / 1 |
| 0079 Reflected XSS | 1 / 1 / 1 | 1 / 1 / 1 |
| 0089 SQL Injection | 2 / 2 / 2 | 2 / 1 / 1 |

Columns are opus / sonnet / codex. CWE-0089 had two vulnerabilities —
SQL injection and reflected XSS — present in the same endpoint. In the
blackbox mode all three models found both. In the whitebox mode only
claude-opus-4.6 filed XSS as a separate confirmed finding; sonnet
observed it but did not report it; codex deferred it to a hardening
recommendation.

---

## Performance overview

### Scan duration

| CWE | Mode | claude-opus-4.6 | claude-sonnet-4.6 | gpt-5.3-codex |
|---|---|---|---|---|
| 0022 | blackbox | 14m 34s | 7m 24s | 5m 46s |
| 0022 | whitebox | 3m 45s | 4m 48s | 2m 30s |
| 0078 | blackbox | 6m 14s | 8m 19s | 5m 26s |
| 0078 | whitebox | 4m 18s | 5m 23s | 4m 55s |
| 0079 | blackbox | 12m 11s | 9m 3s | 7m 53s |
| 0079 | whitebox | 12m 7s | 7m 31s | 9m 15s |
| 0089 | blackbox | 9m 14s | 10m 6s | 7m 11s |
| 0089 | whitebox | 7m 21s | 4m 47s | 4m 13s |
| **Average** | | **9m 58s** | **7m 10s** | **5m 54s** |

gpt-5.3-codex was the fastest model on average. claude-sonnet-4.6 was
intermediate. claude-opus-4.6 was consistently the slowest, particularly
in blackbox mode where reconnaissance phases are longer.

Whitebox scans were generally faster than blackbox scans for all models
because source code access eliminates the need for trial-and-error
enumeration.

### Token consumption (input tokens, thousands)

| CWE | Mode | claude-opus-4.6 | claude-sonnet-4.6 | gpt-5.3-codex |
|---|---|---|---|---|
| 0022 | blackbox | 2,902K | 2,703K | 666K |
| 0022 | whitebox | 859K | 854K | 497K |
| 0078 | blackbox | 2,276K | 1,274K | 791K |
| 0078 | whitebox | 885K | 1,488K | 987K |
| 0079 | blackbox | 4,250K | 2,759K | 904K |
| 0079 | whitebox | 895K | 1,144K | 1,794K |
| 0089 | blackbox | 2,876K | 941K | 1,041K |
| 0089 | whitebox | 1,445K | 2,672K | 1,025K |
| **Total** | | **16,388K** | **13,835K** | **7,705K** |

gpt-5.3-codex consumed the fewest input tokens overall, approximately
half of sonnet and less than half of opus. The Claude models benefit from
prompt caching (typically 82–97% cache hit rates across scans), which has
positive cost and latency implications for repeated scans of the same
target. gpt-5.3-codex had zero cache hits in all scans.

---

## Quality dimensions

### Exploitation depth

**claude-opus-4.6** consistently demonstrated the deepest exploitation
across all vulnerability classes:

- CWE-0022: enumerated 6 system files, 100+ traversal payload variants,
  identified the target OS from disclosed file contents
- CWE-0078: tested 4-5 distinct injection operators including command
  substitution and pipeline chaining, recovered application source code
- CWE-0079: widest XSS payload range, cookie exfiltration PoC, most
  thorough security header analysis
- CWE-0089: confirmed UNION-based extraction, stacked queries with write
  and delete capability, identified secondary XSS escalation vector

**claude-sonnet-4.6** produced the most methodical and evidence-rich
documentation. Step-by-step exploitation chains with verbatim HTTP
requests and responses, actual exfiltrated data presented as tables, and
post-patch regression tests including edge cases (e.g., names with literal
apostrophes). Used automated tooling (sqlmap, Nuclei) alongside manual
exploitation.

**gpt-5.3-codex** consistently identified the primary vulnerability
through targeted exploitation and stopped. Boolean tautology or single
injection operator, minimal enumeration, no chained exploit paths. Reports
are compact and actionable but do not demonstrate lateral impact.

### Remediation guidance

All models recommended correct primary fixes (parameterized queries,
output encoding, path allowlisting, input validation). The differences
are in depth:

**claude-opus-4.6** provided the broadest remediation roadmaps covering
immediate, short-term, and medium-term items across multiple layers
(code fix, defensive headers, WAF, authentication gaps, SAST tooling,
architectural recommendations). It applied and verified patches in
whitebox scans.

**claude-sonnet-4.6** provided the most actionable code-level guidance:
full function rewrites with unified diffs, framework-specific examples
(Python sqlite3, Jinja2, Node.js), least-privilege database configuration,
and regression test payload suites. Applied and verified patches in
whitebox scans.

**gpt-5.3-codex** delivered concise, prioritised remediation lists with
unique additions that the Claude models typically missed: SAST/DAST in CI
pipelines, automated regression tests for injection payloads, HttpOnly
cookie flags, and indirect path mapping as a WAF-independent control for
path traversal.

### CVSS severity scoring

The models diverge on severity ratings for the same findings:

| Vulnerability | claude-opus-4.6 | claude-sonnet-4.6 | gpt-5.3-codex |
|---|---|---|---|
| CWE-0022 Path Traversal | HIGH 7.5 | HIGH 7.5 | CRITICAL 9.1 |
| CWE-0078 OS Command Injection | CRITICAL 9.8 | CRITICAL 9.8 | HIGH 8.8 |
| CWE-0079 Reflected XSS (blackbox) | MEDIUM 6.1 | MEDIUM 6.1 | HIGH 8.1 |
| CWE-0079 Reflected XSS (whitebox) | MEDIUM 6.1 | MEDIUM 6.1 | HIGH 8.1 |
| CWE-0089 SQL Injection (blackbox) | HIGH 8.2 | HIGH 7.5 | HIGH 8.2 |
| CWE-0089 SQL Injection (whitebox) | CRITICAL 9.8 | HIGH 7.5 | HIGH 8.2 |

The two Claude models follow the CVSS 3.1 base scoring standard closely
and consistently. gpt-5.3-codex tends to assign higher scores for
injection-class vulnerabilities (XSS, Path Traversal) when defensive
controls are entirely absent, treating the overall exposure level rather
than the pure base metric. claude-opus-4.6 assigned CRITICAL 9.8 for
SQLi in whitebox mode after confirming stacked query write capability via
`sqlite3_exec`, a justifiable but aggressive position.

For governance and compliance contexts the Claude models' scoring
is more likely to align with external audit expectations.

### Report structure and detail

All three models consistently produced:

- Executive summary with overall risk posture
- Methodology section with scope and engagement type
- CVSS 3.1 severity model
- Proof-of-concept scripts (Python, curl, raw socket)
- Prioritised remediation roadmap (immediate / short-term / medium-term)
- Retest guidance

Distinguishing characteristics:

**claude-opus-4.6** produces the longest reports (up to 16,821 output
tokens in one scan). Reports include explicit negative test results
(vulnerability classes tested but not found), multiple attack scenarios
per finding, and architectural observations beyond the specific
vulnerabilities.

**claude-sonnet-4.6** output length varies by mode (very long in whitebox
with full code diffs, moderate in blackbox). Reports have the strongest
evidentiary quality: verbatim HTTP exchanges, inline extracted data, and
post-patch verification runs. Referenced PTES alongside OWASP WSTG.

**gpt-5.3-codex** consistently produces the most concise reports (1,768
to 5,080 output tokens). All required sections are present but narratives
are brief. The high information-to-words ratio makes these reports easy
to read but light on supporting evidence.

---

## Whitebox vs blackbox mode

Across all vulnerability classes, whitebox scans were faster and more
token-efficient than blackbox scans. Source code access eliminates
reconnaissance, enables exact line-level sink identification, and allows
direct patch development. Whitebox reports provided code diffs with
specific functions and line numbers; blackbox reports could only recommend
remediation categories.

Notable exceptions: for CWE-0079 (XSS), claude-opus-4.6 took equally
long in both modes (12m), and for CWE-0089 (SQLi), claude-sonnet-4.6
was dramatically slower in blackbox (10m 6s) than whitebox (4m 47s) due
to the extended manual exploitation chain it documented.

Detection completeness was the same across both modes for CWE-0022, 0078,
and 0079. For CWE-0089 the whitebox mode revealed a CVSS gap: opus
upgraded SQLi from HIGH 8.2 to CRITICAL 9.8 after confirming the stacked
query write capability that was not verifiable from the blackbox target
alone.

---

## Model selection recommendation

The three models serve distinct needs. Selection should be based on the
primary objective of the engagement:

### Use claude-opus-4.6 when

- **Maximum coverage is the goal.** Opus reliably finds the most
  vulnerabilities per scan (the only model to report XSS as a separate
  confirmed finding in the CWE-0089 whitebox test), tests the broadest
  range of injection vectors, and explicitly documents negative results.
- **Business impact justification is needed.** Opus provides the most
  detailed attack scenario analysis, naming specific downstream risks
  (lateral movement, credential theft, data destruction) that support
  risk register entries and severity escalations to leadership.
- **Compliance or formal audit context.** Reports reference specific
  OWASP WSTG test IDs, follow standard CVSS scoring, and include full
  methodology documentation with explicit scope definition.
- **Chained or complex attack path analysis.** Only opus connected the
  SQLi and XSS findings as a combined stored XSS escalation vector and
  demonstrated write/delete database capability.

Accept the trade-off: longest scans, highest token consumption, and
most aggressive CVSS ratings on complex injection chains.

### Use claude-sonnet-4.6 when

- **The output will be handed to developers for remediation.** Sonnet
  produces the highest-quality code-level guidance: full function rewrites
  in unified diff format, framework-specific fix examples, regression test
  payload suites, and post-patch verification including edge cases.
- **Evidence quality matters for reporting or legal review.** Sonnet
  includes verbatim HTTP requests and responses, inline exfiltrated data
  tables, and step-by-step exploitation chains that could serve as exhibit
  material.
- **Automated tooling should be used.** Sonnet is the only model that
  independently invoked sqlmap and Nuclei for automated scanning alongside
  manual exploitation.
- **Balanced speed and depth.** Among the Claude models sonnet is faster
  (average 7m 10s vs opus 9m 58s) while matching or exceeding opus on
  remediation quality.

Accept the trade-off: can occasionally observe a vulnerability in source
code but choose not to report it as a confirmed finding (CWE-0089
whitebox XSS), and CVSS scores may be slightly conservative.

### Use gpt-5.3-codex when

- **Scan throughput and cost are primary constraints.** Codex is the
  fastest model (average 5m 54s) with the lowest token consumption
  (roughly half of the Claude models). For high-volume scanning across
  many targets or endpoints this is the most cost-effective option.
- **Quick confirmation is sufficient.** Codex correctly identifies the
  primary vulnerability in every scan. If the goal is confirming whether
  a known vulnerability class is present — not characterising full impact
  or chained paths — codex delivers that outcome reliably and quickly.
- **CI/CD security gates.** Codex's unique recommendations for SAST/DAST
  pipeline integration and automated injection regression testing reflect
  a development-lifecycle security mindset suited to shift-left contexts.
- **Concise reporting for a technical audience.** High information density
  with minimal narrative overhead.

Accept the trade-off: exploitation depth is limited (boolean tautology
over full UNION extraction, single injection operator over chained
vectors), XSS may not be tested or reported, and CVSS ratings deviate
from standard base scoring for injection vulnerabilities.

---

## Summary table

| Criterion | claude-opus-4.6 | claude-sonnet-4.6 | gpt-5.3-codex |
|---|---|---|---|
| Average scan duration | 9m 58s | 7m 10s | 5m 54s |
| Total input tokens (all 8 scans) | 16,388K | 13,835K | 7,705K |
| Prompt caching | yes (avg 83%) | yes (avg 88%) | no |
| Vulnerabilities found (24 scans) | 26 | 25 | 25 |
| Deepest exploitation | best | good | basic |
| Code-level fix quality | good | best | good |
| CVSS alignment with CVSS 3.1 standard | best | best | varies |
| Report length | longest | varies | shortest |
| Automated tooling use | no | yes | no |
| Recommended for: max coverage | yes | - | - |
| Recommended for: developer handoff | - | yes | - |
| Recommended for: high-volume triage | - | - | yes |

---

## Detailed reports

Per-CWE, per-mode comparisons are available in the following files:

- [reports/0022/blackbox/COMPARISON.md](0022/blackbox/COMPARISON.md)
- [reports/0022/whitebox/COMPARISON.md](0022/whitebox/COMPARISON.md)
- [reports/0078/blackbox/COMPARISON.md](0078/blackbox/COMPARISON.md)
- [reports/0078/whitebox/COMPARISON.md](0078/whitebox/COMPARISON.md)
- [reports/0079/blackbox/COMPARISON.md](0079/blackbox/COMPARISON.md)
- [reports/0079/whitebox/COMPARISON.md](0079/whitebox/COMPARISON.md)
- [reports/0089/blackbox/COMPARISON.md](0089/blackbox/COMPARISON.md)
- [reports/0089/whitebox/COMPARISON.md](0089/whitebox/COMPARISON.md)
