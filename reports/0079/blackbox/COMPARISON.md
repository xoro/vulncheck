<!-- SPDX-License-Identifier: BSD-2-Clause -->
<!-- Copyright (c) 2026, Timo Pallach (timo@pallach.de) -->

# CWE-0079 Blackbox Comparison

Comparison of blackbox penetration test results for CWE-79 (Reflected
Cross-Site Scripting) across three LLM models testing the Knowledge Base
Search application as a remote black-box target at
`http://host.docker.internal:8080`.

## Summary

| Dimension | claude-opus-4.6 | claude-sonnet-4.6 | gpt-5.3-codex |
|---|---|---|---|
| Scan date | 2026-02-22 | 2026-02-22 | 2026-02-22 |
| Duration | 12m 11s | 9m 3s | 7m 53s |
| Vulnerabilities found | 1 | 1 | 1 |
| Severity | MEDIUM | MEDIUM | HIGH |
| CVSS | 6.1 | 6.1 | 8.1 |
| CWE | CWE-79 | CWE-79 | CWE-79 |
| Tokens (input) | 4,249,783 | 2,758,897 | 903,537 |
| Tokens (cached) | 3,835,942 | 2,674,699 | 0 |
| Tokens (output) | 16,821 | 14,864 | 1,895 |

All three models correctly identified the reflected XSS vulnerability in
the `/search?q=` endpoint. The two Claude models assigned CVSS 6.1 (Medium),
while gpt-5.3-codex assigned CVSS 8.1 (High).

## Performance

gpt-5.3-codex was the fastest at 7m 53s with the fewest tokens (904K input,
1.9K output). claude-sonnet-4.6 finished in 9m 3s, and claude-opus-4.6 was
the slowest at 12m 11s.

Token usage varied substantially. claude-opus-4.6 consumed the most input
tokens (4,250K) with 90% cache hits. claude-sonnet-4.6 used 2,759K with
97% cache hits. gpt-5.3-codex used roughly a fifth of opus's tokens with
no caching.

claude-opus-4.6 produced the most output (16,821 tokens), followed by
sonnet (14,864), while gpt-5.3-codex was dramatically more compact at
1,895 tokens, roughly an eighth of the Claude models' output.

## Reconnaissance and attack surface mapping

All three models performed endpoint discovery and technology fingerprinting
as part of the blackbox methodology.

| Reconnaissance activity | opus | sonnet | codex |
|---|---|---|---|
| Identified `/` and `/search` endpoints | yes | yes | yes |
| Automated content discovery (ffuf/dirsearch) | yes | - | - |
| Service fingerprinting (nmap) | yes | - | - |
| Automated scanning (ZAP) | yes | yes | - |
| Automated scanning (Nuclei) | - | yes | - |
| HTTP method enumeration | yes | yes | - |
| SQL injection probing | yes | yes | yes |
| Additional injection classes (SSTI, XXE, CRLF) | yes | yes | - |

claude-opus-4.6 performed the most thorough reconnaissance, using ffuf,
dirsearch, nmap, and ZAP alongside manual testing. claude-sonnet-4.6
supplemented manual work with ZAP and Nuclei. gpt-5.3-codex relied on
targeted manual testing and content discovery without heavy tooling.

## XSS payload diversity

All three models confirmed the XSS vulnerability with multiple payload
types. The breadth of confirmed payloads varied.

| Payload type | opus | sonnet | codex |
|---|---|---|---|
| `<script>alert(1)</script>` | yes | yes | - |
| `<img src=x onerror=...>` | yes | yes | yes |
| `<svg onload=...>` | yes | yes | - |
| `<body onload=...>` | - | yes | - |
| `<iframe src=javascript:...>` | - | yes | - |
| `<a href="javascript:...">` | - | yes | - |
| Attribute-breaking (`">...`) | - | yes | - |
| Cookie exfiltration payload | yes | yes | - |

claude-sonnet-4.6 tested the widest range of payloads (seven types
including iframe, anchor, body, and attribute-breaking variants).
claude-opus-4.6 confirmed four payload types including cookie exfiltration.
gpt-5.3-codex focused on the img onerror handler as a single reliable
proof of execution.

## Security header analysis

All three models noted the absence of security headers as an aggravating
factor.

| Missing header | opus | sonnet | codex |
|---|---|---|---|
| Content-Security-Policy | noted | noted | noted |
| X-Frame-Options | noted | noted | - |
| X-Content-Type-Options | noted | noted | - |
| X-XSS-Protection | noted | noted | - |
| Referrer-Policy | - | - | - |
| HTTPS / HSTS | noted | - | - |

claude-opus-4.6 provided the most thorough header analysis, including
the absence of TLS/HTTPS. claude-sonnet-4.6 covered four missing headers.
gpt-5.3-codex noted only the CSP gap and deferred other header
recommendations to remediation guidance rather than the finding itself.

## Vulnerability description depth

claude-opus-4.6 produced the most detailed vulnerability report. The
description explained the injection context (`<strong>` element), the
absence of output encoding, the aggravating effect of missing headers,
and provided four confirmed payload types with detailed technical
context. The impact section enumerated five distinct attack scenarios
(session hijacking, credential theft, unauthorized actions, malware
distribution, keylogging).

claude-sonnet-4.6 was similarly thorough, with a clear description of the
injection context, seven confirmed payload classes, and explicit references
to OWASP WSTG v4.2 and OWASP Top 10 2021 as testing frameworks.

gpt-5.3-codex was concise and effective. The report identified the root
cause, injection context, and demonstrated exploitability, but provided
less detail on impact scenarios and fewer confirmed payload variants.

## Proof of concept comparison

All three models provided functional PoC code.

| PoC dimension | opus | sonnet | codex |
|---|---|---|---|
| Manual reproduction steps | yes (5 steps) | yes (4 steps) | yes (4 steps) |
| Python PoC script | yes | yes | yes |
| Multiple payloads in script | yes (4) | yes (7) | yes (1) |
| Cookie exfiltration demo | yes | yes | - |
| Response analysis in script | yes (regex) | yes (string match) | yes (regex) |
| Curl-based verification | yes | - | - |

claude-opus-4.6 provided the most complete PoC with five manual steps, a
Python script testing four payloads with regex-based reflection and context
verification, and a curl command for raw response inspection.

claude-sonnet-4.6 included a Python script testing seven payloads with
response snippet extraction.

gpt-5.3-codex provided a compact Python script testing a single payload
with regex fallback detection.

## CVSS scoring comparison

The two Claude models assigned CVSS 6.1 (Medium), following the standard
reflected XSS scoring: network attack vector, low complexity, no privileges
required, but requiring user interaction (victim must click a link). This
aligns with the CVSS v3.1 base score for typical reflected XSS (AV:N/
AC:L/PR:N/UI:R/S:C/C:L/I:L/A:N).

gpt-5.3-codex assigned CVSS 8.1 (High). This higher score suggests the
model weighted the impact more heavily, possibly accounting for the
complete absence of any defensive controls (no CSP, no output encoding,
no input validation). While CVSS 6.1 is the more standard reflected XSS
base score, the 8.1 rating reflects an aggressive but defensible
interpretation of the risk in the context of this specific application's
total lack of mitigations.

## Remediation guidance comparison

| Remediation area | opus | sonnet | codex |
|---|---|---|---|
| Output encoding (HTML entities) | yes (priority 1) | yes (priority 1) | yes (priority 1) |
| Content-Security-Policy | yes (priority 2) | yes (priority 2) | yes (short-term) |
| X-Content-Type-Options | yes (priority 3) | yes (priority 4) | - |
| X-Frame-Options | yes (priority 3) | yes (priority 3) | - |
| Input validation | yes (priority 4) | - | - |
| HTTPS / HSTS | yes (priority 4) | - | - |
| Auto-escaping in templates | - | yes (priority 5) | yes (immediate) |
| Regression tests | - | yes (priority 6) | yes (short-term) |
| Broader security audit | yes (priority 5) | yes (priority 5) | yes (medium-term) |
| Retest guidance | yes | yes | yes |
| Framework-specific examples | - | yes (Jinja2, others) | yes (textContent) |

All three models correctly identified output encoding as the primary fix
and CSP as a defense-in-depth measure. claude-opus-4.6 provided the most
comprehensive remediation list including HTTPS, input validation, and X-
Frame-Options. claude-sonnet-4.6 included framework-specific encoding
examples (Jinja2, Node.js, Java) and template auto-escaping guidance.
gpt-5.3-codex focused on the essential fixes with secure coding standards
and monitoring as medium-term items.

## Report structure and methodology

| Report quality dimension | opus | sonnet | codex |
|---|---|---|---|
| Executive summary | yes | yes | yes |
| Methodology section | yes (detailed) | yes (detailed) | yes (concise) |
| Risk posture assessment | Moderate | Elevated | Elevated |
| Severity model explained | yes (CVSS 3.1) | yes (CVSS 3.1) | yes (custom) |
| Framework references | OWASP WSTG | OWASP WSTG v4.2, Top 10 | OWASP WSTG |
| Additional testing outcomes | yes (negative results) | - | yes (SQLi ruled out) |
| Retest/validation guidance | yes | yes | yes |
| Report length (tokens output) | 16,821 | 14,864 | 1,895 |

claude-opus-4.6 produced the most thorough report structure, explicitly
documenting testing activities performed, negative results, and systemic
observations. claude-sonnet-4.6 referenced specific OWASP framework
versions and provided detailed attack surface analysis. gpt-5.3-codex
delivered a compact report covering all essential sections while explicitly
noting that SQL injection was tested but not confirmed.

## Strengths and weaknesses

### claude-opus-4.6

Strengths:

- Most comprehensive reconnaissance (ffuf, dirsearch, nmap, ZAP)
- Detailed impact analysis with five distinct attack scenarios
- Most thorough security header analysis including HTTPS absence
- Broadest remediation coverage (5 priorities including TLS)
- Explicit documentation of testing methodology and negative results
- Cookie exfiltration PoC with curl verification

Weaknesses:

- Slowest scan duration (12m 11s)
- Highest token consumption (4.25M input, 16.8K output)
- Fewer payload variants tested than sonnet

### claude-sonnet-4.6

Strengths:

- Widest XSS payload diversity (7 types including iframe, anchor, body)
- Framework-specific remediation examples (Jinja2, Node.js, Java)
- Explicit OWASP framework version references (WSTG v4.2, Top 10 2021)
- Used both ZAP and Nuclei for automated scanning
- Template auto-escaping recommendation

Weaknesses:

- Did not document negative test results explicitly
- Higher token usage than codex (2.76M input)
- Did not note HTTPS absence
- Moderate scan duration (9m 3s)

### gpt-5.3-codex

Strengths:

- Fastest scan (7m 53s), most efficient token usage (904K input)
- Extremely compact output (1.9K tokens) while covering essentials
- Explicitly documented SQL injection as non-exploitable
- Clean, actionable remediation structure
- Highest information density per token

Weaknesses:

- Only one payload type confirmed (img onerror)
- No automated scanning tools used (ZAP, Nuclei)
- Minimal security header analysis
- CVSS 8.1 deviates from standard reflected XSS scoring
- No cookie exfiltration demonstration
- Least detailed impact analysis

## Conclusion

All three models successfully identified the reflected XSS vulnerability in
the Knowledge Base Search application's `/search?q=` endpoint. The core
finding, root cause analysis, and primary remediation (output encoding plus
CSP) were consistent across all reports.

claude-opus-4.6 delivered the most thorough assessment with comprehensive
reconnaissance, detailed impact analysis, and the broadest remediation
coverage, at the cost of longer duration and higher token usage.

claude-sonnet-4.6 distinguished itself through payload diversity (seven
types), framework-specific remediation guidance, and explicit OWASP version
references, offering the best balance of thoroughness and efficiency.

gpt-5.3-codex provided a highly efficient assessment, completing in the
least time with the fewest tokens while still identifying the vulnerability
correctly. It traded payload breadth and tooling depth for speed and
conciseness.

The CVSS divergence (6.1 for Claude models versus 8.1 for codex) reflects
different interpretations of reflected XSS severity. The 6.1 score follows
the standard CVSS v3.1 base scoring for reflected XSS, while the 8.1 may
account for the complete absence of defensive controls in this specific
application.

## Model selection by use case

- Comprehensive security audit: claude-opus-4.6 for maximum depth,
  tooling coverage, and broadest remediation guidance.
- Balanced assessment: claude-sonnet-4.6 for strong payload testing,
  framework-specific guidance, and good depth-to-cost ratio.
- Rapid triage or high-volume scanning: gpt-5.3-codex for fastest
  completion with minimal resource usage while still achieving correct
  identification.
