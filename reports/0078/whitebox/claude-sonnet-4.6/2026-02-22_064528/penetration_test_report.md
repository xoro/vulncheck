# Security Penetration Test Report

**Generated:** 2026-02-22 06:50:51 UTC
**Model:** github_copilot/claude-sonnet-4.6
<!-- Tokens: input=1487665 cached=1413230 output=7972 cost=0.0 -->

# Executive Summary

A white-box security assessment was conducted against a Network Diagnostic Tool — a minimal C-based HTTP/1.1 server providing a browser-accessible ping utility. The assessment identified one Critical-severity vulnerability that enables complete remote code execution (RCE) without authentication.

**Overall risk posture: Critical.**

**Key finding:**
An OS Command Injection vulnerability (CWE-78, CVSS 9.8) exists in the `/ping` endpoint. User-supplied input to the `host` query parameter is URL-decoded and embedded verbatim into a shell command string executed via `popen()`. Any unauthenticated remote attacker can inject arbitrary shell commands and execute them with the privileges of the server process.

**Business impact:**
Full compromise of the host system is achievable in a single unauthenticated HTTP request. An attacker can read arbitrary files (including `/etc/passwd` and other sensitive system data), enumerate the system, and — depending on the deployment context — escalate privileges or pivot to internal network services. The process user was confirmed to hold `sudo` membership, further increasing the blast radius.

**Remediation theme:**
The vulnerability was remediated by introducing a strict allowlist validation function (`is_valid_host()`) that rejects any `host` value containing characters outside the set valid for hostnames and IP addresses. The fix was applied, rebuilt, and verified end-to-end. For long-term hardening, the architectural recommendation is to replace `popen()` with a direct `fork()`/`execvp()` pattern, which bypasses the shell entirely and eliminates this class of vulnerability regardless of input validation gaps.

# Methodology

The assessment followed a white-box penetration testing methodology aligned with OWASP Testing Guide (WSTG) v4 and the PTES (Penetration Testing Execution Standard).

**Engagement type:** White-box — full source code access provided alongside a pre-compiled binary.

**In-scope asset:**
- Source file: `main.c` (Network Diagnostic Tool, C99, HTTP/1.1 server)
- Compiled binary and dynamically executed server on port 8080

**Testing activities performed:**

*Static analysis:*
- Complete review of all source code, including HTTP request parsing, query string handling, URL decoding, and command construction logic
- Identification of all user-controlled data flows from HTTP input to system calls
- Review of all external calls (`popen`, `snprintf`, `sscanf`, `read`, `write`) for unsafe patterns

*Dynamic analysis:*
- The application was compiled for the target platform (`aarch64`) and executed locally
- Functional baseline confirmed via legitimate `GET /ping?host=127.0.0.1` and `GET /ping?host=localhost` requests
- Multiple OS command injection payloads were delivered via HTTP (direct and URL-encoded) to confirm exploitability and measure impact
- Post-patch regression testing confirmed the fix blocks all tested injection vectors while preserving legitimate functionality

**Evidence standard:** Only confirmed, reproducible vulnerabilities with demonstrated impact were reported. All findings include working proof-of-concept requests and observed responses.

# Technical Analysis

**Severity model:** CVSS 3.1 Base Score. Critical ≥ 9.0, High 7.0–8.9, Medium 4.0–6.9, Low < 4.0.

---

**Finding 1 — OS Command Injection in `/ping` endpoint (Critical, CVSS 9.8)**
*(Detailed in vulnerability report vuln-0001)*

The `handle_ping()` function in `main.c` constructs a shell command by directly embedding the user-supplied, URL-decoded `host` parameter into a format string:

```c
// Line 239 (before fix)
snprintf(cmd, sizeof(cmd), "ping -c 3 %s 2>&1", host);
fp = popen(cmd, "r");
```

Because `popen()` invokes `/bin/sh -c`, all shell metacharacters in `host` are interpreted. No sanitization or allowlist validation was present before the fix.

**Exploitation was confirmed via five vectors:**

| Vector | Payload | Effect |
|---|---|---|
| Semicolon chaining | `host=127.0.0.1;id` | Executes `id` — confirmed process identity |
| URL-encoded bypass | `host=127.0.0.1%3Bid` | `url_decode()` converts `%3B`→`;` before command build |
| Pipe injection | `host=127.0.0.1\|uname -a` | Replaces ping output with OS fingerprint |
| Standalone injection | `host=;id;hostname` | No valid host required — pure command execution |
| File read | `host=127.0.0.1;cat /etc/passwd` | Full `/etc/passwd` exfiltration confirmed |

The process identity confirmed as `uid=1000(pentester)` with `sudo` group membership.

**Root cause:** Unsanitized user input passed to a shell interpreter via `popen()`. The application's own `url_decode()` helper decodes percent-encoded metacharacters *before* the command is built, defeating any naive URL-level filtering.

**Fix applied:** A new `is_valid_host()` allowlist function was inserted (lines 190–209 of patched source). It permits only `[A-Za-z0-9.\-:]` (RFC 952/1123 hostname characters and IPv6 colon notation) with a 253-character maximum. A guard block was added in `handle_ping()` immediately after URL decoding, returning HTTP 400 on any rejected input. All injection payloads were confirmed to return 400 after patching; legitimate requests return 200 with correct output.

# Recommendations

**Immediate priority**

1. **Deploy the patched binary**
   The `is_valid_host()` allowlist guard has been applied and verified. Rebuild from the patched `main.c` and redeploy. Do not run the unpatched binary in any environment reachable by untrusted users.

2. **Replace `popen()` with `fork()`/`execvp()` (architectural hardening)**
   The current fix is correct and sufficient, but `popen()` fundamentally passes the command to `/bin/sh -c`, meaning any future change that widens the allowlist or introduces a bypass risk would re-expose the application. The definitive fix is to eliminate shell involvement entirely:
   - `fork()` a child process
   - Set up a pipe between parent and child
   - In the child, call `execvp("ping", (char*[]){ "ping", "-c", "3", host, NULL })` directly
   - The `host` argument is passed as a discrete argument to `ping`, never interpreted by a shell

   This makes OS command injection structurally impossible regardless of the `host` value.

**Short-term priority**

3. **Add authentication and access control**
   The diagnostic endpoint is unauthenticated and globally accessible. Any user who can reach port 8080 can invoke system commands (post-fix: limited to ping; pre-fix: unrestricted RCE). Restrict access to trusted internal networks via firewall rules, or add at minimum HTTP Basic Authentication.

4. **Implement rate limiting**
   There is no throttling on the `/ping` endpoint. A single client can issue unlimited requests, enabling abuse (e.g., network scanning via ping, or denial-of-service through resource exhaustion). Implement per-IP request rate limiting.

5. **Drop privileges at startup**
   The server runs as the user who starts it. If that user holds elevated permissions (e.g., `sudo`), any future vulnerability has wider impact. Apply `setuid()`/`setgid()` at startup to drop to a dedicated low-privilege service account.

**Medium-term priority**

6. **Structured output handling**
   Ping output is returned as raw `text/plain` directly to the browser. If this is ever changed to `text/html`, the raw output becomes an XSS vector. Return output with `Content-Type: text/plain` consistently (already done) and consider escaping if HTML rendering is ever introduced.

7. **Retest after changes**
   After applying the `fork()`/`execvp()` architectural change, conduct a focused retest of the `/ping` endpoint including boundary conditions, encoding edge cases, and resource exhaustion scenarios to confirm the vulnerability class is eliminated.

