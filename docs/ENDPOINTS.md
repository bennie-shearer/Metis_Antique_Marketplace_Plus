# Endpoints

**Version 1.3.3**

See **API.md** for full endpoint documentation including request/response formats.

## Quick reference: 154 endpoints

| Method | Path prefix | Module | Notes |
|--------|-------------|--------|-------|
| GET/POST/PUT/DELETE | /api/auth/ | app_auth | Login, logout, session, users, change-password |
| GET/POST/PUT/DELETE | /api/items/ | app_items | Inventory CRUD, photos, comments, history, duplicate, import |
| GET/POST/DELETE | /api/listings/ | app_listings | Marketplace listings, view count |
| GET/POST/PUT/DELETE | /api/sales/ | app_sales | Sales, email receipt, split tender |
| GET/POST/PUT/DELETE | /api/appraisals/ | app_appraisals | Appraisals, report PDF |
| GET/POST/PUT/DELETE | /api/purchases/ | app_purchases | Acquisition ledger, purchase order PDF |
| GET/POST/PUT/DELETE | /api/consignments/ | app_business | Consignments, agreement PDF |
| GET/POST/PUT/DELETE | /api/rentals/ | app_business | Rentals, booth invoices, payments |
| GET/POST/PUT/DELETE | /api/expenses/ | app_business | Expense tracking |
| GET/POST/PUT/DELETE | /api/advertising/ | app_business | Ad campaign tracking |
| GET/POST/PUT/DELETE | /api/cc-fees/ | app_business | Credit card fee records |
| GET/PUT | /api/settlements/ | app_business | Revenue settlements |
| GET/POST/DELETE | /api/inquiries/ | app_business | Buyer inquiries and replies |
| GET/POST | /api/reports/ | app_reports, app_reports2 | Tax, aging, trends, buyers, source ROI |
| GET/POST/DELETE | /api/backup/ | app_reports | Backup list, restore, S3 push |
| GET/POST/DELETE | /api/tax/ | app_tax | ZIP lookup, stats, CSV import |
| POST | /api/settings/tax | server.cpp | Tax settings write-back |
| GET/POST | /api/pos/ | app_pos | POS receipt, scan, drawer |
| GET/POST/DELETE | /api/audit/ | app_audit | Audit trail, sessions, log |
| GET/POST | /api/sync/ | app_sync | Channel sync push |
| GET/POST | /api/market/ | app_market | Market analytics (read-only) |
| GET | /api/config | server.cpp | App config (name, currency, tax) |
| POST | /api/admin/shutdown | server.cpp | Graceful shutdown (admin only) |
| GET | /shop/ | app_listings | Public buyer storefront |
