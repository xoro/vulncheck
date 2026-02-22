# Security Penetration Test Report

**Generated:** 2026-02-22 04:56:51 UTC
**Model:** github_copilot/claude-sonnet-4.6
<!-- Tokens: input=853547 cached=801765 output=6097 cost=0.0 -->

# Executive Summary

A penetration test of the Document Viewer application (a C-based HTTP file server) identified a critical path traversal vulnerability that allows any unauthenticated remote attacker to read arbitrary files from the host system. The vulnerability was exploited to retrieve `/etc/passwd` during testing, demonstrating the full impact of unrestricted file disclosure. The finding has been remediated and the fix verified. Overall risk posture was **High** prior to remediation.

**Key finding:** An unauthenticated attacker can supply a crafted `file` parameter containing directory traversal sequences (`../`) or their URL-encoded equivalents to escape the intended document root and read any file accessible to the server process — including system credential files, application source code, private keys, and configuration files containing secrets.

**Business impact:** Successful exploitation exposes sensitive operating system and application data to external parties without any authentication requirement. In production deployments, this could result in disclosure of credentials, private keys, customer data, or internal configuration, leading to further compromise, regulatory risk, and reputational damage.

**Remediation theme:** The fix was applied and verified during this engagement. Path canonicalization using `realpath()` with a strict document-root prefix check now blocks all traversal variants, while legitimate file access continues to function correctly.

# Methodology

This engagement was conducted as a white-box penetration test against a local C source code repository, following the OWASP Web Security Testing Guide (WSTG) and aligned to PTES (Penetration Testing Execution Standard) methodology.

**Engagement type:** White-box (full source code access)

**In-scope assets:**
- Local C source codebase: `main.c` — a minimal HTTP/1.1 document viewer server

**Testing activities:**
- Complete static source code review: architecture, data flows, input handling, file I/O paths, HTTP parsing
- Dynamic testing: compilation and execution of the application, followed by live exploitation attempts against the running server on `localhost:8080`
- Input validation testing: all parameters accepted by the `/view` endpoint, including URL-encoded and mixed-encoding variants
- Path traversal testing across all encoding variants (plain `../`, percent-encoded `%2e%2e%2f`, mixed `..%2F`)
- Post-fix regression testing: verification that traversal attempts are blocked and legitimate access is preserved

**Evidence standard:** Only confirmed, fully reproducible vulnerabilities with demonstrated impact were reported. All findings were validated with live exploitation returning actual file content.

# Technical Analysis

**Severity model:** CVSS 3.1 Base Score

**Confirmed Finding:**

**1 — Path Traversal in `/view?file=` Parameter (High, CVSS 7.5)**

The `handle_view()` function in `main.c` accepts a user-supplied `file` query parameter, URL-decodes it, and concatenates it with the document root (`./docs`) to construct a filesystem path:

```c
// Line 252 — vulnerable (pre-fix)
snprintf(filepath, sizeof(filepath), "%s/%s", DOC_ROOT, filename);
fp = fopen(filepath, "r");
```

No canonicalization or boundary validation was applied. An attacker supplying `../../../../etc/passwd` caused the constructed path to resolve outside the document root, and `fopen()` returned the contents of `/etc/passwd` with an HTTP 200 response.

Three distinct attack variants were confirmed during live testing:
- Plain traversal: `?file=../../../../etc/passwd` → HTTP 200, full `/etc/passwd` content returned
- Fully percent-encoded: `?file=%2e%2e%2f%2e%2e%2f%2e%2e%2fetc%2fpasswd` → HTTP 200
- Mixed encoding: `?file=..%2F..%2F..%2F..%2Fetc%2Fpasswd` → HTTP 200

The URL decode function (lines 148–165) decoded percent-encoded sequences before path construction, meaning encoding-based bypass of any naive string filter would also succeed.

**Root cause:** Absence of path canonicalization and document-root boundary enforcement after user input is incorporated into a filesystem path.

**Remediation applied:** `realpath()` is now called on both the document root and the constructed path. The resolved canonical path is checked to confirm it begins with the canonical document root using a strict prefix check that prevents prefix-collision attacks. The fix was rebuilt and verified: all four traversal variants now return HTTP 400; all legitimate file requests return HTTP 200.

# Recommendations

**Immediate priority**

1. **Path canonicalization and boundary enforcement (applied)**
   The fix applied during this engagement uses `realpath()` to resolve all `..` sequences and symbolic links, followed by a strict prefix check against the canonical document root. This approach is correct and should be retained. Ensure this pattern is applied consistently to any future file-serving features added to the application.

2. **Reject `..` at input validation layer (defense in depth)**
   In addition to the `realpath()` check, add an explicit rejection of any filename containing `..` or `/` before path construction. This provides defense-in-depth: if the `realpath()` path is ever bypassed or misconfigured, the secondary check prevents traversal.

   ```c
   if (strstr(filename, "..") != NULL || strchr(filename, '/') != NULL) {
       send_400(fd, "Invalid filename\n");
       return;
   }
   ```

**Short-term priority**

3. **Run the server under a dedicated low-privilege account**
   The current server process reads files as the user who launched it. A dedicated service account with read access restricted to the document root limits the blast radius of any future file disclosure vulnerability.

4. **Add an allowlist for file extensions**
   Restrict served files to expected extensions (e.g., `.txt`, `.md`). Reject requests for other extensions to prevent unintentional disclosure of binary files, executables, or configuration files that may be placed in or near the document root.

5. **Enforce a response size limit**
   The current `RESP_SIZE` buffer (65,536 bytes) silently truncates files larger than this limit. Add explicit handling so oversized files return an appropriate error rather than silently partial content.

**Medium-term priority**

6. **Add integration tests for path traversal regression**
   Include automated tests that verify `../` and percent-encoded traversal sequences are rejected after any future refactoring of file-serving logic.

7. **Review symlink handling**
   `realpath()` resolves symlinks. Ensure the document root does not contain or permit symlinks that point outside the intended directory, as these would be followed by the current implementation.

**Retest guidance**
The applied fix was verified during this engagement. A focused retest should be conducted after any future changes to the `handle_view()` function or URL decoding logic to confirm the boundary check remains effective.

