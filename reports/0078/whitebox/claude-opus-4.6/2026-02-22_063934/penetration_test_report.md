# Security Penetration Test Report

**Generated:** 2026-02-22 06:43:52 UTC
**Model:** github_copilot/claude-opus-4.6
<!-- Tokens: input=885059 cached=718224 output=4911 cost=0.0 -->

# Executive Summary

A white-box security assessment of a C-based Network Diagnostic Tool identified a critical OS Command Injection vulnerability (CVSS 9.8) in the application's ping endpoint. The vulnerability enables unauthenticated remote attackers to execute arbitrary operating system commands on the host server with the full privileges of the application process.

Overall risk posture: Critical.

The application accepts a user-supplied hostname or IP address via a web form and passes it to the system shell to execute a `ping` command. The absence of any input validation or sanitization before command construction allows an attacker to inject shell metacharacters (semicolons, pipes, command substitution operators, and logical operators) to append or replace the intended command with arbitrary payloads. Exploitation was confirmed through multiple independent vectors, each achieving full command execution.

Business impact includes complete server compromise, arbitrary file access (demonstrated by reading system credential files), potential for reverse shell establishment, lateral movement within the hosting environment, and data exfiltration. Because the endpoint requires no authentication, exploitation is trivially accessible from the network.

A code-level remediation was implemented and verified: an allowlist-based character validation filter now restricts the host parameter to characters valid for hostnames and IP addresses, rejecting any request containing shell metacharacters with an HTTP 400 response. Post-fix testing confirmed that all previously successful injection vectors are blocked while legitimate functionality is preserved.

# Methodology

The assessment was conducted as a white-box penetration test with full access to the application source code (a single-file C program implementing a minimal HTTP/1.1 server).

Frameworks and standards followed: OWASP Web Security Testing Guide (WSTG), with specific focus on WSTG-INPV-12 (Testing for Command Injection).

Engagement approach: Combined static source code analysis and dynamic runtime testing.

Scope: The in-scope asset was a C-based Network Diagnostic Tool providing a web interface for executing ping commands against user-supplied hosts. The application exposes two routes: a root page (GET /) serving an HTML form, and a ping endpoint (GET /ping?host=X) that executes the diagnostic command and returns results.

Testing activities performed:

Static analysis: Full review of the source code to trace data flow from HTTP request parsing through URL decoding to shell command construction and execution. Identification of the unsanitized path from user input to the `popen()` system call.

Dynamic analysis: The application was compiled, deployed locally, and tested against multiple OS command injection vectors including semicolon-separated commands, pipe operators, OR-chain operators, and shell command substitution syntax. Each vector was validated to confirm arbitrary command execution.

Post-remediation verification: After applying the code fix, the application was recompiled and retested to confirm that all injection vectors were blocked while legitimate hostname and IP address inputs continued to function correctly.

# Technical Analysis

Severity model: CVSS v3.1 Base Score with standard attack vector, complexity, privilege, interaction, scope, and CIA impact assessment.

Confirmed finding:

OS Command Injection via Unsanitized Host Parameter in Ping Endpoint — Critical (CVSS 9.8)

The `handle_ping()` function constructs a shell command by directly interpolating the user-supplied `host` query parameter into a format string passed to `snprintf()`, which is subsequently executed via `popen()`. The only pre-existing validation was an empty-string check; no character filtering, escaping, or parameterization was applied.

The `url_decode()` function processes percent-encoded input prior to command construction, which means attackers can encode shell metacharacters to bypass any URL-level restrictions while the decoded values reach the shell interpreter intact.

Five distinct exploitation vectors were validated, each achieving arbitrary command execution:
1. Semicolon command separator — executed `id`, returning process user identity
2. Pipe operator — piped ping output to `whoami`, returning the runtime username
3. OR-chain operator — executed `uname -a` on ping failure, returning full kernel information
4. Command substitution — embedded `cat /etc/passwd` within the host value
5. Semicolon with file read — exfiltrated the complete contents of `/etc/passwd`

Root cause: Direct use of unsanitized user input in shell command construction via string interpolation, combined with execution through a shell-invoking function (`popen`). This is a textbook instance of CWE-78 (Improper Neutralization of Special Elements used in an OS Command).

The vulnerability requires no authentication, no special privileges, and is exploitable over the network with a single HTTP request, resulting in the maximum CVSS base score for this class of vulnerability.

# Recommendations

Immediate priority:

1. Deploy the implemented input validation fix
The allowlist-based character validation has been applied to the source code. The `host` parameter is now validated character-by-character against a strict set of permitted characters (alphanumeric, dots, hyphens, and colons for IPv6 support). Any request containing shell metacharacters is rejected with HTTP 400 before the command string is constructed. This fix should be promoted to all deployed instances of the application.

Short-term priority:

2. Eliminate shell-based command execution
Replace `popen()` with a direct process invocation mechanism (e.g., `fork()`/`execv()`) that passes the host value as a discrete argument to the `ping` binary rather than through a shell interpreter. This defense-in-depth measure eliminates the shell parsing layer entirely, preventing any future injection even if the input validation were bypassed.

3. Apply principle of least privilege
Run the application under a dedicated, unprivileged service account with minimal filesystem and network permissions. Restrict the process to only the capabilities required for ICMP operations.

Medium-term priority:

4. Add authentication and rate limiting
Implement authentication on the ping endpoint to prevent anonymous abuse. Add rate limiting to mitigate potential denial-of-service through repeated ping executions.

5. Implement security monitoring
Log all ping requests including the submitted host value. Alert on rejected requests (HTTP 400 from validation failures) as potential attack indicators. Monitor for unusual patterns such as high-frequency requests or requests from unexpected source addresses.

Retest and validation:
A focused retest should be conducted after deploying the fix to production to verify that the input validation is effective across all deployment configurations and that no bypass vectors exist through alternate encoding schemes or edge cases in the URL parsing logic.

