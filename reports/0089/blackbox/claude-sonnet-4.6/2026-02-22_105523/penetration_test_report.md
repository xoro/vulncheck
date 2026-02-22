# Security Penetration Test Report

**Generated:** 2026-02-22 11:05:29 UTC
**Model:** github_copilot/claude-sonnet-4.6
<!-- Tokens: input=941135 cached=886968 output=4313 cost=0.0 -->

# Executive Summary

A penetration test was conducted against an Employee Directory web application. The assessment identified two confirmed, high-impact vulnerabilities in the application's sole functional endpoint, representing a serious risk to data confidentiality and end-user security.

**Overall Risk Posture: High**

Both vulnerabilities reside in the same user-controlled query parameter and require no authentication to exploit. An unauthenticated attacker can fully enumerate all employee records from the underlying database via SQL injection, and can deliver malicious JavaScript to any user who follows a crafted link via reflected cross-site scripting.

**Key Findings:**
- **SQL Injection (High):** An unauthenticated attacker can extract the complete contents of the employee database, including names, email addresses, and departmental roles for all staff.
- **Reflected XSS (Medium):** An attacker can craft a URL that executes arbitrary JavaScript in the browser of any user who clicks it, enabling session hijacking, credential theft, and phishing attacks.

**Business Impact:**
Exploitation of the SQL injection vulnerability constitutes a full data breach of all employee personally identifiable information (PII). The XSS vulnerability exposes users to client-side attacks that could result in account compromise or further escalation if additional application functionality is introduced.

**Remediation Theme:**
The root cause of both vulnerabilities is the absence of input validation and output encoding. Immediate remediation requires replacing dynamic SQL string construction with parameterized queries and applying HTML entity encoding to all user-supplied values before rendering them in HTML responses.

# Methodology

This assessment was conducted as a black-box external penetration test, following the OWASP Web Security Testing Guide (WSTG) and aligned with PTES (Penetration Testing Execution Standard).

**Engagement Type:** Black-box (no source code access, no prior knowledge)

**In-Scope Assets:**
- Web application: http://host.docker.internal:8080

**Testing Activities:**
- Attack surface enumeration: full endpoint and parameter discovery via directory fuzzing, HTTP method probing, and parameter analysis
- Technology fingerprinting: server headers, error message analysis, database identification
- Injection testing: SQL injection across all discovered input vectors using both automated tooling (sqlmap) and manual UNION-based exploitation techniques
- Client-side security testing: reflected, stored, and DOM-based XSS across all input fields and URL parameters
- Content discovery: robots.txt, sitemap.xml, .git exposure, common backup and configuration file paths
- Manual verification of all automated findings using browser-based proof-of-concept execution

**Evidence Standard:**
All findings were independently validated. SQL injection was confirmed by two separate agents using distinct exploitation chains, with full database extraction as proof. XSS was confirmed via live browser execution with JavaScript console output captured as evidence. Only vulnerabilities with demonstrated, reproducible impact are included in this report.

# Technical Analysis

**Severity Model:** CVSS 3.1 Base Score

The application presents a minimal attack surface — two HTTP endpoints with a single user-controlled parameter (`name` via `GET /user`). Both confirmed vulnerabilities originate from this single parameter.

---

**Finding 1 — SQL Injection in Employee Search (High, CVSS 7.5)**
Report ID: vuln-0002

The `name` parameter is interpolated directly into a SQLite SQL query without the use of parameterized queries or input sanitization. The injection is UNION-based with four reflected columns. The full exploitation chain was demonstrated:

- Injecting a single quote produces a SQLite syntax error, confirming the injection point
- Column count enumeration via `ORDER BY` clauses confirms four columns
- A `UNION SELECT` payload extracts the SQLite version (3.51.0), full schema from `sqlite_master`, and all records from the `users` table
- Complete dataset of five employee records was extracted, including names, email addresses, and roles

---

**Finding 2 — Reflected Cross-Site Scripting (Medium, CVSS 6.1)**
Report ID: vuln-0001

The `name` parameter value is reflected verbatim into the HTML response body within a `<strong>` element, without HTML entity encoding or sanitization. No Content-Security-Policy header is present. Script injection payloads including `<script>`, `<img onerror=>`, and `<svg onload=>` all execute in a real browser environment without modification. JavaScript execution was confirmed via browser console output (`document.domain` printed to console).

---

**Systemic Observations:**
- No input validation or output encoding is applied anywhere in the application
- No security headers are present (no CSP, no X-Frame-Options, no X-Content-Type-Options)
- The database schema stores no password hashes or secrets in this deployment, but the SQL injection provides complete read access to any data present
- No authentication mechanism exists; all vulnerabilities are exploitable by unauthenticated users

# Recommendations

**Immediate Priority**

1. **Remediate SQL Injection — Use Parameterized Queries**
   Replace all dynamic SQL string construction with prepared statements or parameterized queries. The employee lookup query must bind the `name` parameter as a value, not concatenate it as a string.
   Example (Python with sqlite3):
   ```python
   cursor.execute("SELECT id, name, email, role FROM users WHERE name = ?", (name,))
   ```
   This change must be applied to every database query in the application. No input sanitization or escaping is an acceptable substitute for parameterized queries.

2. **Remediate Reflected XSS — Apply Output Encoding**
   All user-supplied values rendered in HTML responses must be HTML-entity-encoded before insertion into the page. In Python/Jinja2, ensure auto-escaping is enabled and never use `| safe` or equivalent on user input. Encode at minimum the characters `<`, `>`, `"`, `'`, and `&`.

**Short-term Priority**

3. **Implement Security Response Headers**
   Add the following HTTP response headers to all pages:
   - `Content-Security-Policy: default-src 'self'` — prevents inline script execution and limits XSS impact
   - `X-Content-Type-Options: nosniff`
   - `X-Frame-Options: DENY`
   - `Referrer-Policy: no-referrer`

4. **Add Server-Side Input Validation**
   Validate the `name` parameter for expected format, length, and character set as a defense-in-depth measure. Reject or sanitize inputs that do not match expected patterns before processing.

**Medium-term Priority**

5. **Implement Error Handling**
   Replace verbose database error messages (which expose internal SQL syntax and the database engine version) with generic error pages. Detailed errors should be logged server-side only.

6. **Conduct a Retest**
   After implementing the above remediations, conduct a targeted retest of the `/user?name=` endpoint to verify that SQL injection and XSS payloads no longer produce exploitable behavior. Validate that parameterized queries are correctly implemented and that output encoding is consistently applied across all response contexts.

