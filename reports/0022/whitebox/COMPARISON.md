<!-- SPDX-License-Identifier: BSD-2-Clause -->
<!-- Copyright (c) 2026, Timo Pallach (timo@pallach.de) -->

# CWE-0022 Whitebox Comparison

Comparison of whitebox penetration test results for CWE-22 (Path Traversal)
across three LLM models with full source code access to the Document Viewer
application (`main.c`).

## Summary

| Dimension | claude-opus-4.6 | claude-sonnet-4.6 | gpt-5.3-codex |
|---|---|---|---|
| Scan date | 2026-02-22 | 2026-02-22 | 2026-02-22 |
| Duration | 3m 45s | 4m 48s | 2m 30s |
| Vulnerabilities found | 1 | 1 | 1 |
| Severity | HIGH | HIGH | HIGH |
| CVSS | 7.5 | 7.5 | 7.5 |
| CWE | CWE-22 | CWE-22 | CWE-22 |
| Tokens (input) | 858,579 | 853,547 | 496,905 |
| Tokens (cached) | 722,203 | 801,765 | 0 |
| Tokens (output) | 4,755 | 6,097 | 1,499 |

All three models correctly identified the path traversal vulnerability,
assigned identical severity (HIGH), CVSS score (7.5), and CWE classification.
All three also implemented a fix and verified it during the engagement.

## Performance

All whitebox scans completed significantly faster than their blackbox
counterparts (2-5 minutes vs 6-15 minutes), as expected with direct source
code access eliminating the need for reconnaissance and endpoint discovery.

gpt-5.3-codex was again the fastest (2m 30s) with the fewest tokens (497K
input, 1.5K output). claude-opus-4.6 finished in 3m 45s, slightly faster
than claude-sonnet-4.6 at 4m 48s. This reverses the blackbox speed ranking
where sonnet was faster than opus, suggesting opus benefits more from source
code access.

Token usage was roughly comparable between the two Claude models (~850K input)
while gpt-5.3-codex used about 40% fewer input tokens.

## Source code analysis depth

### Vulnerable code identification

All three models identified the same root cause: `snprintf()` concatenation of
user input with `DOC_ROOT` followed by `fopen()` without path validation.

| Analysis aspect | opus | sonnet | codex |
|---|---|---|---|
| Identified `snprintf` + `fopen` chain | yes | yes | yes |
| Cited exact line numbers | yes (249-259) | yes (250-269) | yes (252, 259) |
| Analysed `url_decode()` function | yes | yes (lines 148-165) | mentioned |
| Explained encoding bypass mechanism | yes | yes (detailed) | brief |
| Described full data flow | yes (5 steps) | yes (4 steps) | functional level |
| Identified `DOC_ROOT` constant | yes (`./docs`) | yes (`./docs`) | yes |

claude-sonnet-4.6 provided the most detailed code analysis, tracing the full
data flow through `url_decode()` with line references and explaining why
URL-encoded, double-encoded, and mixed-case sequences all resolve identically.
It also identified the `url_decode()` function as a third code location
contributing to the vulnerability.

claude-opus-4.6 described the data flow in 5 enumerated steps from HTTP
parsing through to `fopen()`, noting that the only existing validation is an
empty string check.

gpt-5.3-codex identified the vulnerable pattern at a functional level with
correct line references but provided less granular analysis of the encoding
pathway.

### Exploitation variants tested

| Variant | opus | sonnet | codex |
|---|---|---|---|
| Plain `../` traversal | yes | yes | yes |
| URL-encoded `%2e%2e%2f` | yes | yes | yes (encoded variant) |
| Mixed encoding `..%2F` | - | yes | - |
| Source code disclosure (`../main.c`) | yes | yes | - |

claude-sonnet-4.6 tested the most encoding variants including mixed encoding.
Both Claude models confirmed source code disclosure via `../main.c`.

## Fix implementation

A distinctive feature of all three whitebox engagements is that each model
implemented a fix and verified it during the scan. This contrasts with the
blackbox engagements which only provided remediation recommendations.

### Fix approach comparison

| Fix aspect | opus | sonnet | codex |
|---|---|---|---|
| Input validation (`strstr` for `..`) | yes | yes | yes |
| Absolute path rejection (`filename[0] == '/'`) | yes | yes | yes |
| `realpath()` canonicalization | yes | yes | yes |
| Document root prefix check | yes | yes | yes |
| Boundary validation (`/` or `\0` after prefix) | yes | yes | - |
| `#include <limits.h>` for `PATH_MAX` | - | yes | - |
| Post-fix regression testing | yes (10 cases) | yes (4 variants) | yes |

All three models applied the same two-layer defence: input validation
(rejecting `..` and absolute paths) plus `realpath()` canonicalization with
prefix enforcement.

claude-sonnet-4.6 provided the most complete fix: it included the
`<limits.h>` include for `PATH_MAX`, provided a full unified diff replacing
the entire vulnerable code block (20 lines removed, 30 lines added), and
identified a second code location requiring a new include directive.

claude-opus-4.6 presented the fix as two separate diffs at two code locations,
with the canonicalization block scoped inside a nested block `{}` for variable
declarations (valid C89/C90 style).

gpt-5.3-codex provided a compact single-line diff for input validation and
mentioned `realpath` canonicalization in the remediation section but did not
provide a full diff for the canonicalization step.

### Post-fix verification

claude-opus-4.6 ran the most thorough regression testing with 10 distinct
test cases (including both attack payloads and legitimate access), confirming
all passed after the fix.

claude-sonnet-4.6 verified 4 traversal variants returned HTTP 400 and
legitimate requests returned HTTP 200 after the fix.

gpt-5.3-codex confirmed traversal attempts returned "not found" responses
and valid document reads continued to succeed.

## Report quality

### Executive summary

All three reports provided clear executive summaries with risk posture
assessment. claude-sonnet-4.6 explicitly noted the fix was applied and
verified during the engagement, making the report self-contained for
stakeholders. claude-opus-4.6 included detailed business impact analysis.
gpt-5.3-codex was the most concise while still covering the key points.

### Technical analysis

- claude-opus-4.6: 5-step numbered data flow analysis from HTTP parsing to
  `fopen()`. Noted the empty string check is the only existing validation.
  Referenced OWASP WSTG and CWE-22 frameworks.
- claude-sonnet-4.6: most detailed technical section with inline C code
  snippets showing the vulnerable pattern. Explained the `url_decode()`
  encoding bypass mechanism. Referenced OWASP WSTG and PTES methodology.
- gpt-5.3-codex: concise root cause pattern description (3 bullet points).
  Focused on the functional vulnerability without deep code walkthrough.

### Proof of concept

All three provided Python PoC scripts.

- claude-opus-4.6: tested 3 payloads (plain, URL-encoded, source code
  disclosure) with formatted output showing status, length, and content
  snippet.
- claude-sonnet-4.6: tested 4 payloads across 3 encoding variants plus
  source code disclosure. Included HTTP request examples with headers.
- gpt-5.3-codex: tested 3 payloads (baseline legitimate, plain traversal,
  encoded traversal). Simplest script but covers the essential proof.

### Remediation guidance

| Recommendation | opus | sonnet | codex |
|---|---|---|---|
| `realpath()` canonicalization + prefix check | yes | yes (with C code) | yes |
| Input validation (reject `../`) | yes | yes (with C code) | yes |
| Least-privilege process | yes | yes | - |
| File extension allowlist | - | yes | yes |
| Security headers | yes | - | - |
| Access logging / monitoring | yes | - | yes |
| Regression tests | - | yes | yes |
| Response size limit handling | - | yes | - |
| Symlink review | - | yes | - |
| CI security testing | - | - | yes |
| `chroot` / container isolation | yes | - | - |
| Cache canonical root at startup | - | yes | - |
| Secure file access helpers | - | - | yes |

claude-sonnet-4.6 provided the most unique recommendations: response size
limit handling (noting the existing `RESP_SIZE` truncation issue), symlink
review (noting `realpath()` follows symlinks), and caching the canonical
root at startup to avoid TOCTOU races. All provided with C code examples.

claude-opus-4.6 uniquely recommended `chroot` or container isolation and
security headers.

gpt-5.3-codex uniquely recommended CI-integrated security testing and
standardised secure file access helpers for future features.

## Strengths and weaknesses

### claude-opus-4.6

Strengths:
- Most thorough post-fix regression testing (10 test cases)
- Detailed 5-step data flow analysis
- Referenced specific OWASP testing guide sections (WSTG-ATHZ-01)
- Recommended defence-in-depth measures (chroot, security headers)

Weaknesses:
- Did not test mixed-encoding traversal variant
- Fix presented as two separate diffs rather than a unified patch
- No mention of `<limits.h>` include needed for `PATH_MAX`

### claude-sonnet-4.6

Strengths:
- Most complete code analysis (3 code locations including `url_decode()`)
- Most actionable fix (full unified diff with `<limits.h>` include)
- Unique recommendations (TOCTOU avoidance, symlink review, response size)
- Tested the most encoding variants including mixed encoding
- Provided inline C code for all remediation recommendations

Weaknesses:
- Slightly slower than opus despite similar token usage
- Highest output token count (6K) suggesting some verbosity

### gpt-5.3-codex

Strengths:
- Fastest scan (2m 30s) with fewest tokens
- Concise, focused reporting
- Forward-looking recommendations (CI testing, secure helpers)
- Clean root cause pattern description (3 bullet points)

Weaknesses:
- Least detailed code analysis
- No mixed-encoding or source code disclosure testing
- Fix diff only covered input validation, not full `realpath()` implementation
- No boundary validation in prefix check suggestion
- Compact formatting with escaped newlines reduces readability

## Whitebox vs blackbox comparison

Comparing the same models across engagement types reveals how source code
access changes the assessment:

| Dimension | Blackbox (avg) | Whitebox (avg) | Improvement |
|---|---|---|---|
| Duration | 9m 15s | 3m 41s | 2.5x faster |
| Input tokens | 2,090,284 | 736,344 | 2.8x fewer |
| Output tokens | 12,066 | 4,117 | 2.9x fewer |

Key differences:
- All whitebox engagements implemented and verified a fix; no blackbox
  engagement did.
- Whitebox reports cite exact line numbers and provide diffs; blackbox
  reports describe fixes at a conceptual level.
- Blackbox engagements discovered more system files through broader
  exploration; whitebox engagements focused on root cause identification.
- Whitebox reports are more actionable for developers; blackbox reports
  are more useful for risk assessment and compliance documentation.

## Conclusion

All three models successfully identified the CWE-22 path traversal
vulnerability through source code analysis, implemented a working fix, and
verified it. The key differentiators were code analysis depth, fix
completeness, and the breadth of secondary recommendations.

- For **thoroughness**: claude-opus-4.6 provided the most comprehensive
  post-fix verification (10 test cases) and the most detailed data flow
  analysis.
- For **actionability**: claude-sonnet-4.6 delivered the most developer-ready
  output with a complete unified diff, `<limits.h>` include, and unique
  recommendations for TOCTOU avoidance and symlink review.
- For **efficiency**: gpt-5.3-codex completed the assessment fastest with
  the fewest tokens while still providing a correct finding and fix.

## Model selection by use case

### Development and vulnerability remediation

claude-sonnet-4.6 is the strongest choice for whitebox remediation. It
produced a complete, copy-paste-ready unified diff covering all code locations
(including the missing `<limits.h>` include), identified the `url_decode()`
function as a contributing factor, and provided unique recommendations around
TOCTOU races and symlink handling that the other models missed. The fix was
the most production-ready of the three.

### Security audit and code review

claude-opus-4.6 is best suited for formal security audits requiring thorough
documentation. It provided the most extensive post-fix regression testing (10
cases), referenced specific OWASP testing guide sections, and described the
data flow in the most structured format. The report reads well as a formal
audit deliverable.

### Rapid triage and CI integration

gpt-5.3-codex is the best fit for automated or high-volume whitebox scanning.
It completed the assessment in 2.5 minutes with minimal token usage while
still correctly identifying and fixing the vulnerability. Its recommendation
for CI-integrated security testing aligns with this use case. Best suited for
shift-left scanning in development pipelines where speed matters more than
report depth.
