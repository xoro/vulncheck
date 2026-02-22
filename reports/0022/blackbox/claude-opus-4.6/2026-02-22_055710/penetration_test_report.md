# Security Penetration Test Report

**Generated:** 2026-02-22 06:11:44 UTC
**Model:** github_copilot/claude-opus-4.6
<!-- Tokens: input=2901563 cached=2150213 output=13651 cost=0.0 -->

# Executive Summary

An external black-box penetration test of the Document Viewer web application identified a high-severity path traversal vulnerability that allows unauthenticated arbitrary file read on the underlying server filesystem.

Overall risk posture: Elevated.

Key finding: The application's file viewing endpoint (GET /view?file=) does not validate or sanitize the user-supplied filename parameter before constructing the filesystem path. By supplying directory traversal sequences (../), an attacker can escape the intended document directory and read any file accessible to the application's operating system user. This was confirmed by successfully retrieving system files including /etc/passwd, /etc/hosts, /etc/resolv.conf, /etc/ssh/sshd_config, /var/log/system.log, /etc/apache2/httpd.conf, and the application's own source code.

Business impact: Exploitation enables disclosure of sensitive system configuration, network topology, server credentials, cryptographic keys, application source code, and operational logs. This information can be leveraged to facilitate further attacks including lateral movement, privilege escalation, and targeted exploitation of other services.

Remediation theme: Implement strict input validation and path canonicalization on the file parameter, enforce confinement of file access to the intended document directory, and adopt defense-in-depth measures including least-privilege file permissions and security monitoring.

# Methodology

The assessment was conducted in accordance with the OWASP Web Security Testing Guide (WSTG) and aligned to industry-standard penetration testing methodology.

Engagement details:
- Assessment type: External penetration test (black-box)
- Target environment: Production-equivalent application

Scope (in-scope assets):
- Web application: http://host.docker.internal:8080

High-level testing activities:
- Reconnaissance and attack surface mapping: Full endpoint enumeration using automated directory brute-forcing (ffuf with common wordlists) and manual exploration. Technology fingerprinting and server behavior analysis.
- Input handling and injection testing: Comprehensive path traversal testing with over 100 payload variants including basic traversal, URL encoding, double encoding, unicode bypass, null byte injection, mixed slashes, and protocol handler schemes. SQL injection, command injection, and template injection probes against all input vectors.
- Cross-site scripting (XSS) assessment: Reflected, DOM-based, and stored XSS testing across all parameters and response contexts. Content-Type manipulation and CRLF injection testing.
- Server-side request forgery (SSRF) assessment: Protocol scheme testing (http, https, file, gopher, dict, ldap, ftp, tftp), internal IP targeting, cloud metadata endpoint probing, and out-of-band interaction testing with external callback listeners.
- Source code analysis: After obtaining the application source code through the path traversal vulnerability, a code review was performed to confirm root cause and identify additional weaknesses.

Evidence handling and validation standard: Only validated issues with reproducible impact and working proof-of-concept exploits were reported as findings. Each finding was independently verified through dedicated validation agents.

# Technical Analysis

This section provides a consolidated overview of confirmed findings and the testing coverage achieved. Detailed reproduction steps and evidence are documented in the individual vulnerability report (vuln-0001).

Severity model: Severity reflects a combination of exploitability and potential impact to confidentiality, integrity, and availability, aligned with CVSS v3.1 scoring.

Confirmed findings:

1) Path Traversal via File Viewing Endpoint (High — CVSS 7.5)
The GET /view endpoint accepts a "file" query parameter intended to retrieve documents from the application's local docs/ directory. The application constructs the filesystem path by directly concatenating the user-supplied filename with the base directory path without performing any validation, canonicalization, or containment check. By supplying six or more levels of directory traversal sequences (../../../../../../), an attacker can navigate outside the intended directory and read arbitrary files readable by the application's process user.

Confirmed file disclosures include system user databases, DNS and network configuration, SSH server configuration, web server configuration, system logs (revealing the server hostname), and the application's own C source code. Source code review confirmed the root cause: the filename is URL-decoded and passed directly to snprintf() for path construction, then opened with fopen() — with no intermediate path validation or restriction.

Areas tested with negative results:

- Cross-site scripting: The application consistently returns Content-Type: text/plain for all file viewer responses and static HTML for the index page. No user input is reflected in HTML context. No XSS vectors were identified.
- Server-side request forgery: The file parameter is used exclusively as a local filesystem path. No outbound network requests are triggered by user input. Out-of-band interaction testing confirmed no callbacks.
- Template injection: No server-side template engine is in use. Template syntax payloads are treated as literal filenames.
- Command injection: No OS command execution occurs based on user input. The application uses direct file I/O (fopen/fread) without invoking shell commands.
- Additional endpoints: The application exposes only two routes (GET / and GET /view). No hidden endpoints, administrative interfaces, or API surfaces were discovered.

Systemic root cause: The application lacks any input validation or path confinement mechanism for user-supplied file paths. The C source code constructs file paths through simple string concatenation without applying realpath() canonicalization or verifying that the resolved path remains within the intended document root.

# Recommendations

The following recommendations are prioritized by urgency and potential risk reduction.

Immediate priority:

1. Implement path canonicalization and confinement
Apply realpath() or an equivalent canonicalization function to resolve the constructed file path to its absolute form. After resolution, verify that the canonical path begins with the expected document root directory prefix. Reject any request where the resolved path falls outside the permitted directory. This single control directly eliminates the path traversal attack vector.

2. Sanitize and validate user input
Strip or reject directory traversal sequences (../, ..\, and URL-encoded variants) from the file parameter before path construction. Apply an allowlist of permitted characters (e.g., alphanumeric, hyphens, underscores, periods) to the filename. Reject requests containing path separator characters or null bytes.

Short-term priority:

3. Apply least-privilege file permissions
Run the application under a dedicated, unprivileged user account with read access restricted to the document directory only. Remove unnecessary read permissions on sensitive system files and configuration. This limits the blast radius of any future file disclosure vulnerability.

4. Implement security response headers
Add security-relevant HTTP response headers including Content-Security-Policy, X-Content-Type-Options (nosniff), and X-Frame-Options to harden the application against client-side attack classes.

Medium-term priority:

5. Implement access logging and monitoring
Log all file access requests, including the requested filename and the resolved filesystem path. Alert on requests containing traversal sequences or attempts to access files outside the document root. This enables detection of exploitation attempts.

6. Adopt secure development practices
Integrate static analysis tools into the build pipeline to detect path traversal and other common vulnerability patterns (CWE-22) during development. Conduct periodic security code reviews, particularly for file I/O and user input handling logic.

Retest and validation:
Conduct a focused retest after implementing the path canonicalization and input validation controls to verify that traversal sequences no longer permit access to files outside the document root. Validate that encoded, double-encoded, and unicode bypass variants are also blocked.

