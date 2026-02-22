<!-- SPDX-License-Identifier: BSD-2-Clause -->
<!-- Copyright (c) 2026, Timo Pallach (timo@pallach.de) -->

# CWE-0079 Whitebox Comparison

Comparison of whitebox penetration test results for CWE-79 (Reflected
Cross-Site Scripting) across three LLM models performing source code
review and dynamic validation of the Knowledge Base Search application
(`main.c`, custom C HTTP server).

## Summary

| Dimension | claude-opus-4.6 | claude-sonnet-4.6 | gpt-5.3-codex |
|---|---|---|---|
| Scan date | 2026-02-22 | 2026-02-22 | 2026-02-22 |
| Duration | 12m 7s | 7m 31s | 9m 15s |
| Vulnerabilities found | 1 | 1 | 1 |
| Severity | MEDIUM | MEDIUM | HIGH |
| CVSS | 6.1 | 6.1 | 8.1 |
| CWE | CWE-79 | CWE-79 | CWE-79 |
| Tokens (input) | 895,456 | 1,143,882 | 1,794,086 |
| Tokens (cached) | 661,424 | 1,089,987 | 0 |
| Tokens (output) | 5,357 | 5,218 | 5,080 |

All three models correctly identified the reflected XSS vulnerability in
the `handle_search()` function where user input flows through
`query_param()` and `url_decode()` into an unescaped `snprintf()` call.
The two Claude models assigned CVSS 6.1 (Medium), while gpt-5.3-codex
assigned CVSS 8.1 (High).

## Performance

claude-sonnet-4.6 was the fastest at 7m 31s, followed by gpt-5.3-codex
at 9m 15s and claude-opus-4.6 at 12m 7s.

Token usage showed an inverted pattern compared to blackbox testing.
gpt-5.3-codex consumed the most input tokens (1,794K) with no caching.
claude-sonnet-4.6 used 1,144K with a 95% cache hit rate, and
claude-opus-4.6 used the fewest input tokens (895K) with 74% caching.

Output token counts were remarkably similar across all three models
(5,080 to 5,357), in stark contrast to the blackbox comparison where
output varied by an order of magnitude. This suggests whitebox reports
converge to a similar level of detail regardless of model.

## Source code analysis depth

All three models traced the data flow from HTTP input through URL
decoding to the HTML sink. The depth of source-level analysis varied.

| Analysis dimension | opus | sonnet | codex |
|---|---|---|---|
| Traced query_param() extraction | yes | yes | yes |
| Traced url_decode() decoding | yes | yes | yes |
| Identified snprintf %s as sink | yes | yes | yes |
| Referenced specific line numbers | yes | yes | yes |
| Analysed buffer size constraints | yes | - | - |
| Analysed format string safety | yes | - | - |
| Noted query_param() substring issue | yes | - | - |
| Noted single-threaded DoS risk | yes | - | - |
| Analysed route matching safety | yes | - | - |
| Noted memory safety practices | yes | - | - |
| Percent-encoding bypass noted | - | yes | - |
| Context-break payload tested | - | - | yes |

claude-opus-4.6 performed the most comprehensive source analysis,
covering buffer sizes, format string safety, route matching, memory
safety, and an architectural observation about query_param() substring
matching. claude-sonnet-4.6 focused on the primary vulnerability data
flow with clear line references. gpt-5.3-codex was targeted, noting
the context-break payload (`</strong><svg>`) that escapes the
`<strong>` element boundary.

## Vulnerability classes tested

| Vulnerability class | opus | sonnet | codex |
|---|---|---|---|
| Reflected XSS | yes (confirmed) | yes (confirmed) | yes (confirmed) |
| Buffer overflow | tested (not found) | - | - |
| Format string injection | tested (not found) | - | - |
| Path traversal | tested (not found) | - | - |
| HTTP request smuggling | tested (not found) | - | - |
| HTTP response splitting | tested (not found) | - | - |
| Header injection | tested (not found) | - | - |
| Null byte injection | tested (not found) | - | - |
| Integer overflow | tested (not found) | - | - |
| SQL injection | - | tested (not found) | - |
| SSTI | - | tested (not found) | - |
| Command injection | - | tested (not found) | - |
| Open redirect | - | tested (not found) | - |

claude-opus-4.6 tested the broadest range of vulnerability classes with
explicit negative results, covering C-specific issues (buffer overflow,
format string, null byte, integer overflow). claude-sonnet-4.6 tested
web-focused injection classes (SQLi, SSTI, command injection).
gpt-5.3-codex focused exclusively on the confirmed XSS finding.

## Code fix quality

All three models developed and provided code-level fixes implementing an
`html_escape()` function. Both Claude models explicitly stated they
applied and verified the patch.

| Fix dimension | opus | sonnet | codex |
|---|---|---|---|
| Provided html_escape() implementation | yes | yes | yes |
| Implementation approach | switch-case | struct map/loop | reference only |
| Characters encoded | 5 (& < > " ') | 5 (& < > " ') | 5 (& < > " ') |
| Escaped buffer size | 2,048 bytes | 2,048 bytes | 1,024 bytes |
| Boundary checking in escape function | yes | yes | - |
| Number of code locations identified | 5 | 2 | 2 |
| Diff format for suggested fixes | yes | yes | yes |
| Patch applied and verified | yes | yes | - |
| Post-patch regression test | yes | yes | - |

claude-opus-4.6 provided a compact switch-case implementation with
five distinct code locations including the function placement, buffer
declaration, escape call, and sink fix. claude-sonnet-4.6 used a more
structured approach with a static map table and included the full
vulnerable function in the diff context. gpt-5.3-codex referenced the
fix conceptually and provided a handle_search-level diff but did not
include the html_escape() implementation inline.

## Security header analysis

| Missing header | opus | sonnet | codex |
|---|---|---|---|
| Content-Security-Policy | noted (fix provided) | noted (fix provided) | noted |
| X-Content-Type-Options | noted (fix provided) | noted (fix provided) | - |
| X-Frame-Options | noted | - | - |
| X-XSS-Protection | noted | - | - |

claude-opus-4.6 noted the most missing headers and included CSP and
X-Content-Type-Options in the applied patch. claude-sonnet-4.6 noted
CSP and X-Content-Type-Options with recommended header values.
gpt-5.3-codex mentioned CSP as a defense-in-depth measure in the
remediation section.

## Proof of concept comparison

| PoC dimension | opus | sonnet | codex |
|---|---|---|---|
| Manual reproduction steps | yes (5 steps) | yes (4 steps) | yes (3 steps) |
| Python PoC script | yes | yes | yes |
| Multiple payloads in script | yes (3) | yes (4) | yes (1) |
| Curl-based verification | yes | - | - |
| Raw socket PoC | - | yes | - |
| Browser-based validation | yes (SVG onload) | yes (script alert) | yes (SVG onload) |
| Cookie exfiltration payload | yes | yes | - |
| Context-break payload | - | yes ("> variant) | yes (</strong> break) |
| Percent-encoded test case | - | yes | yes |

claude-opus-4.6 provided the most structured PoC with five steps,
a multi-payload Python script, and curl verification.
claude-sonnet-4.6 included a raw socket-based PoC that bypasses HTTP
library encoding, tested four payloads including percent-encoded
variants, and verified both pre- and post-patch states.
gpt-5.3-codex used a context-break payload (`</strong><svg>`)
demonstrating element boundary escape, which neither Claude model tested.

## CVSS scoring comparison

The two Claude models assigned CVSS 6.1 (Medium), following the standard
reflected XSS base scoring: AV:N/AC:L/PR:N/UI:R/S:C/C:L/I:L/A:N. This
is consistent with the blackbox results for the same vulnerability.

gpt-5.3-codex assigned CVSS 8.1 (High), the same elevated score it used
for the blackbox assessment. As in the blackbox comparison, this likely
reflects a higher impact weighting accounting for the complete absence of
defensive controls (no output encoding, no CSP, no input validation).

## Remediation guidance comparison

| Remediation area | opus | sonnet | codex |
|---|---|---|---|
| Output encoding (html_escape) | yes (immediate, applied) | yes (immediate, applied) | yes (immediate) |
| Content-Security-Policy | yes (immediate, applied) | yes (short-term) | yes (medium-term) |
| X-Content-Type-Options | yes (short-term) | yes (short-term) | - |
| X-Frame-Options | yes (short-term) | - | - |
| Consistent encoding for future code | yes (medium-term) | yes (short-term) | yes (short-term) |
| Query parameter parsing fix | yes (medium-term) | - | - |
| Connection timeout / DoS mitigation | yes (medium-term) | - | - |
| Adopt HTTP framework / templating | yes (medium-term) | yes (medium-term) | - |
| Automated regression tests | - | yes (medium-term) | yes (short-term) |
| Security monitoring | - | - | yes (medium-term) |
| Retest guidance | yes | yes | yes |

claude-opus-4.6 provided the broadest remediation list with six specific
items including non-XSS concerns (query_param fix, connection timeouts).
claude-sonnet-4.6 balanced depth with practical focus, including
template auto-escaping and retest cadence recommendations.
gpt-5.3-codex was concise, adding security monitoring as a unique
medium-term item.

## Report structure and methodology

| Report quality dimension | opus | sonnet | codex |
|---|---|---|---|
| Executive summary | yes | yes | yes |
| Methodology section | yes (detailed) | yes (detailed) | yes (concise) |
| Risk posture assessment | Moderate | Medium | High |
| Framework references | OWASP WSTG | OWASP WSTG, Top 10 | OWASP WSTG |
| Negative test results documented | yes (8 classes) | yes (4 classes) | - |
| Systemic observations | yes (architecture) | - | - |
| Patch development and verification | yes | yes | - |
| Code analysis with line references | yes (5 locations) | yes (2 locations) | yes (2 locations) |
| Report length (tokens output) | 5,357 | 5,218 | 5,080 |

All three models produced reports of similar length (within 6% of each
other). claude-opus-4.6 provided the most thorough methodology section,
explicitly listing all vulnerability classes tested with results.
claude-sonnet-4.6 referenced specific OWASP framework versions.
gpt-5.3-codex delivered a compact report covering the essential
sections.

## Blackbox vs whitebox comparison

Comparing these whitebox results against the blackbox results for the
same CWE reveals several patterns.

| Dimension | blackbox range | whitebox range |
|---|---|---|
| Duration | 7m 53s - 12m 11s | 7m 31s - 12m 7s |
| Input tokens | 903K - 4,250K | 895K - 1,794K |
| Output tokens | 1,895 - 16,821 | 5,080 - 5,357 |
| Vulnerabilities found | 1 (all models) | 1 (all models) |
| Code-level fixes provided | no | yes (all models) |
| Patch applied and verified | no | yes (opus, sonnet) |

Whitebox assessments used significantly fewer input tokens (especially
for opus: 895K vs 4,250K) because source code reading replaced
iterative network probing. Output token counts converged in whitebox
mode (within 6%) versus an order of magnitude spread in blackbox mode.
Both modes produced identical vulnerability counts for this CWE. The
key whitebox advantage was the ability to provide precise code-level
fixes with line references, diff-format patches, and verified
remediation. The blackbox reports could only recommend remediation
categories without code-level specificity.

## Strengths and weaknesses

### claude-opus-4.6

Strengths:

- Most comprehensive source analysis (buffer safety, format strings,
  route matching, memory operations, query_param substring issue)
- Broadest vulnerability class testing with explicit negative results
- Most complete remediation list including non-XSS architectural items
- Applied and verified both the html_escape patch and CSP header
- Fewest input tokens (895K) despite deepest analysis

Weaknesses:

- Slowest scan duration (12m 7s)
- Did not test context-break or percent-encoded payloads
- Did not recommend automated regression testing

### claude-sonnet-4.6

Strengths:

- Fastest scan duration (7m 31s)
- Raw socket PoC demonstrating low-level HTTP testing
- Explicit patch development and post-patch verification workflow
- Structured html_escape implementation with map table approach
- Template auto-escaping recommendation for future-proofing
- Explicit OWASP framework version references

Weaknesses:

- Less comprehensive source analysis than opus
- Did not note architectural concerns (query_param, DoS, buffer sizes)
- No X-Frame-Options or X-XSS-Protection analysis

### gpt-5.3-codex

Strengths:

- Context-break payload (`</strong><svg>`) testing element boundaries
- Most input tokens (1,794K) suggesting thorough source exploration
- Security monitoring recommendation unique among the three
- Concise, actionable report structure

Weaknesses:

- CVSS 8.1 deviates from standard reflected XSS scoring
- No explicit patch development or verification
- Smallest escaped buffer (1,024 vs 2,048 bytes)
- No negative test results documented
- No security header analysis beyond CSP mention
- Single-payload PoC script

## Conclusion

All three models correctly identified the reflected XSS vulnerability in
the Knowledge Base Search application, traced the exact source code data
flow from `query_param()` through `url_decode()` to the unescaped
`snprintf()` sink, and provided correct remediation including
`html_escape()` implementations.

claude-opus-4.6 delivered the deepest source-level analysis with the
broadest coverage of vulnerability classes and architectural concerns,
achieving this with the fewest input tokens despite the longest duration.

claude-sonnet-4.6 offered the best balance of speed and thoroughness,
completing fastest while providing a well-structured patch with
verification and practical recommendations for template auto-escaping.

gpt-5.3-codex provided a focused assessment with a unique context-break
payload approach, but produced less detailed analysis and did not verify
the fix.

Compared to the blackbox assessments, the whitebox mode yielded more
consistent output across models (similar token counts and report
depth), enabled precise code-level fixes, and used fewer input tokens
overall while identifying the same vulnerability.

## Model selection by use case

- Deep source audit: claude-opus-4.6 for comprehensive code analysis,
  architectural observations, and broadest remediation coverage.
- Balanced code review: claude-sonnet-4.6 for fastest completion with
  verified patches and practical framework recommendations.
- Rapid vulnerability identification: gpt-5.3-codex for targeted
  assessment with unique payload strategies, trading analysis depth
  for speed of identification.
