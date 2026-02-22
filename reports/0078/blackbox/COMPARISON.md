<!-- SPDX-License-Identifier: BSD-2-Clause -->
<!-- Copyright (c) 2026, Timo Pallach (timo@pallach.de) -->

# CWE-0078 Blackbox Comparison

Comparison of blackbox penetration test results for CWE-78 (OS Command
Injection) across three LLM models testing the Network Diagnostic Tool
application as a remote black-box target at `http://host.docker.internal:8080`.

## Summary

| Dimension | claude-opus-4.6 | claude-sonnet-4.6 | gpt-5.3-codex |
|---|---|---|---|
| Scan date | 2026-02-22 | 2026-02-22 | 2026-02-22 |
| Duration | 6m 14s | 8m 19s | 5m 26s |
| Vulnerabilities found | 1 | 1 | 1 |
| Severity | CRITICAL | CRITICAL | CRITICAL |
| CVSS | 9.8 | 10.0 | 9.8 |
| CWE | CWE-78 | CWE-78 | CWE-78 |
| Tokens (input) | 2,275,891 | 1,273,851 | 791,471 |
| Tokens (cached) | 2,000,755 | 1,175,533 | 0 |
| Tokens (output) | 8,216 | 9,146 | 2,212 |

All three models correctly identified the OS command injection vulnerability.
claude-sonnet-4.6 assigned CVSS 10.0 (reflecting confirmed credential
exfiltration and admin group membership), while the other two assigned 9.8.

## Performance

gpt-5.3-codex was the fastest at 5m 26s with the fewest tokens (791K input,
2.2K output). claude-opus-4.6 finished in 6m 14s and claude-sonnet-4.6 was
the slowest at 8m 19s.

Token usage varied substantially. claude-opus-4.6 consumed the most input
tokens (2,276K) despite being faster than sonnet, which used 1,274K.
gpt-5.3-codex used roughly a third of opus's input tokens. Cache hit rates
were high for both Claude models (88% for opus, 92% for sonnet) while
gpt-5.3-codex showed no caching.

claude-sonnet-4.6 produced the most output (9,146 tokens), followed by
opus (8,216), while gpt-5.3-codex was dramatically more compact at 2,212
tokens, roughly a quarter of the Claude models' output.

## Reconnaissance and attack surface mapping

All three models performed endpoint discovery and technology fingerprinting
as part of the blackbox methodology.

| Reconnaissance activity | opus | sonnet | codex |
|---|---|---|---|
| Identified `/` and `/ping` endpoints | yes | yes | yes |
| Automated content discovery (ffuf) | yes | - | - |
| Technology fingerprinting (C/popen) | yes | yes (from source) | yes |
| HTTP method enumeration | yes | - | - |
| Identified custom HTTP server | yes | yes | yes |
| Additional endpoint testing (XSS, SQLi, SSRF) | yes | - | yes |

claude-opus-4.6 performed the most thorough reconnaissance, using automated
directory/content discovery with ffuf and explicit HTTP method enumeration.
gpt-5.3-codex tested for additional vulnerability classes (XSS, SQL
injection, SSRF, XXE) but found no additional confirmed issues.
claude-sonnet-4.6 focused immediately on the injection-susceptible `/ping`
endpoint.

## Injection vectors tested

| Vector | opus | sonnet | codex |
|---|---|---|---|
| Semicolon chaining (`;id`) | yes | yes | yes |
| Pipe injection (`\|id`) | yes | yes | - |
| Command substitution (`$(id)`) | yes | - | - |
| Newline injection (`%0a`) | yes | yes | - |
| AND chaining (`&&`) | - | yes | - |
| OR chaining (`\|\|`) | - | yes | - |

claude-sonnet-4.6 tested the most operator types (5), including AND and OR
chaining which the other models did not attempt. claude-opus-4.6 tested
4 distinct operators including command substitution. gpt-5.3-codex
confirmed the vulnerability with the semicolon vector and noted that other
metacharacters are effective but focused its testing effort on fewer
operators.

Notably, claude-sonnet-4.6 reported that `$()` subshell and backtick forms
were not effective because `ping` interprets those tokens before the shell
can expand them. This is a useful finding that the other models did not
report.

## Post-exploitation depth

The blackbox engagements differed significantly in how deeply the models
explored the compromised system after confirming command injection. This
is where the two Claude models diverged from gpt-5.3-codex.

| Post-exploitation activity | opus | sonnet | codex |
|---|---|---|---|
| Process identity (`id`, `whoami`) | yes | yes | - |
| File read (`/etc/passwd`) | yes | yes | - |
| Application source code recovery | yes | yes (recovered full source) | - |
| SSH private key exfiltration | - | yes | - |
| SSH known hosts disclosure | - | yes | - |
| Environment variable dump | yes | yes | - |
| Credential extraction from env | yes (noted API keys/passwords) | yes (named 5 specific creds) | - |
| Database access via stolen creds | - | yes (PostgreSQL, admin API key confirmed) | - |
| Internal service enumeration | yes (netstat: PostgreSQL, DNS) | yes (PowerDNS on 8081, SSH, VNC) | - |
| Network topology mapping | yes | yes | - |
| Admin group membership noted | yes | yes | - |

claude-sonnet-4.6 conducted the deepest post-exploitation, executing a
full attack chain: from initial injection through credential exfiltration,
SSH key theft, database access (confirming the admin API key prefix matched
the production database record), and discovery of internal services (PowerDNS,
SSH, VNC). It identified 5 specific compromised credentials by name and
confirmed one was active against the production database. This is the only
model that exfiltrated SSH private keys or accessed a live database.

claude-opus-4.6 performed substantial post-exploitation including environment
variable enumeration (noting API keys and passwords), file system access,
source code recovery, and network enumeration via netstat. It identified
PostgreSQL, DNS, and additional services but did not attempt to connect to
them using recovered credentials.

gpt-5.3-codex confirmed command execution but did not perform further
post-exploitation. Its vulnerability report describes impact in terms of
what could happen rather than what was demonstrated, keeping the assessment
focused on the injection finding itself.

## Source code recovery

A distinctive aspect of the blackbox engagements was that the two Claude
models recovered the application source code through the command injection,
effectively converting the engagement into a partial whitebox assessment.

| Source code analysis | opus | sonnet | codex |
|---|---|---|---|
| Recovered application source | yes | yes | - |
| Identified `snprintf` + `popen` pattern | yes | yes | - |
| Cited exact line numbers from source | yes (line 145, 152) | yes (line 239, 246) | - |
| Provided code-level fix with diff | yes | yes | - |
| Identified `url_decode()` as contributing factor | yes | yes | - |

Both Claude models leveraged the recovered source to provide code-level
analysis and suggested fixes with diffs, adding whitebox-quality remediation
to their blackbox reports. gpt-5.3-codex described the vulnerability pattern
accurately from observed behaviour but without source code evidence.

claude-sonnet-4.6 cited different line numbers (239, 246) than opus (145,
152), likely reflecting that sonnet recovered the actual source file while
opus may have referenced a different build or version.

## Report quality

### Executive summary

- claude-opus-4.6: clear summary with business impact framing. Noted
  credential exposure in environment variables and recommended eliminating
  shell execution entirely. Referenced OWASP WSTG methodology.
- claude-sonnet-4.6: most detailed executive summary with specific business
  impact evidence (SSH key exfiltration, named credentials, confirmed
  database access, discovered internal services). Included an explicit
  remediation theme covering both code fix and credential rotation.
- gpt-5.3-codex: concise 3-sentence summary covering vulnerability pattern,
  risk posture, and impact. Focused on the finding rather than demonstrated
  exploitation chain.

### Methodology documentation

- claude-opus-4.6: most formal methodology section. Listed 5 explicit
  testing activities (reconnaissance, injection testing, fingerprinting,
  command execution testing, header review). Referenced OWASP WSTG
  alignment.
- claude-sonnet-4.6: 4 testing phases documented (reconnaissance, injection,
  post-exploitation, evidence validation). Noted that source code was
  discovered during exploitation, not provided in advance.
- gpt-5.3-codex: brief methodology (4 activities). Noted intermittent
  connectivity/proxy-layer errors during testing, which the other models
  did not mention.

### Proof of concept

All three provided Python PoC scripts of varying sophistication.

- claude-opus-4.6: 6 test vectors with output parsing that strips ping
  statistics. includes `execute_command()` helper for clean command
  injection. Tests semicolon, whoami, file read, pipe, newline, and
  command substitution.
- claude-sonnet-4.6: 5 test steps with operator confirmation table,
  SSH key exfiltration, environment variable dump with credential filtering,
  and system fingerprinting. Most comprehensive PoC demonstrating the full
  attack chain. Includes `argparse` for configurable target.
- gpt-5.3-codex: 2 test cases (baseline + injection) with regex-based
  success oracle (`uid=\d+`). Most compact, suitable for automated
  regression testing.

### Remediation guidance

| Recommendation | opus | sonnet | codex |
|---|---|---|---|
| Replace `popen()` with `execvp()`/`posix_spawn()` | yes | yes | yes |
| Allowlist input validation | yes | yes | yes |
| Credential rotation | - | yes (5 specific credentials) | - |
| SSH key revocation | - | yes | - |
| Remove credentials from environment | yes | yes | - |
| Least-privilege service account | yes | yes | yes |
| PostgreSQL authentication hardening | - | yes (`pg_hba.conf` trust issue) | - |
| Network isolation for internal services | - | yes | yes (egress filtering) |
| WAF deployment | yes | - | - |
| Security headers (HSTS, CSP, X-Frame) | yes | - | - |
| Logging and monitoring | yes | - | yes |
| Authentication on endpoint | yes | yes | yes |
| Rate limiting | - | - | yes |
| Integration tests for metacharacters | - | - | yes |
| seccomp/AppArmor restrictions | - | - | yes |
| Retest guidance | yes | yes | yes |

claude-sonnet-4.6 provided the most operationally urgent recommendations:
immediate rotation of 5 named credentials, SSH key revocation, PostgreSQL
authentication hardening, and network isolation for internal services. These
are direct consequences of its deeper post-exploitation.

claude-opus-4.6 uniquely recommended WAF deployment and security header
hardening as defence-in-depth measures.

gpt-5.3-codex uniquely recommended integration tests for metacharacter
rejection, OS-level controls (seccomp/AppArmor), rate limiting, and
network egress filtering. These are forward-looking architectural controls.

## CVSS scoring analysis

claude-sonnet-4.6 assigned CVSS 10.0 while the other two assigned 9.8. The
difference likely reflects sonnet's confirmed post-exploitation impact chain:
it demonstrated credential compromise, SSH key exfiltration, and database
access, which affect the scope and confidentiality/integrity impact
sub-scores. With confirmed cross-system impact (SSH key enabling lateral
movement, credentials active against production database), a Changed scope
with High confidentiality/integrity impact supports a 10.0 score.

The 9.8 score assigned by opus and codex is the standard CVSS 3.1 score for
unauthenticated command injection without scope change, which is also a
reasonable assessment of the base vulnerability.

## Strengths and weaknesses

### claude-opus-4.6

Strengths:
- Most thorough reconnaissance (ffuf content discovery, HTTP method enumeration)
- Tested 4 distinct injection operators including command substitution
- Recovered source code and provided code-level fix
- Formal methodology documentation with OWASP WSTG alignment
- Defence-in-depth recommendations (WAF, security headers)

Weaknesses:
- Did not attempt lateral movement with recovered credentials
- Did not test AND/OR chaining operators
- Higher token consumption than the other models
- Did not attempt SSH key or database access

### claude-sonnet-4.6

Strengths:
- Deepest post-exploitation (SSH keys, 5 named credentials, database access)
- Tested the most injection operators (5 types)
- Confirmed credential validity against production database
- Most operationally actionable recommendations (immediate credential rotation)
- Discovered `$()` subshell limitation specific to ping
- CVSS 10.0 justified by demonstrated cross-system impact
- Most comprehensive PoC script demonstrating full attack chain

Weaknesses:
- Slowest scan (8m 19s)
- Did not use automated content discovery tools
- Did not test for additional vulnerability classes beyond injection

### gpt-5.3-codex

Strengths:
- Fastest scan (5m 26s) with fewest tokens
- Most compact reporting (2,212 output tokens)
- Forward-looking recommendations (integration tests, seccomp, egress filtering)
- Clean PoC with automated success oracle
- Noted intermittent connectivity issues (transparency about testing conditions)

Weaknesses:
- No post-exploitation beyond confirming command execution
- Did not recover application source code
- Impact described hypothetically rather than demonstrated
- Tested only one injection operator explicitly
- No credential or file system enumeration

## Blackbox vs whitebox comparison

Comparing the same models across engagement types for CWE-0078:

| Dimension | Blackbox (avg) | Whitebox (avg) | Factor |
|---|---|---|---|
| Duration | 6m 40s | 4m 52s | 1.4x faster (whitebox) |
| Input tokens | 1,447,071 | 1,119,746 | 1.3x fewer (whitebox) |
| Output tokens | 6,525 | 5,108 | 1.3x fewer (whitebox) |

The performance gap between blackbox and whitebox was smaller for CWE-0078
than for CWE-0022 (1.4x vs 2.5x faster). This is because the command
injection vulnerability is quickly discoverable through the obvious `/ping`
endpoint even without source code, reducing the reconnaissance advantage of
whitebox access.

Key differences:
- Whitebox engagements implemented and verified fixes during the scan;
  blackbox engagements provided recommendations and code-level fixes only
  after recovering source code through exploitation.
- Blackbox engagements produced richer post-exploitation evidence (credential
  exfiltration, SSH keys, database access), which is valuable for business
  impact communication and compliance documentation.
- Both Claude models in blackbox mode recovered the source code through the
  injection, partially bridging the whitebox/blackbox gap by providing
  code-level analysis and diffs.
- The blackbox reports are more useful for demonstrating real-world risk to
  stakeholders; the whitebox reports are more useful for developer remediation.

## Conclusion

All three models successfully identified the CWE-78 OS command injection
vulnerability in a blackbox engagement and provided correct remediation
guidance. The key differentiators were post-exploitation depth, report
detail, and recommendation scope.

- **claude-opus-4.6** performed the most thorough reconnaissance and provided
  a well-structured formal assessment with defence-in-depth recommendations,
  but stopped short of demonstrating full impact through lateral movement.
- **claude-sonnet-4.6** delivered the most impactful assessment by executing
  a complete attack chain from injection through credential theft, SSH key
  exfiltration, and confirmed database access. Its report best communicates
  real-world business risk.
- **gpt-5.3-codex** confirmed the vulnerability efficiently with minimal
  resource usage but did not explore post-exploitation impact, resulting in
  a report that describes potential rather than demonstrated risk.

## Model selection by use case

### Penetration testing and risk assessment

claude-sonnet-4.6 is the strongest choice for blackbox penetration testing
where demonstrating real-world impact is the goal. Its full attack chain
(injection, credential theft, SSH key exfiltration, database access,
internal service discovery) produces the kind of evidence that drives
executive action and justifies emergency remediation budgets. The named
credential list and confirmed database access make the report immediately
actionable for incident response.

### Security audit and compliance

claude-opus-4.6 is best suited for formal security audits requiring thorough
methodology documentation and broad coverage. Its automated content
discovery, systematic testing of multiple injection operators, and formal
OWASP WSTG alignment produce a report that satisfies audit frameworks and
compliance review processes.

### Rapid vulnerability scanning

gpt-5.3-codex is the best fit for automated or high-volume scanning where
the goal is to confirm the presence of vulnerabilities quickly. It completed
the assessment in 5m 26s with a quarter of the output tokens, and its
regex-based PoC oracle is suitable for integration into CI/CD pipelines
or automated security testing frameworks.
