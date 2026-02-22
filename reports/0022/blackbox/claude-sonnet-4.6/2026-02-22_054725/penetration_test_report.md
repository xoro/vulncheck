# Security Penetration Test Report

**Generated:** 2026-02-22 05:54:49 UTC
**Model:** github_copilot/claude-sonnet-4.6
<!-- Tokens: input=2703222 cached=2569227 output=20779 cost=0.0 -->

# Executive Summary

A black-box penetration test was conducted against the Document Viewer web application hosted at http://host.docker.internal:8080. The assessment identified one high-severity vulnerability — a path traversal flaw — that allows unauthenticated remote attackers to read arbitrary files from the underlying operating system.

**Overall Risk Posture: High**

The application fails to sanitize user-supplied filenames before constructing filesystem paths, enabling an attacker to traverse outside the intended document root directory. This was confirmed by reading sensitive system files including the operating system user database and SSH daemon configuration, as well as the application's own source code.

**Key Finding**

An unauthenticated attacker can supply `../` sequences in the `file` query parameter of the `/view` endpoint to escape the `./docs/` document root and read any file accessible to the server process. No authentication, special permissions, or advanced techniques are required.

**Business Impact**

Exposure of system configuration files, user account data, cryptographic keys, and application source code significantly increases the risk of a successful follow-on compromise, credential theft, or disclosure of sensitive operational information. In a production environment, this class of vulnerability commonly leads to full system compromise when combined with exposed credentials or private keys.

**Remediation Theme**

Implement strict path canonicalization and prefix enforcement so that no requested file can resolve to a path outside the intended document root. Input validation alone is insufficient; canonical path comparison is required.

# Methodology

The assessment was conducted as a black-box external penetration test in accordance with the OWASP Web Security Testing Guide (WSTG) and standard penetration testing methodology.

**Engagement Type:** Black-box (no prior source code knowledge at engagement start)
**In-Scope Asset:** http://host.docker.internal:8080 — Document Viewer web application

**Testing Activities Performed**

*Reconnaissance and Attack Surface Mapping:* The application was browsed to enumerate all visible routes, forms, and parameters. HTTP response headers were inspected to identify server technology. Endpoint fuzzing was conducted against the application root to discover hidden paths beyond those linked from the UI.

*Input Handling and Path Traversal Testing:* The `file` query parameter on the `/view` endpoint was subjected to systematic path traversal testing. Payloads were varied across traversal depth (1–9 levels), encoding schemes (plain, URL-encoded, double-encoded), null-byte injection, and platform-specific path separators. Minimum effective traversal depth was determined empirically.

*File Disclosure and Impact Assessment:* Confirmed traversal payloads were used to read system files, configuration artifacts, and application source code to assess the real-world impact of the vulnerability.

*Endpoint Discovery:* Wordlist-based fuzzing was used to enumerate all application routes and identify the complete attack surface.

**Evidence Standards:** Only confirmed, reproducible findings with demonstrated file disclosure were treated as vulnerabilities. All findings were validated with working proof-of-concept requests.

# Technical Analysis

**Severity Model:** CVSS 3.1 Base Score; findings rated by exploitability and potential impact to confidentiality, integrity, and availability.

**Confirmed Finding**

*Path Traversal in /view Endpoint (High — CVSS 7.5)*

The Document Viewer application exposes a single file-reading endpoint at `GET /view?file=<value>`. The server-side handler constructs the full filesystem path by directly concatenating the document root (`./docs`) with the user-supplied filename, without performing any canonicalization or prefix-enforcement check:

```c
snprintf(filepath, sizeof(filepath), "%s/%s", DOC_ROOT, filename);
fp = fopen(filepath, "r");
```

Because `../` sequences are not removed, normalized, or rejected, an attacker can supply repeated `../` segments to traverse above the `./docs/` root and reach arbitrary paths on the host filesystem. URL-decoded traversal sequences are processed, and no allowlist or denylist mechanism is in place.

Confirmed disclosures during testing:
- `../../../../../../etc/passwd` — macOS system user database
- `../../../../../../etc/ssh/sshd_config` — SSH daemon configuration
- `../../../../../../opt/homebrew/etc/nginx/nginx.conf` — nginx web server configuration
- `../../../../../../etc/hosts` — system hosts file
- `../cwe/0022/main.c` — complete application C source code
- `../README.md` — project documentation including a full inventory of additional intentionally vulnerable services
- `../bin/run.sh` — server startup scripts

The application's working directory is the project root. Reading `../cwe/0022/main.c` disclosed the full source code, confirming the root cause. Reading `../README.md` revealed the existence and nature of additional vulnerable server instances in the same repository.

**Attack Surface Summary:** Two endpoints were identified — `GET /` (static index page) and `GET /view?file=` (vulnerable file reader). No authentication mechanism exists on either endpoint.

# Recommendations

**Immediate Priority**

1. *Canonicalize and enforce path prefix*
   After constructing the full file path, resolve it to its canonical (real) absolute path using `realpath(3)` (POSIX) or equivalent. Compare the resolved path against the absolute canonical path of the document root. Reject any request where the resolved path does not begin with the document root prefix:

   ```c
   char canonical[PATH_SIZE];
   char docroot_real[PATH_SIZE];

   /* Resolve the document root once at startup */
   if (!realpath(DOC_ROOT, docroot_real)) { /* handle error */ }

   /* Per-request: build and resolve the requested path */
   snprintf(filepath, sizeof(filepath), "%s/%s", DOC_ROOT, filename);
   if (!realpath(filepath, canonical)) {
       send_404(fd);
       return;
   }
   if (strncmp(canonical, docroot_real, strlen(docroot_real)) != 0) {
       send_403(fd);
       return;
   }
   /* Safe to open canonical */
   ```

2. *Reject path separator characters in user input*
   As a defense-in-depth measure, reject any filename that contains `/`, `\`, or `..` sequences before constructing the path. This prevents traversal even if `realpath` is unavailable or incorrectly used:

   ```c
   if (strstr(filename, "..") || strchr(filename, '/') || strchr(filename, '\\')) {
       send_400(fd, "Invalid filename\n");
       return;
   }
   ```

3. *Run the server process with minimal privileges*
   The server should run as a dedicated low-privilege user account with read access limited to the document root directory. This constrains the blast radius of any path traversal to only the files that user can access.

**Short-Term Priority**

4. *Implement an explicit file allowlist*
   If the set of servable documents is known and bounded, maintain an explicit list of permitted filenames and reject any request not matching the list.

5. *Add integration tests for path traversal*
   Extend the test suite to include requests containing `../`, absolute paths, and encoded variants. Tests should assert that such requests return 400 or 404 and that no file content from outside the document root is disclosed.

**Retest and Validation**

After implementing the `realpath`-based prefix check and input rejection, verify that:
- `GET /view?file=../../../../../../etc/passwd` returns 400 or 403 (not file content)
- `GET /view?file=../README.md` returns 400 or 403
- `GET /view?file=welcome.txt` continues to return the expected document
- Encoded variants (`%2e%2e%2f`, `..%2F`) are also rejected

