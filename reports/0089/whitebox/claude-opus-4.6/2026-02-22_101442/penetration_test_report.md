# Security Penetration Test Report

**Generated:** 2026-02-22 10:22:03 UTC
**Model:** github_copilot/claude-opus-4.6
<!-- Tokens: input=1444984 cached=1277093 output=4739 cost=0.0 -->

# Executive Summary

A white-box security assessment of the Employee Directory application — a C-based HTTP server backed by an in-memory SQLite database — identified two confirmed vulnerabilities affecting the `/user` search endpoint.

Overall risk posture: Elevated.

Key findings:
A critical SQL injection vulnerability was confirmed in the employee name search feature. By injecting crafted SQL syntax into the `name` query parameter, an attacker could bypass query logic to extract the entire employee database, enumerate the database schema via UNION-based injection, and potentially manipulate or destroy data. This vulnerability required no authentication and was remotely exploitable over the network.

A reflected cross-site scripting (XSS) vulnerability was also confirmed in the same endpoint. User-supplied input was rendered directly into HTML responses without entity encoding, enabling injection of arbitrary JavaScript. In a production deployment with authenticated sessions, this could facilitate session hijacking or credential theft.

Both vulnerabilities have been remediated. The SQL injection was resolved by replacing direct string interpolation with parameterized queries using the SQLite prepared statement API. The XSS was resolved by introducing an HTML entity encoding function applied to all user-controlled and database-sourced output rendered in HTML responses. SQL error messages previously exposed to end users have also been suppressed.

Remediation theme: Enforce strict separation between code and data at all trust boundaries — parameterized queries for database interactions and context-appropriate output encoding for HTML rendering.

# Methodology

The assessment was conducted as a white-box (source code available) security review of a C-language web application, combining static code analysis with dynamic testing of the running application.

Frameworks and standards followed: OWASP Web Security Testing Guide (WSTG), with particular focus on WSTG-INPV-05 (SQL Injection) and WSTG-INPV-01 (Reflected Cross-Site Scripting).

Engagement type: White-box assessment with full source code access and dynamic validation.

In-scope assets:
The single-file C application (`main.c`) implementing an HTTP/1.1 server with an in-memory SQLite employee database, compiled and tested locally on port 8080.

Testing activities performed:
Source code was reviewed to trace all data flows from HTTP request parsing through URL decoding, query string extraction, SQL query construction, and HTML response generation. All user-controllable input vectors were identified and mapped to their respective sinks (SQL queries and HTML output). The application was compiled, executed, and tested dynamically using crafted HTTP requests to confirm exploitability. Proof-of-concept payloads were developed for each finding. After remediation, regression testing confirmed that fixes eliminated the vulnerabilities while preserving normal application functionality.

Evidence validation standard: Only issues with confirmed, reproducible exploitation were reported. Each finding includes working proof-of-concept payloads and observed application responses.

# Technical Analysis

Severity model: CVSS 3.1 base scoring was applied, reflecting exploitability and potential impact to confidentiality, integrity, and availability.

Confirmed findings:

1) SQL Injection in Employee Search Endpoint (Critical — CVSS 9.8)
The `handle_user` function constructed SQL queries by directly interpolating URL-decoded user input into a WHERE clause via `snprintf`. No parameterized queries, prepared statements, or input sanitization were employed. This permitted full SQL injection, confirmed through tautology-based data extraction (dumping all employee records) and UNION-based schema enumeration (extracting the database DDL). Additionally, raw SQLite error messages were returned to the client on query failure, providing attackers with detailed feedback to refine injection payloads.

2) Reflected Cross-Site Scripting in Search Results (Medium — CVSS 6.1)
The user-supplied `name` parameter was reflected into the HTML response body without HTML entity encoding, within a `<strong>` element. Database column values rendered in result table cells were similarly unescaped. Injection of `<script>` tags was confirmed to render as executable HTML in the response.

Systemic root causes:
Both vulnerabilities stem from insufficient separation of user-controlled data from executable contexts — SQL for the injection finding, and HTML for the XSS finding. The application lacked any output encoding or parameterization layer, treating all string data as trusted.

# Recommendations

Immediate priority:

1. Adopt parameterized queries for all database interactions
All SQL statements that incorporate external input must use the SQLite prepared statement API (`sqlite3_prepare_v2`, `sqlite3_bind_text`, `sqlite3_step`, `sqlite3_finalize`). String interpolation via `snprintf` or similar functions must never be used to construct SQL containing user-supplied values. This remediation has been applied.

2. Apply context-appropriate output encoding for all rendered content
All user-controlled and database-sourced values rendered into HTML must be processed through an HTML entity encoder that escapes, at minimum, the characters `<`, `>`, `&`, `"`, and `'`. This remediation has been applied.

3. Suppress internal error details from HTTP responses
Database error messages, stack traces, and internal diagnostics must not be returned to clients. Generic error messages should be presented, with detailed diagnostics logged server-side only. This remediation has been applied.

Short-term priority:

4. Implement Content-Security-Policy headers
Add a strict Content-Security-Policy HTTP response header (e.g., `default-src 'self'`) to provide defense-in-depth against any residual or future XSS vectors.

5. Add security-relevant HTTP headers
Include `X-Content-Type-Options: nosniff`, `X-Frame-Options: DENY`, and `Referrer-Policy: strict-origin-when-cross-origin` in all HTTP responses.

Medium-term priority:

6. Introduce input validation and length constraints
Apply allowlist-based input validation where feasible (e.g., restrict employee name searches to alphanumeric characters and common name punctuation). Enforce reasonable maximum lengths at the application layer.

7. Establish a secure development review process
Integrate static analysis tooling into the build pipeline to detect injection and encoding deficiencies before deployment.

Retest and validation:
Regression testing has confirmed that the applied remediations eliminate both the SQL injection and XSS vulnerabilities. Normal search functionality is preserved. A follow-up review is recommended after any future changes to input handling or query construction logic.

