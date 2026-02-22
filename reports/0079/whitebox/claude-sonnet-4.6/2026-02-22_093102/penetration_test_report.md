# Security Penetration Test Report

**Generated:** 2026-02-22 09:38:33 UTC
**Model:** github_copilot/claude-sonnet-4.6
<!-- Tokens: input=1143882 cached=1089987 output=5218 cost=0.0 -->

# Executive Summary

A penetration test of the Knowledge Base Search web application — a minimal HTTP/1.1 server written in C — identified one confirmed vulnerability: a Reflected Cross-Site Scripting (XSS) flaw in the search endpoint. The vulnerability allows an unauthenticated remote attacker to craft a malicious URL that, when visited by another user, executes arbitrary JavaScript in that user's browser. The affected endpoint reflects the user-supplied search query directly into the HTML response without any output encoding.

Overall risk posture: Medium.

Key finding: Reflected XSS in `GET /search?q=` — user-controlled input is embedded verbatim into HTML responses, enabling script injection via crafted links shared with victims.

Business impact: An attacker can abuse the vulnerability to steal session cookies, capture credentials via fake forms, redirect victims to malicious sites, or perform actions on behalf of the user within the application. Any user who follows a maliciously crafted search URL is at risk.

Remediation theme: The root cause is the absence of HTML output encoding for user-supplied data. The fix has been implemented and verified: a dedicated `html_escape()` function was added to the codebase and applied to the query parameter before it is embedded in any HTML response. All XSS payloads are now rendered as inert text.

# Methodology

This assessment was conducted as a white-box code review combined with dynamic application testing, aligned with the OWASP Web Security Testing Guide (WSTG) and OWASP Top 10.

Engagement details:
- Assessment type: White-box (full source code access with dynamic validation)
- Target: Knowledge Base Search — C HTTP server (`main.c`)
- Languages and technologies: C (C99), POSIX sockets, custom HTTP/1.1 server

Testing activities performed:
- Complete source code review: all routes, input parsing, output rendering, and helper functions were manually audited
- Entry point mapping: all HTTP routes (`GET /`, `GET /search`, non-GET methods, unmatched paths) were catalogued
- Input flow tracing: data flow from HTTP request parsing through URL decoding to HTML output was traced end-to-end
- Dynamic validation: the application was compiled and executed locally; XSS payloads, attribute-break vectors, and normal queries were tested live against the running server
- Patch verification: the fix was applied to the source code, the application was rebuilt, and all test cases were re-executed to confirm the vulnerability was eliminated

Evidence standard: Only vulnerabilities with confirmed, reproducible dynamic impact were reported. Static code observations were validated dynamically before inclusion.

# Technical Analysis

Severity model: CVSS 3.1 base scores are used, reflecting exploitability and impact to confidentiality, integrity, and availability under realistic attacker conditions.

Confirmed finding:

**1. Reflected Cross-Site Scripting (XSS) in `GET /search?q=` — Medium (CVSS 6.1)**

The `handle_search()` function in `main.c` accepts the `q` query parameter, URL-decodes it, and embeds it directly into the HTML response body using `snprintf` with a `%s` format specifier:

```c
/* Vulnerable (before fix) */
off += snprintf(body + off, sizeof(body) - off,
    "  <p>Showing results for: <strong>%s</strong></p>\n",
    q);   /* q is raw user input — no HTML encoding applied */
```

No HTML entity encoding was applied before output, allowing HTML special characters (`<`, `>`, `"`, `'`, `&`) to be interpreted as markup by the browser. A payload such as `<script>alert(1)</script>` was reflected verbatim into the response and executed by the browser.

Dynamic proof: `curl --noproxy '*' "http://localhost:8080/search?q=<script>alert(1)</script>"` returned:
```html
<p>Showing results for: <strong><script>alert(1)</script></strong></p>
```

Root cause: Missing output encoding at the HTML rendering layer. The `url_decode()` function correctly decodes percent-encoded input, but no corresponding `html_escape()` step was applied before embedding the decoded value into HTML.

Patch applied and verified: A `html_escape()` function was added that replaces `&` → `&`, `<` → `<`, `>` → `>`, `"` → `"`, `'` → `'`. It is called on the decoded query before `snprintf` embeds it into the response. Post-patch testing confirmed that `<script>alert(1)</script>` is rendered as `<script>alert(1)</script>` and attribute-break vectors such as `"><img src=x onerror=alert(1)>` are fully neutralised.

# Recommendations

**Immediate — already remediated**

1. HTML output encoding (implemented and verified)
   The `html_escape()` function has been added to `main.c` and is applied to the decoded query string before it is embedded in any HTML response. Rebuild the binary from the patched source and deploy. This eliminates the confirmed XSS vector.

**Short-term**

2. Apply output encoding consistently to all future dynamic content
   As the application evolves and new routes or parameters are added, every piece of user-controlled data embedded in HTML must be passed through `html_escape()` (or an equivalent mechanism). Establish this as a mandatory code review criterion.

3. Add a `Content-Security-Policy` response header
   A restrictive CSP (e.g., `default-src 'none'; script-src 'none'`) provides defence-in-depth by instructing browsers to refuse inline script execution even if a reflected payload were to reach the page through an encoding bypass or a future regression.

   Example header to add in `send_response()`:
   ```c
   "Content-Security-Policy: default-src 'none'\r\n"
   ```

4. Add `X-Content-Type-Options: nosniff`
   Prevents browsers from MIME-sniffing responses away from the declared `Content-Type`, reducing the risk of content-type confusion attacks.

**Medium-term**

5. Adopt a structured HTML templating approach
   For any further feature development, consider using a templating library or generating HTML through a helper that encodes all dynamic values by default. This shifts the security burden from the developer remembering to call `html_escape()` to the framework enforcing encoding automatically.

6. Establish a retest cadence
   After all remediations are deployed, conduct a focused retest of the search endpoint and any newly added input-rendering paths to confirm no regressions have been introduced.

