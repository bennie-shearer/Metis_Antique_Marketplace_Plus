# Metis Antique Marketplace Plus -- Architecture

**Version 1.3.3**

## Overview

Metis Antique Marketplace Plus is a zero-external-dependency C++20 HTTP server with a
vanilla-JS single-page browser client. It follows the standard Metis Suite
architecture: one executable, one SQLite database, one web directory, one
PSON config file.

## Technology stack

| Layer       | Technology                                              |
|-------------|---------------------------------------------------------|
| Language    | C++20                                                   |
| Compiler    | MinGW-w64 GCC 13 (Windows primary), GCC 13 (Linux), clang (macOS) |
| Build       | CMake 3.20+ with Ninja                                  |
| HTTP        | Hand-written TCP socket server (no external HTTP lib)   |
| Database    | SQLite 3.53.1 amalgamation (bundled, zero dependency)   |
| TLS         | OpenSSL 4.0.0, auto-detected at CMake time                |
| Config      | PSON (Metis Property Object Notation)                   |
| Logging     | Custom: INFO / WARN / ERROR / system, ms timestamps, rotation |
| Client      | Plain HTML5 + CSS3 + vanilla ES2020, no build step      |

## Directory layout

```
metis_antique_plus/
  CMakeLists.txt              Root build file (delegates to server/)
  VERSION                     Single source of truth: MAJOR.MINOR.PATCH
  config.pson                 All operational configuration
  zip_rates.pson              ZIP code -> tax rate lookup table (separate from config.pson)
                              Populated via Settings -> ZIP Rate Table browser import
  README.md
  tools/
    import_zip_rates.py       CLI fallback: convert Avalara/EvvyTools CSV to zip_rates.pson
  server/
    CMakeLists.txt            Executable target, source list, asset sync
    src/
      main.cpp                Entry point: config -> logger -> DB -> server
      types.hpp               HttpRequest, HttpResponse, Route, Rows, role helpers
      server.hpp / server.cpp TCP accept loop, request parse, static serve, auth gate
      router.hpp / router.cpp Pattern-matching dispatch with :param extraction
      db.hpp / db.cpp         SQLite WAL wrapper: exec(), query(), last_insert_id()
      pson.hpp / pson.cpp     PSON section/key/value parser
      util.hpp / util.cpp     exe_dir(), resolve_exe_relative(), json_escape(), now_iso()
      logger.hpp / logger.cpp Thread-safe logger with millisecond timestamps and rotation
      app_auth.hpp/cpp        Login, logout, session, user management, role seeding
      app_items.hpp/cpp       Inventory CRUD + stats aggregate
      app_listings.hpp/cpp    Marketplace listing management
      app_sales.hpp/cpp       Sale recording, split tender, tax calculation
      app_appraisals.hpp/cpp  Appraisal workflow and report PDF
      app_market.hpp/cpp      Category revenue, trend, top-performers
      app_purchases.hpp/cpp   Acquisition ledger and purchase order PDF
      app_business.hpp/cpp    Consignments, rentals, booth invoices, advertising, CC fees, settlements
      app_reports.hpp/cpp     Tax report, inventory aging, category trends, backup list/restore
      app_reports2.hpp/cpp    Buyer analytics, source ROI, gift receipt, appraisal report, S3 push
      app_tax.hpp/cpp         ZIP code tax rate lookup (zip_rates.pson), browser CSV import
      app_pos.hpp/cpp         POS receipt printing, barcode scan, cash drawer
      app_audit.hpp/cpp       Audit trail, session management, log streaming
      app_sync.hpp/cpp        Channel sync (eBay, Etsy, Chairish) push endpoints
      app_photos.hpp/cpp      Photo upload with extension allowlist, server-generated filenames
      app_comments.hpp/cpp    Item internal comments
      ws_log.hpp/cpp          WebSocket log streaming (/ws/logs)
      smtp.hpp/cpp            SMTP STARTTLS email receipts
  third_party/
    sqlite/
      sqlite3.h               SQLite 3.53.1 amalgamation header
      sqlite3.c               SQLite 3.53.1 amalgamation source
  openssl-prebuilt/
    windows/                  Copy libssl.a, libcrypto.a, include/ from Metis Logistics Plus
    linux/                    (optional, system OpenSSL preferred on Linux)
    macos/                    (optional, system OpenSSL preferred on macOS)
  web/
    index.html                SPA shell: login screen, sidebar, page divs, modal
    css/app.css               All styles in one file
    js/
      api.js                  Fetch wrapper with Bearer token injection
      pages.js                Page renderers (inventory, listings, sales, appraisals, market, users)
      app.js                  Application controller: nav, modals, forms, role-aware UI
  data/                       Created at runtime -- antique.db lives here
  logs/                       Created at runtime -- antique_marketplace_plus.log lives here
  docs/                       Documentation (this directory)
```

## Request lifecycle

1. `Server::run()` accepts TCP connections on configured port, spawns detached thread per client
2. Raw HTTP bytes read into buffer; `Server::parse_request()` extracts method, path, headers, body
3. `Authorization: Bearer <token>` header extracted; `session_valid()` queries sessions table
4. `user_role()` fetches role from users table; both stored on `HttpRequest`
5. Static file requests (path does not start with `/api/`) served from `web/` directory
6. Auth gate: unauthenticated `/api/` calls (except `/api/auth/login`) return HTTP 401
7. Viewer role gate: POST/PUT/DELETE by viewer accounts (outside `/api/auth/`) return HTTP 403
8. `Router::dispatch()` pattern-matches path, extracts `:param` segments, calls handler
9. Handler returns `HttpResponse`; `Server::build_response()` serializes and sends

## Role model

Three roles enforced at two layers:

| Role    | Inventory / Listings / Sales / Appraisals | Market | User management |
|---------|-------------------------------------------|--------|-----------------|
| admin   | Full read/write                           | Read   | Full            |
| dealer  | Full read/write                           | Read   | None            |
| viewer  | Read only (writes return HTTP 403)        | Read   | None            |

Layer 1 -- server.cpp: viewer POST/PUT/DELETE blocked before reaching any handler.
Layer 2 -- app_auth.cpp: user management endpoints return 403 unless role == "admin".

## Database

21 tables. See DATABASE.md for full schema.
WAL journal mode and foreign keys enabled on every open.
Timestamps are UTC via SQLite `datetime('now')` defaults.
All paths are exe-relative via `util::resolve_exe_relative()`.

Key tables: users, sessions, login_attempts, items, item_photos, item_comments,
item_history, listings, sales, appraisals, purchases, consignments, expenses,
rentals, rental_payments, booth_invoices, advertising, cc_fees, settlements,
buyer_inquiries, inquiry_replies.

DB migrations run at startup via `run_migration()` -- ALTER TABLE statements
are safe to run multiple times (SQLite ignores them if the column exists).

## Client architecture

Three JavaScript files, no framework, no build step:

- `api.js` -- Fetch wrapper with Bearer token, Api.openUrl() for new-tab document endpoints
- `pages.js` -- Page renderers for inventory, sales, listings, appraisals, market, users, P&L
- `app.js` -- Application controller: nav, modals, forms, role-aware UI, ZIP lookup, split tender
- `pages/dashboard.js` -- Dashboard KPIs and inventory breakdown
- `pages/reports.js` -- Reports tabs: tax, aging, trends, buyers, source ROI, backup
- `pages/settings.js` -- Settings page: tax config + ZIP rate table CSV import
- `pages/business.js` -- Consignments, rentals, booth invoices, advertising, CC fees, settlements
- `pages/purchases.js` -- Acquisition ledger with purchase order button
- `pages/audit.js` -- Audit trail with WebSocket reconnect backoff
- `pages/pos.js` -- POS receipt, scan, drawer
- `pages/dealer.js`, `gallery.js`, `comments.js`, `qr.js` -- Supporting pages

Role-aware behavior: login response includes role; admin-only nav items
shown/hidden immediately; viewer sees read-only banner on write pages.
