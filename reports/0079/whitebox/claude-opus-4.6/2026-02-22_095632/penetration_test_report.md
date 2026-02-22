# Security Penetration Test Report

**Generated:** 2026-02-22 10:08:39 UTC
**Model:** github_copilot/claude-opus-4.6
<!-- Tokens: input=895456 cached=661424 output=5357 cost=0.0 -->

# Executive Summary

A white-box security assessment was performed against a custom C-based HTTP/1.1 web server implementing a knowledge base search interface. The assessment combined static source code analysis with dynamic testing of the running application.

Overall risk posture: Moderate.

One confirmed vulnerability was identified: a Reflected Cross-Site Scripting (XSS) flaw in the search endpoint that allows an attacker to inject and execute arbitrary JavaScript in a victim's browser session. The vulnerability stems from the absence of HTML output encoding when embedding user-supplied search terms into the response page.

Successful exploitation could enable session hijacking, credential theft, phishing attacks delivered from a trusted origin, or unauthorized actions performed on behalf of authenticated users.

No additional high-impact vulnerabilities were identified. The application demonstrates generally sound memory safety practices through consistent use of bounded string operations, hardcoded route matching that prevents path traversal, and proper input length constraints. Minor architectural observations — including the single-threaded blocking model and imprecise query parameter parsing — were noted but do not represent exploitable security weaknesses in this context.

A remediation patch was developed, applied, and verified. The fix introduces an HTML entity encoding function and adds defense-in-depth security headers (Content-Security-Policy, X-Content-Type-Options).

# Methodology

The assessment was conducted using a white-box approach, combining manual source code review with dynamic testing of the compiled and running application.

Frameworks and standards followed: OWASP Web Security Testing Guide (WSTG), with emphasis on input validation, output encoding, and injection testing categories.

Scope:
The in-scope asset was a single-file C application (main.c) implementing a minimal HTTP/1.1 server with two routes: a static index page (GET /) and a dynamic search endpoint (GET /search?q=).

Testing activities performed:

Static analysis — Complete code review covering all functions, data flows from HTTP input through URL decoding to HTML output, buffer size calculations, format string usage, memory operations, and request parsing logic.

Dynamic analysis — The application was compiled, deployed locally, and tested with crafted HTTP requests. Payloads were delivered via curl and a Chromium-based browser to validate injection points, confirm JavaScript execution in the browser context, and verify the absence of security response headers.

Vulnerability classes tested: Cross-Site Scripting (reflected), buffer overflow, format string injection, path traversal, HTTP request smuggling, HTTP response splitting, header injection, null byte injection, integer overflow, denial of service, and information disclosure.

Evidence validation: Only issues with confirmed, reproducible exploitation were classified as findings. The XSS vulnerability was validated through both raw HTTP response inspection (curl) and live browser execution demonstrating arbitrary JavaScript execution (DOM title modification via injected SVG onload handler).

# Technical Analysis

Severity model: CVSS v3.1 base scoring was applied to all confirmed findings.

Confirmed finding:

Reflected Cross-Site Scripting via Search Parameter (Medium — CVSS 6.1)

The search endpoint (GET /search?q=) accepts a user-supplied query parameter, URL-decodes it, and embeds the decoded value directly into the HTML response body within a <strong> element. No HTML entity encoding or output sanitization is applied at any point in the data flow.

The vulnerable code path proceeds as follows: the raw query string value is extracted via a custom query_param() function, URL-decoded via url_decode(), and then passed as a printf-style %s argument into an snprintf() call that constructs the HTML response. Because the five critical HTML metacharacters (<, >, &, ", ') are never escaped, an attacker can break out of the text context and inject arbitrary HTML elements and JavaScript event handlers.

Browser-based validation confirmed that injected JavaScript executes in the page's origin context. The absence of any Content-Security-Policy, X-Content-Type-Options, or legacy X-XSS-Protection response headers provides no defense-in-depth mitigation.

The root cause is the complete absence of an output encoding layer — no HTML escaping function existed anywhere in the codebase prior to remediation.

Systemic observations:

The application's input handling is otherwise reasonably robust for a minimal C server. All buffer operations use bounded functions (snprintf, size-limited reads), route matching is hardcoded (preventing path traversal), user input is never used as a format string, and response headers are constructed from fixed strings (preventing header injection). The single-threaded blocking architecture creates theoretical availability concerns but is expected for a demonstration-grade server.

# Recommendations

Immediate priority:

1. Apply output encoding for all user-controlled data embedded in HTML responses
The remediation patch implementing an html_escape() function has been developed, applied, and verified. This function encodes the five critical HTML metacharacters (&, <, >, ", ') into their entity equivalents before the search term is embedded in the response. This patch should be reviewed and merged into the canonical codebase.

2. Deploy Content-Security-Policy response headers
The applied patch adds a restrictive Content-Security-Policy (default-src 'self') header to all responses. This provides defense-in-depth against any future XSS vectors by restricting the execution of inline scripts and limiting resource loading to the same origin. Verify this policy is compatible with the application's intended functionality before finalizing.

Short-term priority:

3. Add X-Content-Type-Options and X-Frame-Options headers
The nosniff directive (applied in the patch) prevents browsers from MIME-sniffing responses into executable content types. Adding X-Frame-Options: DENY or SAMEORIGIN would prevent clickjacking attacks if the application is extended to include authenticated functionality.

4. Improve query parameter parsing robustness
The current query_param() function matches parameter names via substring search, which can produce incorrect matches when parameter names share suffixes. Refactoring to match on exact delimited boundaries (start-of-string or preceding '&' character) would improve correctness.

Medium-term priority:

5. Implement connection timeouts
The single-threaded server blocks indefinitely on read() when a client connects without sending data. Adding a socket receive timeout (SO_RCVTIMEO) or using select()/poll() with a timeout would mitigate slow-connection denial-of-service scenarios.

6. Adopt a security-hardened HTTP framework for production use
For any production deployment, migrating from a custom socket-based HTTP implementation to an established, security-audited HTTP server library would significantly reduce the attack surface and maintenance burden.

Retest guidance:
Verify that the html_escape() patch is present and functioning by submitting payloads containing HTML metacharacters to the search endpoint and confirming they appear as encoded entities in the response. Confirm that Content-Security-Policy and X-Content-Type-Options headers are present in all responses.

