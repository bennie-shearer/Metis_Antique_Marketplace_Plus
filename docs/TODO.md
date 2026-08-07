# Metis Antique Marketplace Plus -- TODO

**Version 1.3.3**

---

## Completed

- [x] Multi-photo gallery per item (v1.0.5)
- [x] Dealer internal comments / notes (v1.0.5)
- [x] Buyer inquiry system with reply threads (v1.0.5)
- [x] Public buyer storefront at /shop (v1.0.6)
- [x] Audit & Logs page with trail, log viewer, sessions (v1.0.7)
- [x] Failed logins written to DB (v1.0.7)
- [x] Item detail 6-tab modal: Details|Photos|Notes|Purchase|Inquiries|Audit (v1.0.7/v1.0.9)
- [x] Purchases ledger with full cost breakdown (v1.0.8/v1.0.9)
- [x] Expenses tracking by category (v1.0.8/v1.0.9)
- [x] P&L report with date range and by-category table (v1.0.8/v1.0.9)
- [x] Item picker dropdown for purchase recording (v1.0.9)
- [x] Mobile layout -- hamburger sidebar below 768px (v1.1.7)
- [x] Keyboard navigation -- arrows, /, n, Ctrl+Enter (v1.1.7)
- [x] WebSocket real-time log streaming /ws/logs (v1.1.7)
- [x] QR code label printing -- pure-JS SVG QR encoder (v1.1.7)
- [x] SQLite updated to 3.53.1 (v1.1.8)
- [x] OpenSSL 4.0.0 prebuilt added for Windows (v1.1.8)
- [x] TLS listener on tls_port 8481 (v1.2.2)
- [x] All hardcoded operational values moved to config.pson (v1.2.16)
- [x] Email receipts via SMTP STARTTLS (v1.2.16)
- [x] GET /api/config endpoint (v1.2.16)
- [x] i18n support -- 6 locales (v1.2.14)
- [x] Font size controls (v1.2.14)
- [x] Dashboard page with KPIs (v1.2.15)
- [x] Multi-currency via Intl.NumberFormat (v1.2.22)
- [x] TLS/AES/Post-Quantum badges in sidebar (v1.2.23)
- [x] Treasure chest logo -- logo.svg + icon.svg (v1.2.20)
- [x] App name driven by config.pson app.name (v1.2.28)
- [x] Consignments module (v1.2.30)
- [x] Rentals module (v1.2.30)
- [x] Advertising module (v1.2.30)
- [x] Credit card fee calculator (v1.2.30)
- [x] Per-dealer inventory isolation -- owner_id on items and sales (v1.2.31)
- [x] SKU auto-generation PREFIX-YYYY-NNNNN (v1.2.31)
- [x] Code 128 barcode SVG renderer on QR labels (v1.2.31)
- [x] Automatic settlement checks -- nightly thread (v1.2.31)
- [x] Dealer personal dashboard (v1.2.31)
- [x] Vendor rent collection + automated booth discount engine (v1.2.32)
- [x] Three-tier discount: early payment, loyalty, multi-booth (v1.2.32)
- [x] Booth invoices with overdue detection and late fees (v1.2.32)
- [x] User email and display_name fields (v1.2.34)
- [x] Session revoke from Users page (v1.2.34)
- [x] Portfolio page -- inventory value by category + ROI by source (v1.2.34)
- [x] Consignor statement -- printable HTML per consignor (v1.2.34)
- [x] Bulk CSV import UI (wired to POST /api/items/import) (v1.2.34)
- [x] Sales CSV export button (wired to GET /api/sales/export) (v1.2.34)
- [x] Full documentation suite -- all 17 Metis Docs Model files (v1.2.55)
- [x] BACKGROUND.md with Table of Contents (v1.2.55)
- [x] CONFIGURATION.md -- all config.pson parameters documented (v1.2.55)
- [x] DATA_MODEL.md -- all 18 tables with columns (v1.2.55)
- [x] GPU / Kubernetes / Container stubs in config.pson compute block (v1.2.55)
- [x] Thread pool -- fixed-size worker pool replacing per-connection detach() (v1.2.56)
- [x] CSPRNG session tokens -- OpenSSL RAND_bytes / CryptGenRandom / /dev/urandom (v1.2.56)
- [x] Photo upload path traversal fix -- extension allowlist, server-generated filenames (v1.2.56)
- [x] Security response headers -- X-Content-Type-Options, X-Frame-Options, HSTS, Referrer-Policy (v1.2.56)
- [x] ASCII compliance -- all non-ASCII chars removed from C++ and JS source (v1.2.56)
- [x] Version alignment -- all docs, JS headers, README updated to 1.2.56 (v1.2.56)
- [x] Cache-bust ?v= parameters on all index.html script/stylesheet references (v1.2.56)
- [x] PDF / print-ready export -- P&L, sales, tax report, consignor agreement, packing slip (v1.2.57/v1.2.104)
- [x] Reporting & Analytics suite -- 6 report tabs, SVG charts, zero external libraries (v1.2.104)
- [x] Backup & Restore UI -- SHA-256 integrity, restore with confirmation (v1.2.104)
- [x] Buyer analytics, source ROI, gift receipt, split tender, appraisal/PO PDFs, S3 push stub (v1.2.114)
- [x] Settings tax config -- 50 states + DC, live write-back to config.pson (v1.2.110/v1.2.111)
- [x] ZIP-code sales-tax lookup -- ~41,000 US ZIPs, browser CSV import, separate from config.pson (v1.2.115-v1.2.119)
- [x] Audit signing, price recommendation, layaway, incremental backup (v1.2.126)
- [x] Complete logging / audit coverage -- items, consignments, appraisals (v1.2.129)
- [x] Security hardening -- path traversal, SQL injection, remote DoS fixes (v1.2.136)
- [x] Layaway deposit + audit signature race fixed (last_insert_id) (v1.2.137)
- [x] Buyer-inquiry PII protection -- capability tokens; X-Forwarded-For rate-limit bypass closed (v1.2.138)
- [x] Attribute-context XSS fixed; 31 escaping helpers consolidated to one (v1.2.140)
- [x] Tamper-evident audit chain -- deletion / alteration now detectable (v1.2.141)
- [x] Compiler warnings enabled -- 369 latent warnings fixed; MinGW-clean build (v1.2.143-v1.2.145)
- [x] Audit history made un-erasable; correct actor attribution (v1.2.148/v1.2.149)
- [x] Consignment creation now logged -- dead code after return fixed (v1.3.0)
- [x] API test suite "Quiet console" option -- clears expected 401/404 noise on a clean run (v1.3.1)
- [x] Dashboard TLS badges reveal on any HTTPS connection, not only the config flag (v1.3.2)


---

## Deferred (require external services or significant scope)

- [ ] eBay / 1stDibs / Etsy API integration for automatic listing sync
- [ ] FIDO2 / WebAuthn second factor for admin accounts
- [ ] Let's Encrypt / ACME automatic certificate renewal

Items previously listed here have shipped; see the Completed section above and
CHANGELOG.md for details.
