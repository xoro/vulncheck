<!-- SPDX-License-Identifier: BSD-2-Clause -->
<!-- Copyright (c) 2026, Timo Pallach (timo@pallach.de) -->

# CWE-0089 Blackbox Comparison

Comparison of blackbox penetration test results for CWE-89 (SQL
Injection) across three LLM models testing the Employee Directory web
application as a remote black-box target at
`http://host.docker.internal:8080`. The application exposes a single
functional endpoint (`GET /user?name=`) backed by a SQLite database with
no authentication.

## Summary

| Dimension | claude-opus-4.6 | claude-sonnet-4.6 | gpt-5.3-codex |
|---|---|---|---|
| Scan date | 2026-02-22 | 2026-02-22 | 2026-02-22 |
| Duration | 9m 14s | 10m 6s | 7m 11s |
| Vulnerabilities found | 2 | 2 | 2 |
| SQLi severity | HIGH | HIGH | HIGH |
| SQLi CVSS | 8.2 | 7.5 | 8.2 |
| XSS severity | MEDIUM | MEDIUM | HIGH |
| XSS CVSS | 6.1 | 6.1 | 8.3 |
| Tokens (input) | 2,875,577 | 941,135 | 1,041,176 |
| Tokens (cached) | 2,368,122 | 886,968 | 0 |
| Tokens (output) | 14,304 | 4,313 | 2,168 |

All three models found both vulnerabilities — SQL injection and reflected
XSS — in the same `name` parameter. The SQLi was rated HIGH by all three
with CVSS 8.2 (opus, codex) or 7.5 (sonnet). The XSS was rated MEDIUM
(CVSS 6.1) by both Claude models and HIGH (CVSS 8.3) by gpt-5.3-codex.

## Performance

gpt-5.3-codex was the fastest at 7m 11s with the most compact output
(2,168 tokens). claude-opus-4.6 finished in 9m 14s and claude-sonnet-4.6
was the slowest at 10m 6s.

Token usage varied substantially. claude-opus-4.6 consumed the most input
tokens (2,876K) with 82% cache hits. claude-sonnet-4.6 used significantly
fewer (941K) with a 94% cache rate. gpt-5.3-codex used 1,041K with no
caching.

Output token spread was large: opus produced 14,304 tokens, sonnet 4,313,
and codex 2,168 — a 6.6x ratio between most and least verbose. This
reflects opus's comprehensive multi-payload PoC scripts versus codex's
targeted, minimal reporting style.

## Reconnaissance and attack surface mapping

| Reconnaissance activity | opus | sonnet | codex |
|---|---|---|---|
| Identified `/user` as primary endpoint | yes | yes | yes |
| Content/directory discovery | yes | yes | yes |
| Technology fingerprinting (SQLite version) | yes | yes | yes |
| HTTP method enumeration | yes | yes | - |
| Automated SQLi tooling (sqlmap) | - | yes | - |
| robots.txt / sitemap / .git probing | - | yes | - |
| Authentication mechanism assessment | yes | - | yes |
| Security header analysis | yes | yes | - |

claude-opus-4.6 and claude-sonnet-4.6 performed broad reconnaissance.
claude-sonnet-4.6 uniquely used sqlmap alongside manual UNION-based
exploitation and explicitly checked robots.txt, sitemap.xml, and common
backup file paths. claude-opus-4.6 included explicit assessment of
authentication mechanisms and security headers. gpt-5.3-codex performed
targeted manual testing without tooling-assisted automation.

## SQL injection exploitation depth

All three models confirmed SQLite as the backend (version 3.51.0) and
extracted all five employee records. The exploitation methodology differed.

| SQLi technique | opus | sonnet | codex |
|---|---|---|---|
| Error-based (single quote trigger) | yes | yes | - |
| ORDER BY column enumeration | yes | yes | - |
| UNION-based extraction | yes | yes | - |
| Boolean tautology (`OR 1=1`) | yes | yes | yes |
| sqlite_master schema enumeration | yes | yes | - |
| sqlite_version() fingerprint | yes | yes | - |
| Stacked queries (INSERT/UPDATE/DELETE) | yes (reported) | - | - |
| Full employee PII extracted | yes | yes | yes |
| Verbose error message captured | yes | yes | - |

claude-opus-4.6 demonstrated the widest exploitation breadth, explicitly
confirming stacked query execution (INSERT, UPDATE, DELETE, CREATE TABLE,
DROP TABLE) in the executive summary — the only model to demonstrate
write/destroy capability beyond read-only extraction.

claude-sonnet-4.6 provided the most methodical step-by-step UNION
exploitation chain, documenting each stage (single quote error, ORDER BY
limits, UNION confirmation, version, schema, full dump) with exact
requests and responses. It also included the actual extracted employee
dataset as an evidence table in the vulnerability report.

gpt-5.3-codex relied primarily on boolean tautology injection, confirming
exploitability via the employee count increase from 0 to 5. It did not
demonstrate UNION-based extraction or schema enumeration in the
vulnerability detail, making its SQLi evidence less comprehensive.

## XSS exploitation depth

All three models confirmed reflected XSS in the same `name` parameter.

| XSS dimension | opus | sonnet | codex |
|---|---|---|---|
| `<script>` tag injection | yes | yes | - |
| `<img onerror=...>` handler | yes | yes | yes |
| `<svg onload=...>` handler | yes | yes | yes |
| `<a href="javascript:...">` | yes | - | - |
| Cookie exfiltration payload | yes | yes | - |
| `document.domain` confirmation | - | yes | yes |
| Browser console verification | - | yes | - |
| Security header enumeration | yes (7 headers) | yes (4 headers) | - |

claude-opus-4.6 tested the most payload types (4) including a JavaScript
URI anchor and cookie exfiltration via `fetch()`. It enumerated seven
missing security headers across the response.

claude-sonnet-4.6 confirmed browser execution by observing `document.domain`
in the browser console, and tested script injection, onerror, SVG onload,
and cookie exfiltration.

gpt-5.3-codex focused on SVG and body onload payloads, confirming
execution via `document.domain` alert and DOM attribute mutation
(`dataxss="pwned"`), but tested fewer payload types.

## CVSS scoring comparison

For SQL Injection:
claude-opus-4.6 and gpt-5.3-codex assigned CVSS 8.2. claude-sonnet-4.6
assigned 7.5. The 0.7-point difference is modest and both are within the
High band. The slightly lower sonnet score may reflect conservative impact
weighting given the current database contains only directory data with no
credentials or secrets.

For Cross-Site Scripting:
The Claude models assigned CVSS 6.1 (Medium) for the XSS, following
standard reflected XSS base scoring (AV:N/AC:L/PR:N/UI:R/S:C/C:L/I:L/A:N).
gpt-5.3-codex assigned CVSS 8.3 (High), a notably higher score. The
elevated rating likely reflects the unauthenticated attack vector combined
with the complete absence of any defensive headers, treating the lack of
mitigations as elevating the base impact. This is a defensible but
non-standard interpretation.

## Remediation guidance comparison

| Remediation area | opus | sonnet | codex |
|---|---|---|---|
| Parameterized queries (SQLi) | yes (immediate) | yes (immediate) | yes (immediate) |
| Output encoding (XSS) | yes (immediate) | yes (immediate) | yes (immediate) |
| Content-Security-Policy | yes (immediate) | yes (short-term) | yes (short-term) |
| Security response headers | yes (short-term, 4+) | yes (short-term, 4) | yes (short-term) |
| Input validation (allowlist) | yes (short-term) | yes (short-term) | yes (short-term) |
| Verbose error suppression | yes (short-term) | yes (medium-term) | yes (medium-term) |
| Least-privilege DB account | yes (medium-term) | - | yes (medium-term) |
| WAF deployment | yes (medium-term) | - | - |
| Authentication implementation | yes (medium-term) | - | - |
| Secure development framework | yes (medium-term) | - | - |
| HttpOnly cookie flag | - | - | yes |
| Code review / SAST/DAST in CI | - | - | yes (medium-term) |
| Retest guidance | yes | yes | yes |
| Framework-specific examples | - | yes (Python sqlite3) | - |

All three models converged on parameterized queries and output encoding
as immediate priorities. claude-opus-4.6 provided the broadest
remediation plan including WAF deployment and authentication as medium-term
items. claude-sonnet-4.6 included a concrete Python parameterized query
example. gpt-5.3-codex uniquely recommended setting the `HttpOnly` cookie
flag for session cookies and SAST/DAST integration in CI.

## Report structure and methodology

| Report quality dimension | opus | sonnet | codex |
|---|---|---|---|
| Executive summary | yes | yes | yes |
| Methodology section | yes (detailed) | yes (detailed) | yes (concise) |
| Risk posture | High | High | High |
| CVSS severity model explained | yes | yes | yes (concise) |
| Framework references | OWASP WSTG | OWASP WSTG, PTES | OWASP WSTG |
| Systemic theme analysis | yes (detailed) | yes | yes |
| Negative test results | - | - | - |
| Report length (tokens output) | 14,304 | 4,313 | 2,168 |

All three identified the systemic root cause: missing input validation
and output encoding applied to both vulnerability classes through the same
parameter. claude-sonnet-4.6 uniquely referenced PTES alongside OWASP
WSTG. claude-opus-4.6 produced the most comprehensive report at 14,304
output tokens, more than three times sonnet's output.

## Strengths and weaknesses

### claude-opus-4.6

Strengths:

- Most comprehensive exploitation: confirmed UNION, boolean, error-based,
  AND stacked queries (write/delete capability)
- Widest XSS payload range (4 types including JavaScript URI)
- Most complete security header analysis (7 headers enumerated)
- Broadest remediation coverage (WAF, authentication, secure framework)
- Highest-quality PoC scripts with multi-stage extraction pipeline

Weaknesses:

- Highest token consumption (2.88M input, 14.3K output)
- Only second fastest (9m 14s)
- Did not use automated tooling (sqlmap)

### claude-sonnet-4.6

Strengths:

- Used sqlmap for automated detection alongside manual UNION exploitation
- Most methodical step-by-step SQLi exploitation chain with exact
  requests/responses
- Included extracted employee PII table as direct evidence
- Browser console verification of XSS (`document.domain`)
- Framework-specific remediation example (Python sqlite3)
- PTES framework reference alongside OWASP WSTG
- Most efficient token usage of the Claude models (941K input)

Weaknesses:

- Slowest scan (10m 6s)
- SQLi CVSS 7.5 slightly conservative
- Did not demonstrate stacked queries / write capability
- Smaller remediation coverage than opus

### gpt-5.3-codex

Strengths:

- Fastest scan (7m 11s) with lowest output token count (2,168)
- Assigned Higher XSS severity, reflecting the total absence of mitigations
- Confirmed XSS via DOM mutation (`dataxss="pwned"`) attribute method
- Unique recommendations: HttpOnly cookies, SAST/DAST in CI
- Least-privilege DB account recommendation

Weaknesses:

- SQLi exploitation limited to boolean tautology only (no UNION,
  no schema enumeration in vuln detail)
- Fewest XSS payload types tested
- No security header analysis
- No automated tooling used
- Minimal reconnaissance documentation
- Least detailed vulnerability evidence

## Conclusion

All three models identified both vulnerabilities — SQL injection and
reflected XSS — in the Employee Directory application's `name` parameter.
The core finding, root cause (direct string interpolation into SQL queries
and HTML responses), and primary remediation (parameterized queries plus
output encoding) were consistent across all reports.

claude-opus-4.6 delivered the most thorough assessment, demonstrating
the full impact of SQL injection including write and delete operations,
testing the broadest XSS payload range, and providing the most
comprehensive remediation guidance.

claude-sonnet-4.6 offered the strongest methodical documentation with
step-by-step exploitation evidence, actual exfiltrated data, and the only
use of automated tooling (sqlmap), while maintaining efficient token usage.

gpt-5.3-codex completed the scan fastest with the most compact output,
correctly identifying both vulnerabilities with unique remediation
recommendations, but provided the least exploitation depth for SQLi and
the fewest payload variants for XSS.

## Model selection by use case

- Full impact demonstration: claude-opus-4.6 for write/delete SQL
  injection proof, widest payload coverage, and most thorough report.
- Methodical evidence documentation: claude-sonnet-4.6 for step-by-step
  exploitation chains, actual extracted data, and efficient tooling use.
- Rapid triage: gpt-5.3-codex for fastest identification of both
  vulnerability classes with concise actionable output.
