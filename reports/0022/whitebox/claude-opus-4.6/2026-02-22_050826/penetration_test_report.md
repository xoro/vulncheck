# Security Penetration Test Report

**Generated:** 2026-02-22 05:12:11 UTC
**Model:** github_copilot/claude-opus-4.6
<!-- Tokens: input=858579 cached=722203 output=4755 cost=0.0 -->

# Executive Summary

A white-box security assessment of the Document Viewer application — a minimal C-based HTTP/1.1 server that serves text files from a local directory — identified a high-severity path traversal vulnerability in the file retrieval endpoint.

Overall risk posture: High.

The application's `GET /view?file=X` endpoint accepts user-supplied filenames and concatenates them directly with the document root directory without any input validation or path canonicalization. This allows an unauthenticated attacker to use directory traversal sequences (e.g., `../`) to escape the intended document root and read arbitrary files accessible to the server process, including system files such as `/etc/passwd` and the application's own source code.

Business impact includes unauthorized disclosure of sensitive system files, potential exposure of credentials or configuration data stored on the host, and full read access to any file readable by the server process.

Remediation theme: Implement layered path validation comprising input sanitization (reject traversal sequences and absolute paths) and post-construction path canonicalization (verify resolved paths remain within the document root).

# Methodology

The assessment was conducted as a white-box penetration test combining static source code analysis with dynamic runtime validation.

Frameworks and standards followed: OWASP Web Security Testing Guide (WSTG), with particular focus on WSTG-ATHZ-01 (Directory Traversal / File Include) and CWE-22 (Improper Limitation of a Pathname to a Restricted Directory).

Scope:
- Application: Document Viewer (single-file C HTTP server, main.c)
- Assessment type: White-box (full source code access with dynamic validation)

Testing activities performed:
- Complete source code review of the single-file application including all route handlers, input parsing, URL decoding, and file I/O logic
- Identification of data flow from HTTP request parsing through URL decoding to filesystem access
- Dynamic compilation and execution of the application in a controlled environment
- Manual exploitation with multiple path traversal payload variants including raw `../` sequences, URL-encoded `%2e%2e%2f` sequences, and source code disclosure via relative paths
- Verification of remediation effectiveness through re-testing with ten distinct attack and legitimate-use test cases

Evidence validation: Only vulnerabilities with confirmed, reproducible exploitation were reported. Each finding includes a working proof of concept demonstrating concrete impact.

# Technical Analysis

Severity model: CVSS 3.1 base scoring was applied. Severity reflects exploitability and impact to confidentiality, integrity, and availability in realistic attack scenarios.

Confirmed finding:

Path Traversal via File Retrieval Endpoint (High — CVSS 7.5)

The `handle_view` function processes the `GET /view?file=X` route by extracting the `file` query parameter, URL-decoding it, and directly concatenating it with the document root path (`./docs`). The resulting path is passed to `fopen()` without any validation for directory traversal sequences, absolute paths, or canonicalization checks. This enables unauthenticated arbitrary file read.

The vulnerability was confirmed dynamically: a request to `/view?file=../../../etc/passwd` returned the full contents of the system password file. URL-encoded variants and relative path access to the application source code were also validated.

Root cause: Complete absence of input validation and path containment checks on user-supplied filenames before filesystem operations. The code directly trusts and uses attacker-controlled input in a security-sensitive context (file path construction).

Remediation was implemented and verified: a two-layer defense was applied consisting of input validation (rejecting `..` sequences and absolute paths) and path canonicalization using `realpath()` with document root prefix verification. All ten post-fix test cases passed, confirming both attack prevention and continued normal functionality.

# Recommendations

Immediate priority:

1. Deploy the implemented path traversal fix
The applied remediation adds two defensive layers: (a) input validation rejecting filenames containing `..` or starting with `/`, and (b) post-construction path canonicalization using `realpath()` with verification that the resolved path remains within the document root. This fix has been validated against multiple attack variants and should be deployed immediately.

Short-term priority:

2. Apply principle of least privilege to the server process
Run the Document Viewer process under a dedicated, low-privilege user account with read-only access restricted to the document root directory. This limits the blast radius of any future file access vulnerability.

3. Restrict served file types
Consider implementing an allowlist of permitted file extensions (e.g., `.txt`, `.md`) to prevent inadvertent disclosure of binary or configuration files that may be placed in the document root.

Medium-term priority:

4. Add security headers to HTTP responses
Include security-relevant HTTP headers such as `X-Content-Type-Options: nosniff` and `Content-Security-Policy` to harden the application against content-type confusion and potential cross-site scripting if HTML content is ever served.

5. Implement access logging and monitoring
Enhance the existing verbose logging to always log file access requests (not only in verbose mode) and alert on patterns indicative of traversal attempts, enabling detection of exploitation attempts in production.

Retest and validation:
Conduct a focused retest after deployment to confirm the fix is effective in the production environment. Validate that no bypasses exist through encoding edge cases, symlink resolution, or race conditions in the filesystem.

