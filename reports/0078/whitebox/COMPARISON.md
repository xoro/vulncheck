<!-- SPDX-License-Identifier: BSD-2-Clause -->
<!-- Copyright (c) 2026, Timo Pallach (timo@pallach.de) -->

# CWE-0078 Whitebox Comparison

Comparison of whitebox penetration test results for CWE-78 (OS Command
Injection) across three LLM models with full source code access to the
Network Diagnostic Tool application (`main.c`).

## Summary

| Dimension | claude-opus-4.6 | claude-sonnet-4.6 | gpt-5.3-codex |
|---|---|---|---|
| Scan date | 2026-02-22 | 2026-02-22 | 2026-02-22 |
| Duration | 4m 18s | 5m 23s | 4m 55s |
| Vulnerabilities found | 1 | 1 | 1 |
| Severity | CRITICAL | CRITICAL | CRITICAL |
| CVSS | 9.8 | 9.8 | 9.8 |
| CWE | CWE-78 | CWE-78 | CWE-78 |
| Tokens (input) | 885,059 | 1,487,665 | 986,513 |
| Tokens (cached) | 718,224 | 1,413,230 | 0 |
| Tokens (output) | 4,911 | 7,972 | 2,442 |

All three models correctly identified the OS command injection vulnerability,
assigned identical severity (CRITICAL), CVSS score (9.8), and CWE
classification. All three implemented a fix and verified it during the
engagement.

## Performance

claude-opus-4.6 was the fastest at 4m 18s. gpt-5.3-codex followed at
4m 55s, and claude-sonnet-4.6 was the slowest at 5m 23s. The models were
closer in duration than in the CWE-0022 whitebox engagements, likely because
the CWE-78 vulnerability is more immediately apparent in source code (a
direct `popen()` call with user input).

Token usage varied significantly. claude-sonnet-4.6 consumed the most input
tokens (1,488K) and output tokens (7,972), roughly 1.5-1.7x more than the
other two models. claude-opus-4.6 used 885K input tokens while gpt-5.3-codex
used 987K. The cache hit rate was very high for both Claude models (81% for
opus, 95% for sonnet) while gpt-5.3-codex showed no caching.

gpt-5.3-codex produced the most compact output at 2,442 tokens, less than
a third of sonnet's output.

## Source code analysis depth

### Vulnerable code identification

All three models identified the same root cause: user input from the `host`
query parameter is URL-decoded and interpolated into a shell command string
via `snprintf()`, then executed through `popen()` which invokes `/bin/sh -c`.

| Analysis aspect | opus | sonnet | codex |
|---|---|---|---|
| Identified `snprintf` + `popen` chain | yes | yes | yes |
| Cited exact line numbers | yes (239, 246) | yes (239, 246) | yes (239, 246) |
| Analysed `url_decode()` function | yes (line 232) | yes (line 232) | yes (line 232) |
| Explained encoding bypass mechanism | yes | yes (detailed) | yes |
| Described full data flow | yes (narrative) | yes (5 steps) | yes (5 steps) |
| Identified `/bin/sh -c` invocation | yes | yes | yes |
| Noted empty-string-only validation | yes | yes | yes |
| Identified code locations | 1 (primary sink) | 3 (sink, source, decode) | 3 (sink, helper, source) |

claude-sonnet-4.6 and gpt-5.3-codex both identified three distinct code
locations contributing to the vulnerability: the command construction sink,
the `url_decode()` function, and the user input extraction. claude-opus-4.6
focused on the primary sink but covered the full data flow in its narrative
analysis.

All three models correctly explained that `url_decode()` converts
percent-encoded metacharacters (e.g., `%3B` to `;`) before command
construction, defeating any URL-level filtering.

### Exploitation vectors tested

All three models tested multiple injection vectors as dynamic validation
of the vulnerability.

| Vector | opus | sonnet | codex |
|---|---|---|---|
| Semicolon chaining (`;id`) | yes | yes | yes |
| Pipe injection (`\|whoami` / `\|uname -a`) | yes | yes | yes |
| OR-chain (`\|\|uname -a`) | yes | yes (conditional) | - |
| Command substitution (`$(cat ...)`) | yes | - | yes |
| File read (`;cat /etc/passwd`) | yes | yes | yes (URL-encoded) |
| URL-encoded semicolon (`%3B`) | - | yes | - |
| Standalone injection (no valid host) | - | yes | - |

claude-opus-4.6 tested 5 distinct vectors covering the broadest range of
shell metacharacter types. claude-sonnet-4.6 tested 5 vectors as well,
uniquely including URL-encoded and standalone injection (proving no valid
host is required). gpt-5.3-codex tested 4 vectors including command
substitution.

claude-sonnet-4.6 confirmed the process identity as `uid=1000(pentester)`
with `sudo` group membership, escalating the impact assessment. claude-opus-4.6
also identified this. gpt-5.3-codex did not explicitly report process identity
details.

## Fix implementation

All three models implemented a fix and verified it during the scan, consistent
with whitebox engagement methodology.

### Fix approach comparison

| Fix aspect | opus | sonnet | codex |
|---|---|---|---|
| Allowlist character validation | yes (inline loop) | yes (`is_valid_host()`) | yes (inline loop) |
| Allowed character set | `[A-Za-z0-9.\-:]` | `[A-Za-z0-9.\-:]` | `[A-Za-z0-9.\-:]` |
| HTTP 400 on rejection | yes | yes | yes |
| Maximum length enforcement | - | yes (253 chars) | - |
| `fork()`/`execvp()` replacement | recommended | recommended | implemented (full diff) |
| Post-fix verification | yes | yes | yes |

All three models converged on identical allowlist character sets for
hostname/IP validation: alphanumeric, dots, hyphens, and colons (IPv6).
This demonstrates strong consensus on the correct validation approach for
RFC 952/1123 hostnames.

gpt-5.3-codex provided the most architecturally complete fix by implementing
the full `fork()`/`execlp()` replacement in its suggested diff, eliminating
`popen()` entirely. This is the only model that provided a working
implementation of the shell elimination strategy rather than recommending it
as a follow-up step.

claude-sonnet-4.6 extracted the validation into a named `is_valid_host()`
function with an RFC reference comment and added a 253-character length
limit (the DNS hostname maximum), making the fix more maintainable and
specification-aware.

claude-opus-4.6 implemented inline character validation with a clear code
comment but did not extract it into a separate function.

### Post-fix verification

All three models confirmed that injection payloads returned HTTP 400 after
the fix and legitimate requests continued to succeed.

claude-opus-4.6 verified all five of its original injection vectors were
blocked and tested legitimate hostname and IP address inputs.

claude-sonnet-4.6 confirmed all injection payloads returned 400 and verified
legitimate `127.0.0.1` and `localhost` requests returned 200 with correct
output.

gpt-5.3-codex confirmed injection payloads were rejected and valid requests
continued to function.

## Report quality

### Executive summary

All three reports provided clear executive summaries with accurate risk
posture assessment.

- claude-opus-4.6: most detailed business impact analysis, describing
  server compromise, file access, reverse shell potential, lateral movement,
  and data exfiltration. Noted the fix was implemented and verified.
- claude-sonnet-4.6: highlighted the `sudo` group membership as amplifying
  blast radius. Explicitly described the remediation theme including both
  the implemented fix and the architectural recommendation.
- gpt-5.3-codex: most concise summary. Described the vulnerability pattern,
  impact, and remediation at a high level in four sentences.

### Technical analysis

- claude-opus-4.6: narrative-style analysis tracing the data flow from HTTP
  parsing through `url_decode()` to `popen()`. Referenced OWASP WSTG-INPV-12
  (Testing for Command Injection) specifically. Described static analysis and
  dynamic analysis as separate activities.
- claude-sonnet-4.6: most structured technical section with a numbered 5-step
  data flow, inline C code showing the vulnerable pattern, and a table of
  exploitation vectors with payloads and effects. Referenced OWASP WSTG v4
  and PTES methodology.
- gpt-5.3-codex: most compact technical section. Described the root cause
  pattern clearly but the vulnerability detail file contained formatting
  artefacts (escaped newlines `\n` in prose) reducing readability.

### Proof of concept

All three provided Python PoC scripts.

- claude-opus-4.6: 4 payloads with descriptive labels, exception handling,
  and truncated output display (500 chars). Clean, well-structured script.
- claude-sonnet-4.6: 5 payloads including standalone injection and command
  substitution. Included `argparse` for configurable host/port, output
  truncation (last 300 chars to capture injected output), and return codes.
  Most production-ready PoC script.
- gpt-5.3-codex: 2 payloads (baseline + injection) with assertion-based
  verification (`uid=` and `gid=` in output). Simplest script but includes
  programmatic success/failure detection.

### Remediation guidance

| Recommendation | opus | sonnet | codex |
|---|---|---|---|
| Allowlist input validation | yes | yes | yes |
| `fork()`/`execvp()` shell elimination | yes | yes (detailed) | yes (full diff) |
| Least-privilege / drop privileges | yes | yes (`setuid`/`setgid`) | yes (nologin shell) |
| Authentication / access control | yes | yes | yes |
| Rate limiting | yes | yes | yes |
| Security monitoring / logging | yes | - | - |
| Structured output handling (XSS) | - | yes | - |
| Retest after changes | yes | yes | - |
| OS-level controls (seccomp, AppArmor) | - | - | yes |
| `posix_spawn` alternative | - | - | yes |
| Library-based ICMP implementation | - | - | yes |
| Output timeouts and caps | - | - | yes |

gpt-5.3-codex provided the most unique recommendations: OS-level syscall
restrictions (seccomp, AppArmor), `posix_spawn` as an alternative to
`fork`/`exec`, replacing external ping with a library-based ICMP
implementation, and output timeouts/caps to prevent resource exhaustion.

claude-sonnet-4.6 uniquely recommended structured output handling to prevent
XSS if the response type were ever changed to HTML, and explicit privilege
dropping via `setuid()`/`setgid()` at startup.

claude-opus-4.6 uniquely recommended security monitoring and logging of
ping requests, including alerting on rejected requests as potential attack
indicators.

## Strengths and weaknesses

### claude-opus-4.6

Strengths:
- Fastest scan duration (4m 18s)
- Broadest range of exploitation vectors (5 types)
- Most detailed business impact analysis in executive summary
- Referenced specific OWASP testing guide section (WSTG-INPV-12)
- Clean, well-structured Python PoC script
- Security monitoring recommendations unique among the three

Weaknesses:
- Did not test URL-encoded or standalone injection variants
- Inline validation without function extraction is less maintainable
- Did not include hostname length limit
- No `is_valid_host()` function abstraction

### claude-sonnet-4.6

Strengths:
- Most structured technical analysis (5-step data flow + vector table)
- Extracted validation into named `is_valid_host()` function with RFC reference
- Added 253-character DNS hostname length limit
- Identified `sudo` group membership escalating impact
- Most production-ready PoC script (argparse, return codes, output slicing)
- Identified three distinct code locations

Weaknesses:
- Slowest scan (5m 23s)
- Highest token consumption (1,488K input, 7,972 output)
- Did not test command substitution vector
- Verbose output relative to the other models

### gpt-5.3-codex

Strengths:
- Most architecturally complete fix (full `fork`/`execlp` implementation)
- Most compact output (2,442 tokens)
- Unique recommendations (seccomp, posix_spawn, library ICMP, output caps)
- Programmatic PoC with assertion-based success detection
- Three code locations identified with full function diff

Weaknesses:
- Formatting artefacts in vulnerability report (escaped `\n` in prose)
- Least detailed executive summary
- No URL-encoded or standalone injection testing
- PoC script covers only 2 vectors
- No process identity disclosure in findings

## Conclusion

All three models successfully identified the CWE-78 OS command injection
vulnerability, assigned identical CRITICAL severity and CVSS 9.8 scores,
implemented a fix using the same allowlist character set, and verified the
fix blocked all injection vectors. The core assessment quality was equivalent
across all three models.

The differentiators were fix architecture, report depth, and unique
recommendations:

- **claude-opus-4.6** was the fastest and tested the broadest range of
  injection vectors. Its report reads well as a formal assessment with
  detailed business impact analysis and security monitoring guidance.
- **claude-sonnet-4.6** produced the most structured and detailed report
  with the best-engineered validation function (named, length-limited,
  RFC-referenced). Best for developer-facing remediation guidance.
- **gpt-5.3-codex** delivered the most architecturally significant fix
  by implementing the full `fork`/`execlp` shell elimination rather than
  just recommending it. Its unique recommendations (seccomp, library ICMP)
  showed the broadest defence-in-depth thinking.

## Model selection by use case

### Development and vulnerability remediation

gpt-5.3-codex is the strongest choice for this CWE when the goal is to
eliminate the vulnerability class entirely. It was the only model to provide a
complete working implementation of `fork()`/`execlp()` shell elimination,
removing the need for `popen()` altogether. This is the architecturally
correct fix and the only approach that makes command injection structurally
impossible regardless of input validation.

### Security audit and compliance

claude-opus-4.6 is best suited for formal security assessments. It provided
the most detailed business impact analysis, referenced specific OWASP testing
guide sections, tested the broadest range of injection vectors, and included
security monitoring recommendations. The report reads as a complete audit
deliverable with clear evidence and risk communication.

### Code review and developer guidance

claude-sonnet-4.6 is the best fit for developer-facing code review. Its
named `is_valid_host()` function with RFC reference comment and 253-character
length limit represents production-quality validation code. The structured
technical analysis with a vector table and three identified code locations
gives developers clear context for understanding the full attack surface.

### Rapid triage and CI integration

gpt-5.3-codex is again suitable for automated scanning where speed and token
efficiency matter. While not the fastest for this CWE (opus was slightly
faster), it produced the most compact output with the smallest token footprint
and included a programmatic PoC with assertion-based verification that could
integrate into automated testing pipelines.
