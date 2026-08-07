# Metis Antique Marketplace Plus -- API Reference

**Version 1.3.3**

Base URL: `http://localhost:8480` (HTTP) or `https://localhost:8481` (HTTPS).

All `/api/` endpoints except `POST /api/auth/login` and `GET /api/config`
require: `Authorization: Bearer <token>`

Responses are JSON. Write endpoints (POST/PUT/DELETE) return HTTP 403 for
viewer role. User management endpoints require admin role.

---

## Config (1 endpoint)

### GET /api/config
No authorization required. Returns safe client-facing config values.
```json
{
  "currency": "USD",
  "currency_symbol": "$",
  "currency_code": "USD",
  "currency_locale": "en-US",
  "app_name": "Metis Antique Marketplace Plus",
  "version": "1.3.3",
  "tax_enabled": true,
  "tax_rate": 0.0825,
  "tax_label": "TX Sales Tax (8.25%)"
}
```

---

## Authentication (8 endpoints)

### POST /api/auth/login
Body: `{"username":"admin","password":"Antique#2026"}`
Response: `{"token":"<hex>","user":"admin","role":"admin"}`
No Authorization header required.

### POST /api/auth/logout
Deletes current session token from database.
Response: `{"ok":true}`

### GET /api/auth/me
Response: `{"id":1,"username":"admin","role":"admin","created_at":"2026-06-20T..."}`

### POST /api/auth/change-password
Available to all roles. Body: `{"old_password":"...","new_password":"..."}`
Response: `{"ok":true}` or HTTP 401 if current password incorrect.

### GET /api/users
Admin only. Returns array of all users (passwords never returned).

### POST /api/users
Admin only. Body: `{"username":"...","password":"...","role":"dealer"}`
Role: admin | dealer | viewer. Response: `{"id":4}` (HTTP 201)

### PUT /api/users/:id
Admin only. Body: `{"role":"viewer"}` and/or `{"password":"newpass"}`
Guards: cannot remove last admin, cannot demote last admin.
Response: `{"ok":true}`

### DELETE /api/users/:id
Admin only. Guards: cannot delete self, cannot delete last admin.
Response: `{"ok":true}`

---

## Items / Inventory (6 endpoints)

### GET /api/items
Query params: `status`, `category`, `q` (search), `page`, `limit`
Response: array of item objects.
Fields: `id, title, category, era, maker, origin, material, description,
condition, cost_price, asking_price, status, provenance, photo_ref,
consignor_name, consignor_pct, source, created_at, updated_at`

### GET /api/items/stats
```json
{
  "inventory": 42,
  "listed": 8,
  "sold": 17,
  "inventory_value": 84500.00,
  "inventory_cost": 31200.00
}
```

### GET /api/items/:id
Returns single item. HTTP 404 if not found.

### POST /api/items
Required: `title`, `category`
Optional: `era, maker, origin, material, description, condition (default: Good),
cost_price (default: 0), asking_price (default: 0), status (default: inventory),
provenance, photo_ref, consignor_name, consignor_pct, source`
Response: `{"id":N}` (HTTP 201)

### PUT /api/items/:id
Same fields as POST. `updated_at` auto-set.
Response: `{"ok":true}`

### DELETE /api/items/:id
Hard delete. Response: `{"ok":true}`

---

## Listings (4 endpoints)

### GET /api/listings
Fields: `id, item_id, title, channel, list_price, list_type, auction_end,
views, watchers, status, created_at`

### POST /api/listings
Required: `item_id`, `channel`, `list_price`
Optional: `list_type` (fixed|auction), `auction_end`
Side effect: sets item status to 'listed'.
Response: `{"id":N}` (HTTP 201)

### DELETE /api/listings/:id
Soft delete (sets status to 'removed'). Response: `{"ok":true}`

### POST /api/listings/:id/view
Increments view counter. Response: `{"ok":true}`

---

## Sales (7 endpoints)

### GET /api/sales
Query params: `limit`, `offset`
Fields: `id, item_id, title, cost_price, sale_price, platform_fee,
shipping_cost, net_proceeds, tax_rate, tax_amount, tax_exempt,
payment_method, payment_method2, payment_amount1, payment_amount2,
buyer_name, buyer_email, sale_date, channel, notes, margin_pct`

### GET /api/sales/summary
```json
{
  "month_revenue": 14320.00,
  "month_net": 13100.00,
  "month_count": 7,
  "rolling30_revenue": 18400.00,
  "avg_margin_pct": 38.4
}
```

### POST /api/sales
Required: `item_id`, `sale_price`
Optional: `listing_id, platform_fee, shipping_cost, payment_method,
buyer_name, buyer_email, channel, sale_date, notes, tax_exempt (bool)`

Tax is calculated automatically from `tax.rate` in config.pson unless
`tax_exempt: true` is passed. Tax rate and amount are stored immutably
on the sale record.

Side effect: sets item status to 'sold'.
Response: `{"id":N}` (HTTP 201)

### PUT /api/sales/:id
Same optional fields as POST. Response: `{"ok":true}`

### DELETE /api/sales/:id
Deletes sale and resets item status to 'inventory'. Response: `{"ok":true}`

### GET /api/sales/:id/invoice
Returns HTML invoice page for the sale. Opens in browser for printing.

### POST /api/sales/:id/email-receipt
Sends HTML receipt to the buyer email recorded on the sale.
Returns HTTP 503 if `email.enabled = false` in config.pson.
Returns HTTP 400 if the sale has no buyer email.
Response: `{"ok":true}` or `{"error":"..."}`

---

## Appraisals (3 endpoints)

### GET /api/appraisals
Fields: `id, item_id, title, appraiser, appraised_at, value_low, value_high,
condition, notes, status`
Status values: pending | in review | complete

### POST /api/appraisals
Required: `item_id`
Optional: `appraiser, value_low, value_high, condition, notes,
status (default: pending)`
Response: `{"id":N}` (HTTP 201)

### PUT /api/appraisals/:id
Fields: `appraiser, value_low, value_high, condition, notes, status`
`appraised_at` auto-updated. Response: `{"ok":true}`

---

## Market (3 endpoints)

### GET /api/market/categories
Revenue and profit by category across all sales.
Response: `[{"category":"Jewelry","sold_count":3,"revenue":15800,"avg_profit":2100}]`

### GET /api/market/trend
Monthly revenue for last 12 months, newest first.
Response: `[{"month":"2026-06","count":7,"revenue":14320}]`

### GET /api/market/top
Top 10 sold items by profit.
Response: `[{"title":"...","category":"...","sale_price":N,"cost_price":N,"profit":N}]`

---

## Photos (3 endpoints)

### GET /api/photos/:item_id
Returns all photos for an item.
Fields: `id, item_id, filename, caption, sort_order, created_at`

### POST /api/photos/:item_id
Multipart form upload. Field: `photo` (image file).
Optional: `caption`
Response: `{"id":N}` (HTTP 201)

### DELETE /api/photos/:id
Deletes photo record and file from disk. Response: `{"ok":true}`

---

## Comments / Notes (4 endpoints)

### GET /api/items/:id/notes
Returns dealer notes for an item ordered by created_at descending.

### POST /api/items/:id/notes
Body: `{"content":"..."}`
Response: `{"id":N}` (HTTP 201)

### GET /api/items/:id/inquiries
Returns buyer inquiries linked to an item.

### POST /api/inquiries/:id/replies
Body: `{"content":"..."}`
Response: `{"id":N}` (HTTP 201)

---

## Inquiries (3 endpoints)

### GET /api/inquiries
Returns all buyer inquiries with reply counts.
Fields: `id, item_id, item_title, buyer_name, buyer_email, buyer_phone,
subject, message, status, created_at, reply_count`

### GET /api/inquiries/summary
```json
{"open": 3, "closed": 12, "total": 15}
```

### PUT /api/inquiries/:id
Body: `{"status":"closed"}` or `{"status":"open"}`
Response: `{"ok":true}`

---

## Purchases and Expenses (7 endpoints)

### GET /api/purchases
Returns all purchase records.

### POST /api/purchases
Records a purchase (stock acquisition or expense).

### GET /api/purchases/:id
Single purchase record.

### PUT /api/purchases/:id
Update purchase record.

### DELETE /api/purchases/:id
Delete purchase record.

### GET /api/expenses/summary
```json
{"month_total": 1240.00, "ytd_total": 8430.00}
```

### GET /api/reports/pnl
Query params: `from` (date), `to` (date)
Returns profit and loss breakdown by category for the date range.

---

## Audit (2 endpoints)

### GET /api/audit
Returns audit trail entries ordered by created_at descending.
Fields: `id, user_id, username, action, entity, entity_id, detail, created_at`

### GET /api/sessions
Admin only. Returns all active sessions.
Fields: `id, user_id, username, created_at, expires_at`

---

## WebSocket

### WS /ws/logs
Requires admin role (validated via Authorization header during upgrade).
Streams server log lines as JSON objects in real time:
```json
{"ts":"2026-06-21 02:15:33.412","level":"system","msg":"Backup written: ..."}
```
On connect, the last 50 log lines are replayed as history, followed by
`{"type":"history_end"}`. Live lines are pushed as they are written.

---

## HTTP status codes

| Code | Meaning                                      |
|------|----------------------------------------------|
| 200  | OK                                           |
| 201  | Created (POST returning new id)              |
| 400  | Bad request (missing required field)         |
| 401  | Unauthorized (no valid session)              |
| 403  | Forbidden (wrong role)                       |
| 404  | Not found                                    |
| 409  | Conflict (duplicate username, last admin)    |
| 500  | Internal server error                        |
| 503  | Service unavailable (email not configured)   |

---

## Reports

All report endpoints require authentication. Admin and dealer roles.

### GET /api/reports/tax

Monthly sales tax report for state Comptroller filing.

Query parameters:
- `year` (optional) -- 4-digit year, e.g. `2026`. Omit for all time.

Response: `{ year, tax_label, total_tax_collected, total_gross, total_taxable_gross, months: [...] }`

### GET /api/reports/tax/pdf

Print-ready HTML version of the tax report. Opens in new tab via `Api.openUrl()`.
Same `year` query parameter as above.

### GET /api/reports/aging

Items in inventory status for more than N days.

Query parameters:
- `days` (optional, default from config `app.inventory_aging_days` or 90)

Response: array of `{ id, title, category, sku, condition, asking_price, cost_price, created_at, days_in_stock }`

### GET /api/reports/category-trend

Revenue by category over the last N months.

Query parameters:
- `months` (optional, default 12)

Response: array of `{ category, month, count, revenue, net }`

### GET /api/reports/buyers

Buyer analytics: repeat buyers, lifetime value, average order value.

Response: array of `{ buyer_name, buyer_email, purchase_count, lifetime_value, lifetime_net, first_purchase, last_purchase, avg_order_value }`

### GET /api/reports/source-roi

Acquisition source ROI: sell-through %, margin, average days to sell.

Response: array of `{ source, items_acquired, items_sold, sell_through_pct, total_cost, total_revenue, total_net, roi_pct, avg_days_to_sell }`

---

## Backup

### GET /api/backup/list

List backup files with size, modification date, and SHA-256 hash. Admin only.

Response: array of `{ filename, size_bytes, modified, sha256 }`

### POST /api/backup/restore

Restore the database from a backup file. Admin only.

Body: `{ "filename": "antique-2026-07-31.db" }`

Response: `{ ok, sha256 }`

### POST /api/backup/push-s3

Push the most recent backup to an S3-compatible endpoint. Admin only.
Requires `s3 {}` section in config.pson with `enabled = true`.

Response: `{ ok, note, file, url, size_bytes }`

---

## Document generation

All document endpoints return `text/html` suitable for browser printing.
Open via `Api.openUrl()` which appends `?token=` for authentication.

### GET /api/sales/:id/gift-receipt

Print-ready gift receipt (no cost/margin fields shown).

### GET /api/sales/:id/packing-slip

Per-sale packing slip with item details and shipping information.

### GET /api/consignments/:id/agreement

Print-ready consignor agreement with terms and signature lines.

### GET /api/appraisals/:id/report

Formatted appraisal report with value opinion and appraiser signature line.

### GET /api/purchases/:id/po

Purchase order with cost breakdown and vendor/buyer signature lines.

---

## Tax / ZIP lookup

### GET /api/tax/lookup

Look up the tax rate for a US ZIP code.

Query parameters:
- `zip` -- 5-digit US ZIP code

Response: `{ zip, state, county, city, rate, label, source }`
- `source`: `"zip_rates"` if found in zip_rates.pson, `"default"` if falling back to config.pson

### GET /api/tax/stats

Returns whether the ZIP rate table is fully loaded.

Response: `{ status, sample_hits }` where `status` is `"full"`, `"partial"`, or `"sample_only"`

### POST /api/tax/import

Import ZIP tax rates from browser CSV upload. Admin only.
Writes to `zip_rates.pson` only -- `config.pson` is never modified.

Body: `{ "rows": [{ "zip": "77001", "state": "TX", "county": "Harris", "city": "Houston", "rate": 0.0825 }, ...] }`

Response: `{ ok, written, skipped }`

### DELETE /api/tax/import/reset

Clear `zip_rates.pson` before a fresh import. Admin only.

### POST /api/tax/import/finalize

Write the closing brace to `zip_rates.pson` after the last chunk. Admin only.

---

## Settings

### POST /api/settings/tax

Update tax configuration live and persist to config.pson. Admin only.

Body: `{ "enabled": true, "rate": "0.0825", "label": "Sales Tax (8.25%)", "nexus_state": "TX" }`

Response: `{ ok, saved, enabled, rate, label, nexus_state }`
- `saved`: true if config.pson was written successfully

---

## Layaway

All layaway endpoints require authentication.

### GET /api/layaway

List all layaway plans. Optional query param `status` filters by `active`, `completed`, or `cancelled`.

Response: array of plan objects with fields: `id, item_id, item_title, customer_name, customer_email, customer_phone, sale_price, deposit_amount, balance_due, total_paid, duration_days, due_date, status, notes, created_at, completed_at, cancelled_at`

### GET /api/layaway/summary

Counts and totals grouped by status.

Response: `{ active: {count, balance_due, total_collected}, completed: {...}, cancelled: {...}, total_balance_due }`

### GET /api/layaway/:id

Single plan.

### GET /api/layaway/:id/payments

Payment history for a plan.

Response: array of `{ id, amount, payment_method, receipt_ref, notes, paid_at }`

### POST /api/layaway

Create a new layaway plan. Records the initial deposit as the first payment.

Body: `{ item_id, customer_name, customer_email, customer_phone, sale_price, deposit_amount, payment_method, duration_days, notes }`

Validation: deposit must meet `layaway.min_deposit_pct` from config.pson (default 20%).

Response: `{ ok, id }`

### POST /api/layaway/:id/payment

Record a partial payment. Auto-completes the plan when `balance_due <= 0.01`.

Body: `{ amount, payment_method, receipt_ref, notes }`

Response: `{ ok, total_paid, balance_due, status }`

### POST /api/layaway/:id/cancel

Cancel an active plan. Calculates cancellation fee from `layaway.cancellation_fee_pct`.

Response: `{ ok, cancel_fee, refund_amount }`

### DELETE /api/layaway/:id

Hard delete a plan and all its payments. Admin only.

---

## Price Suggestion

### GET /api/items/:id/price-suggestion

Returns comparable sold items in the same category (last 365 days) with price statistics and a suggested asking price.

Response:
```json
{
  "category": "Books & Maps",
  "comparable_sales": 12,
  "min_price": 25.00,
  "max_price": 150.00,
  "avg_price": 67.50,
  "median_price": 60.00,
  "avg_days_to_sell": 45.2,
  "suggested_price": 60.00,
  "comps": [
    { "title": "...", "condition": "Good", "sale_price": 55.00, "sale_date": "2026-06-01" }
  ]
}
```

`suggested_price` is the median of comparable sales. Falls back to `cost_price * 2.5` if no comparable sales exist.

---

## Audit Verification

### GET /api/audit/verify

Verify HMAC-SHA256 signatures on all audit trail entries. Admin only.

Returns `{"enabled":false}` if `audit.signing_key` is not set in config.pson.

Response: `{ enabled, total, valid, invalid, unsigned }`
- `valid` — entries whose signature matches
- `invalid` — entries whose signature does not match (possible tampering)
- `unsigned` — entries created before signing was enabled

---

## Backup (additional)

### POST /api/backup/checkpoint

Trigger a manual WAL checkpoint -- flushes WAL frames to the main database file. Admin only.

The server also runs an automatic checkpoint every hour when `database.checkpoint_enabled = true` (default).

Response: `{ ok }`
