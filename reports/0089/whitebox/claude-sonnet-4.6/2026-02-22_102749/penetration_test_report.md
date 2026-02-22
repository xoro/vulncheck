# Security Penetration Test Report

**Generated:** 2026-02-22 10:32:36 UTC
**Model:** github_copilot/claude-sonnet-4.6
<!-- Tokens: input=2672432 cached=2600440 output=12818 cost=0.0 -->

# Executive Summary

The Employee Directory web application — a C-based HTTP server backed by an in-memory SQLite database — was assessed through a combined static code review and live dynamic testing engagement. A single high-severity vulnerability was identified and confirmed: a SQL Injection flaw in the employee name search feature that allows an unauthenticated remote attacker to manipulate database queries, retrieve all records from the employee table, and extract internal database metadata.

Overall risk posture: High.

The root cause is a failure to separate SQL code from user-controlled data. The user-supplied name parameter from the URL query string is concatenated directly into an SQL query string without escaping or parameterization, then executed against the SQLite database (CWE-89).

Key findings include a confirmed SQL Injection in GET /user?name= enabling full table enumeration and UNION-based data extraction (High severity, CVSS 7.5), and SQL error messages reflected verbatim in HTTP 500 responses, providing an attacker with diagnostic feedback to accelerate exploitation.

All employee records — including names, email addresses, and role/department information — are accessible to any unauthenticated caller who issues a crafted HTTP request. In a production deployment handling sensitive personnel data, this represents a direct data breach risk and potential regulatory exposure.

The vulnerability was remediated in-place by replacing the unsafe string-interpolation query construction with SQLite's parameterized prepared statement API. SQL error details were removed from HTTP responses. Post-patch testing confirmed all injection vectors are neutralized while normal functionality is preserved.

# Methodology

This assessment was conducted as a white-box penetration test against a locally hosted C codebase, following the OWASP Web Security Testing Guide (WSTG) and PTES methodology.

Engagement type: White-box static and dynamic analysis.

In-scope asset: Employee Directory HTTP server — C source code (main.c), compiled and executed locally (port 8080).

Testing activities performed:

Source code review — Complete review of main.c to map all request entry points, data flows, SQL interactions, input handling, and error management logic. All routes, parameter extraction functions, URL-decoding helpers, and database query construction paths were examined.

Dynamic application testing — The application was compiled from source and executed with verbose logging. HTTP requests were issued directly to the running server to confirm exploitability of identified code-level findings.

SQL Injection testing — Tautology-based payloads, UNION-based exfiltration payloads, and benign edge-case inputs (names containing literal apostrophes) were submitted to the GET /user?name= endpoint and server responses were inspected.

Patch validation — After applying the parameterized query fix, the same payload suite was re-executed against the patched build to confirm remediation effectiveness.

Evidence validation standard: All findings required dynamic confirmation with observable impact in server responses before being recorded. No speculative findings were reported.

# Technical Analysis

Severity model: CVSS 3.1 Base Score.

Confirmed findings:

1. SQL Injection in GET /user?name= — High (CVSS 7.5)

The handle_user() function constructed SQL queries by directly interpolating the URL-decoded name parameter into a format string via snprintf, then passing the composed string to sqlite3_exec(). No escaping, allowlisting, or parameterization was applied. This allowed an attacker to inject arbitrary SQL syntax through the name query parameter.

Confirmed exploit chains:
- Tautology injection (%27%20OR%20%271%27%3D%271): bypassed the WHERE name= filter and returned all five employee records, demonstrating unauthorized bulk data disclosure.
- UNION-based extraction (x%27%20UNION%20SELECT%201%2Csqlite_version()%2C3%2C4--): appended a UNION SELECT to the original query, returning the SQLite engine version (3.46.1) in the results table — confirming full control over query structure and the ability to extract arbitrary data from accessible tables.

A secondary observation: when sqlite3_exec() returned an error, the raw SQLite error string (including fragments of the SQL query) was embedded in the HTTP 500 response body, providing an attacker with diagnostic feedback to refine injection payloads.

Root causes: user-controlled input treated as trusted SQL code rather than a data value; absence of parameterized queries; no input validation or output encoding between the HTTP request parser and the database layer; SQL error internals surfaced directly to HTTP clients.

Post-patch test results (all injection payloads blocked):
- ' OR '1'='1 → 0 employees returned (previously 5)
- x' UNION SELECT 1,sqlite_version(),3,4-- → 0 employees returned (previously leaked version string)
- Literal apostrophe in name (O'Brien) → handled correctly with no server error

# Recommendations

Immediate priority:

1. Use parameterized prepared statements for all database queries. Replace any SQL query that embeds user-supplied input via string concatenation or format functions with SQLite's prepared statement API: compile the query with a ? placeholder using sqlite3_prepare_v2(), bind the user value with sqlite3_bind_text(), and retrieve results with sqlite3_step() and sqlite3_column_*(). This was applied in the patched build and confirmed effective. No additional escaping of user input is required when parameterized statements are used correctly.

2. Remove SQL error details from HTTP responses. Replace raw sqlite3_errmsg() strings in HTTP error responses with a generic message such as "Internal server error." Log detailed error information server-side only. This prevents attackers from using error-based feedback to enumerate schema details or refine payloads.

Short-term priority:

3. Apply HTML output encoding to user-reflected values. The name parameter is reflected unescaped into the HTML response body. Characters with HTML meaning should be entity-encoded before insertion into HTML output to prevent cross-site scripting if the application is deployed in a browser context.

4. Enforce strict input validation as a defense-in-depth layer. Consider enforcing a maximum length and character allowlist on the name parameter before it reaches the database layer. This reduces attack surface even if a future code change inadvertently reintroduces unsafe query construction.

Retest and validation:

After applying all remediations, re-execute the payload suite documented in the vulnerability report against the patched build to confirm that tautology injections return zero results, UNION-based payloads return zero results and leak no column data, SQL error strings are absent from all HTTP response bodies, and legitimate queries with special characters function correctly.

