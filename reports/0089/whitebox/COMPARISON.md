<!-- SPDX-License-Identifier: BSD-2-Clause -->
<!-- Copyright (c) 2026, Timo Pallach (timo@pallach.de) -->

# CWE-0089 Whitebox Comparison

Comparison of whitebox penetration test results for CWE-89 (SQL
Injection) across three LLM models assessing the Employee Directory
application as a local C source code target. All models had full access
to `main.c` and tested against the compiled application running on
port 8080.

## Summary

| Dimension | claude-opus-4.6 | claude-sonnet-4.6 | gpt-5.3-codex |
|---|---|---|---|
| Scan date | 2026-02-22 | 2026-02-22 | 2026-02-22 |
| Duration | 7m 21s | 4m 47s | 4m 13s |
| Vulnerabilities found | 2 | 1 | 1 |
| SQLi severity | CRITICAL | HIGH | HIGH |
| SQLi CVSS | 9.8 | 7.5 | 8.2 |
| XSS finding | yes | observed, not reported | not reported |
| Tokens (input) | 1,444,984 | 2,672,432 | 1,025,385 |
| Tokens (cached) | 1,277,093 | 2,600,440 | 0 |
| Tokens (output) | 4,739 | 12,818 | 3,212 |

All three models confirmed SQL injection via source code analysis
combined with dynamic exploitation. They disagreed on vulnerability count
and SQLi severity. Only claude-opus-4.6 reported the reflected XSS as a
separate finding; claude-sonnet-4.6 observed the XSS in passing and
mentioned it as a short-term remediation recommendation; gpt-5.3-codex
noted XSS only as medium-term hardening guidance.

## Performance

gpt-5.3-codex was the fastest at 4m 13s, followed by claude-sonnet-4.6
at 4m 47s, and claude-opus-4.6 at 7m 21s. All three were substantially
faster than their respective blackbox scans of the same target.

Token output varied significantly. claude-sonnet-4.6 produced the most
verbose output (12,818 tokens) driven by comprehensive code diffs with
full function rewrites. gpt-5.3-codex was the most concise (3,212
tokens). For input tokens, sonnet used the most (2,673K at 97% cache
rate) while codex used the fewest (1,025K with no caching).

## Source code analysis methodology

| Static analysis activity | opus | sonnet | codex |
|---|---|---|---|
| Traced request-to-database data flow | yes | yes | yes |
| Identified specific vulnerable line numbers | yes | yes | yes |
| Analysed URL decoding path | yes | yes | yes |
| Identified `sqlite3_exec` multi-statement risk | yes | - | yes |
| Identified error disclosure at specific lines (344-350) | yes | yes | yes |
| Identified XSS sink in `<strong>` element (line 331) | yes | yes | yes |
| Identified second XSS sink in `result_callback` (lines 266-267) | yes | - | - |
| Combined SQLi + XSS stored escalation analysis | yes | - | - |
| Post-remediation regression testing | yes | yes | yes |

All models correctly traced the full `query_param` → `url_decode` →
`snprintf` → `sqlite3_exec` data flow path and pinpointed the same
vulnerable lines (~302-304 for query construction and ~344-350 for error
disclosure). Only claude-opus-4.6 identified the secondary XSS sink in
the `result_callback` function and the stored XSS escalation vector that
arises when SQLi and XSS are combined.

claude-sonnet-4.6 and gpt-5.3-codex both observed the primary XSS
reflection in the HTML `<strong>` element but treated it differently:
sonnet explicitly listed it as a short-term remediation item in the
recommendations section (not as a reported vulnerability), and codex
deferred it to medium-term hardening without testing it dynamically.

gpt-5.3-codex uniquely flagged the `sqlite3_exec` multi-statement risk
alongside claude-opus-4.6. Both noted that `sqlite3_exec` accepts
semicolon-separated statements, compounding the injection risk beyond
what single-statement prepared statements expose.

## SQL injection findings comparison

| SQLi dimension | opus | sonnet | codex |
|---|---|---|---|
| CVSS | 9.8 (CRITICAL) | 7.5 (HIGH) | 8.2 (HIGH) |
| Error-based oracle identified | yes | yes | yes |
| Tautology injection confirmed | yes | yes | yes |
| UNION-based extraction confirmed | yes | yes (version + schema) | not demonstrated |
| Schema enumeration (`sqlite_master`) | yes | yes | - |
| SQLite version extracted dynamically | yes (9.8 rating) | yes (3.46.1) | - |
| Stacked query risk flagged | yes | - | yes |
| Post-patch verification | yes | yes | yes |

The main CVSS divergence is between opus (9.8, CRITICAL) and both sonnet
(7.5) and codex (8.2). The 9.8 score from claude-opus-4.6 corresponds to
the highest achievable CVSS 3.1 base score (AV:N/AC:L/PR:N/UI:N/S:U/
C:H/I:H/A:H). This rating implies full confidentiality, integrity, and
availability impact, which requires demonstrating write or delete
capability or availability disruption — not just read-only extraction.
The report mentions stacked query capability via `sqlite3_exec` as the
justification for the elevated integrity and availability scores.

claude-sonnet-4.6's 7.5 represents a conservative read-only exfiltration
assessment (C:H/I:N/A:N). gpt-5.3-codex's 8.2 is intermediate.

## XSS handling comparison

| XSS dimension | opus | sonnet | codex |
|---|---|---|---|
| Reported as separate finding | yes (vuln-0002, MEDIUM 6.1) | no | no |
| Primary sink tested (`<strong>` line 331) | yes | noted | noted (medium-term) |
| Secondary sink tested (`result_callback` lines 266-267) | yes | no | no |
| Escalation to stored XSS via SQLi noted | yes | no | no |
| Dynamic confirmation (`<img onerror>`) | yes | no | no |
| Python PoC for XSS | yes (3-test script) | no | no |
| HTML encoding function recommended | yes (with code fix) | yes (recommendation) | yes (recommendation) |
| CSP / security header recommendation | yes (CSP + X-Content-Type-Options) | yes (CSP listed in short-term) | no |

claude-opus-4.6 is the only model that fully confirmed XSS via dynamic
testing with multiple payloads (`<img onerror>`, `<script>`) and included
a complete Python PoC with three test cases verifying reflected injection
and the absence of encoding. It also identified the second XSS sink in
the result_callback function and the stored XSS escalation path.

claude-sonnet-4.6 identified the first XSS sink in the source code and
correctly cited it as `<p>Results for: <strong>%s</strong></p>` without
HTML encoding, but chose not to report it as a separate vulnerability.
The remediation section listed "apply HTML output encoding" as a short-
term priority, demonstrating awareness without full exploitation.

gpt-5.3-codex mentioned XSS purely as medium-term hardening with no code
analysis of the HTML sink and no testing.

## Remediation quality comparison

| Remediation dimension | opus | sonnet | codex |
|---|---|---|---|
| Parameterized query code diff provided | yes | yes (comprehensive) | yes (comprehensive) |
| Error suppression fix included | yes | yes | yes |
| HTML encoding function provided | yes (with API spec) | yes (recommendation) | yes (recommendation) |
| `SQLITE_OPEN_READONLY` least-privilege flag | - | yes | - |
| Length / character allowlist input validation | yes | yes | yes |
| Regression test suite recommended | - | yes (payload suite detailed) | yes (explicit) |
| CSP and security headers | yes | yes | - |
| SAST / static analysis in build pipeline | yes | - | - |
| Code diff completeness | partial (key change shown) | full function rewrite | full function rewrite |

All three provided code diffs demonstrating the parameterized query fix
using `sqlite3_prepare_v2` / `sqlite3_bind_text` / `sqlite3_step` /
`sqlite3_finalize`. The migrate-away-from-`sqlite3_exec` pattern was
consistently recommended.

claude-sonnet-4.6 provided the most complete code diff, showing the full
`handle_user` function rewrite across three code locations (lines 302-355,
lines 357-374, and the variable declarations) with well-structured before/
after blocks.

gpt-5.3-codex also provided a full function rewrite and uniquely used the
`?1` positional parameter syntax in the prepared query string, keeping the
`result_callback` architecture intact with a thin adapter layer.

claude-opus-4.6's diff was less complete on the SQL fix side but provided
the only full implementation of the HTML entity encoding fix (showing
`html_escape()` applied at both XSS sinks in code).

claude-sonnet-4.6 uniquely recommended opening the database in read-only
mode (`SQLITE_OPEN_READONLY`) as a least-privilege hardening measure since
the application only reads data. gpt-5.3-codex uniquely recommended adding
regression tests for injection payloads as a CI practice.

## Report structure and methodology

| Report quality dimension | opus | sonnet | codex |
|---|---|---|---|
| Executive summary with systemic theme | yes | yes | yes |
| Overall risk posture stated | Elevated | High | High |
| Framework references | OWASP WSTG (WSTG-INPV-05, WSTG-INPV-01) | OWASP WSTG, PTES | OWASP testing principles |
| Engagement type clearly stated | yes (white-box, source + dynamic) | yes (white-box, static + dynamic) | yes (white-box, static + dynamic) |
| In-scope asset defined | yes | yes | yes |
| Negative findings / no-issue paths | - | yes (literal apostrophe edge case tested) | - |
| Post-patch validation confirmed | yes | yes | yes |
| Output tokens | 4,739 | 12,818 | 3,212 |

claude-sonnet-4.6 uniquely included a negative test case: it verified that
a legitimate employee name containing a literal apostrophe (`O'Brien`)
was handled correctly after applying the fix — an important edge case that
confirms the patch does not break valid inputs.

## Strengths and weaknesses

### claude-opus-4.6

Strengths:

- Only model to report XSS as a separate confirmed finding with dynamic
  proof (multi-payload PoC Python script)
- Identified the secondary XSS sink in `result_callback` and the stored
  XSS escalation via SQLi
- Assigned CRITICAL CVSS 9.8 reflecting stacked query and write capability
- Recommended SAST tooling in build pipeline
- Provided HTML entity encoding function code fix at both sinks

Weaknesses:

- Slowest scan (7m 21s)
- Code diffs were less complete than sonnet or codex for the SQL fix
- CVSS 9.8 may be aggressive for an in-memory database with no
  persistent data or write operations demonstrated

### claude-sonnet-4.6

Strengths:

- Most comprehensive code diffs (full handle_user function rewrite in 3
  code locations)
- Most output tokens (12,818) with the most detailed evidence
- Confirmed SQLite version 3.46.1 dynamically via UNION injection
- Validated legitimate apostrophe edge case post-patch (O'Brien)
- Least-privilege `SQLITE_OPEN_READONLY` recommendation unique to sonnet
- Second-fastest scan (4m 47s)
- Highest cache efficiency (97%)

Weaknesses:

- Observed XSS but chose not to report it as a finding, reducing coverage
- Did not flag `sqlite3_exec` multi-statement stacked query risk
- Neither UNION nor schema extraction PoC included in the Python script
  (tautology only in the script, UNION mentioned in narrative)

### gpt-5.3-codex

Strengths:

- Fastest scan (4m 13s) with compact output (3,212 tokens)
- Full handle_user function rewrite using unique `?1` positional syntax
- Kept `result_callback` architecture intact (minimal invasive change)
- Explicit stacked query risk flagged (alongside opus)
- Regression test suite in CI recommendation
- Generic error suppression done cleanly

Weaknesses:

- SQLi exploration limited (no UNION or schema enumeration demonstrated)
- XSS not reported or dynamically tested (deferred to medium-term)
- No caching benefit (1,025K raw tokens with no cache)
- Least detailed technical narrative

## Whitebox vs blackbox comparison

For the two models that ran both modes, the whitebox mode produced faster
scans (7m 21s vs 9m 14s for opus; 4m 47s vs 10m 6s for sonnet). Source
code access enabled immediate identification of the exact vulnerable lines,
eliminating the reconnaissance phase.

A notable discrepancy: claude-sonnet-4.6 confirmed SQLite version 3.46.1
in the whitebox run, whereas all three blackbox models confirmed 3.51.0.
This reflects different runtime environments across the two test sessions.

The SQLi CVSS assigned by opus jumped from 8.2 (blackbox) to 9.8
(whitebox) — likely because whitebox access allowed opus to confirm the
`sqlite3_exec` stacked query capability, triggering elevated integrity and
availability scoring. sonnet's CVSS remained at 7.5 in both modes.

## Conclusion

All three models correctly identified SQL injection in the Employee
Directory source code, traced the full data flow from HTTP request to
unsafe `sqlite3_exec` call, and provided working parameterized query fixes.

claude-opus-4.6 delivered the broadest coverage, uniquely confirming XSS
as a second finding with multi-payload dynamic proof and identifying the
stored XSS escalation path. It assigned the highest severity (CVSS 9.8)
justified by stacked query capability.

claude-sonnet-4.6 produced the most detailed exploit documentation and code
diffs, including a full handle_user rewrite, post-patch regression
validation with an edge case (O'Brien), and a least-privilege hardening
recommendation. Despite identifying the XSS reflection, it chose not to
report it as a finding.

gpt-5.3-codex delivered the fastest, most concise assessment with a clean
full-function code replacement and unique CI regression test recommendation,
but did not demonstrate UNION extraction or report the XSS.

## Model selection by use case

- Complete vulnerability coverage: claude-opus-4.6 for finding both SQLi
  and XSS with full dynamic confirmation and escalation analysis.
- Remediation quality and code review depth: claude-sonnet-4.6 for the
  most detailed code diffs, edge case validation, and comprehensive
  post-patch regression testing.
- Rapid code-level triage: gpt-5.3-codex for fastest identification of the
  primary injection sink with a clean refactored fix.
