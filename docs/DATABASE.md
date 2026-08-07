# Database

**Version 1.3.3**

Metis Antique Marketplace Plus uses SQLite 3.53.1 (bundled amalgamation).
WAL journal mode and foreign key enforcement are enabled on every open.
All timestamps are UTC via SQLite `datetime('now')` defaults.

## File location

`data/antique.db` relative to the server executable.
Created automatically on first run. Never modify while the server is running.

## Backup

Nightly backup runs at `app.backup_hour` (default 2 AM) using the SQLite
online backup API. Backup files are written to `app.backup_dir` (default
`backups/`) as `antique-YYYY-MM-DD.db`. Retention: `app.backup_keep` days
(default 7).

Manual backup: `GET /api/backup/list`, `POST /api/backup/restore`.

## Tables

21 tables total. Foreign keys cascade or set-null as noted.

---

### users
System accounts. Roles: `admin`, `dealer`, `viewer`.

| Column     | Type    | Constraints              | Notes                    |
|------------|---------|--------------------------|--------------------------|
| id         | INTEGER | PK AUTOINCREMENT         |                          |
| username   | TEXT    | NOT NULL UNIQUE          |                          |
| pass_hash  | TEXT    | NOT NULL                 | bcrypt                   |
| role       | TEXT    | NOT NULL DEFAULT 'dealer'|                          |
| created_at | TEXT    | NOT NULL DEFAULT now()   | UTC                      |

---

### sessions
Active login sessions. Token stored in browser localStorage.

| Column     | Type    | Constraints              | Notes                    |
|------------|---------|--------------------------|--------------------------|
| token      | TEXT    | PK                       | CSPRNG hex               |
| user_id    | INTEGER | NOT NULL REFERENCES users|                          |
| expires_at | TEXT    | NOT NULL                 | UTC                      |
| created_at | TEXT    | NOT NULL DEFAULT now()   | UTC                      |

---

### login_attempts
Failed login IP tracking for rate limiting.

| Column       | Type    | Constraints            |
|--------------|---------|------------------------|
| id           | INTEGER | PK AUTOINCREMENT       |
| ip_addr      | TEXT    | NOT NULL               |
| attempted_at | TEXT    | NOT NULL DEFAULT now() |

---

### items
Core inventory. Central table referenced by most other tables.

| Column        | Type    | Constraints                    | Notes                        |
|---------------|---------|--------------------------------|------------------------------|
| id            | INTEGER | PK AUTOINCREMENT               |                              |
| title         | TEXT    | NOT NULL                       |                              |
| category      | TEXT    | NOT NULL                       |                              |
| era           | TEXT    |                                |                              |
| maker         | TEXT    |                                |                              |
| origin        | TEXT    |                                |                              |
| material      | TEXT    |                                |                              |
| source        | TEXT    |                                | Acquisition source for ROI   |
| description   | TEXT    |                                |                              |
| condition     | TEXT    | NOT NULL DEFAULT 'Good'        |                              |
| cost_price    | REAL    | NOT NULL DEFAULT 0             | Purchase cost                |
| asking_price  | REAL    | NOT NULL DEFAULT 0             |                              |
| status        | TEXT    | NOT NULL DEFAULT 'inventory'   | inventory/listed/sold        |
| provenance    | TEXT    |                                |                              |
| photo_ref     | TEXT    |                                | Primary photo filename       |
| consignor_name| TEXT    |                                |                              |
| consignor_pct | REAL    |                                | Consignor split %            |
| created_at    | TEXT    | NOT NULL DEFAULT now()         |                              |
| updated_at    | TEXT    | NOT NULL DEFAULT now()         |                              |

---

### item_photos
Multiple photos per item.

| Column     | Type    | Constraints                         | Notes            |
|------------|---------|-------------------------------------|------------------|
| id         | INTEGER | PK AUTOINCREMENT                    |                  |
| item_id    | INTEGER | NOT NULL REFERENCES items ON DELETE CASCADE |        |
| filename   | TEXT    | NOT NULL                            | Server-generated |
| caption    | TEXT    | NOT NULL DEFAULT ''                 |                  |
| is_primary | INTEGER | NOT NULL DEFAULT 0                  | 1 = primary      |
| sort_order | INTEGER | NOT NULL DEFAULT 0                  |                  |
| uploaded_by| TEXT    |                                     |                  |
| created_at | TEXT    | NOT NULL DEFAULT now()              |                  |

---

### item_comments
Internal dealer notes per item.

| Column     | Type    | Constraints                         |
|------------|---------|-------------------------------------|
| id         | INTEGER | PK AUTOINCREMENT                    |
| item_id    | INTEGER | NOT NULL REFERENCES items ON DELETE CASCADE |
| author     | TEXT    | NOT NULL                            |
| body       | TEXT    | NOT NULL                            |
| created_at | TEXT    | NOT NULL DEFAULT now()              |

---

### item_history
Audit trail of field-level changes to items.

| Column     | Type    | Constraints                  |
|------------|---------|------------------------------|
| id         | INTEGER | PK AUTOINCREMENT             |
| item_id    | INTEGER | NOT NULL REFERENCES items    |
| field      | TEXT    | NOT NULL                     |
| old_value  | TEXT    |                              |
| new_value  | TEXT    |                              |                              |
| changed_by | TEXT    |                              |                              |
| changed_at | TEXT    | NOT NULL DEFAULT now()       |                              |
| hmac       | TEXT    | NOT NULL DEFAULT ''          | HMAC-SHA256. Set `audit.signing_key` to enable. Empty = unsigned. |

---

### listings
Marketplace listings per item (eBay, Etsy, Chairish, etc.).

| Column      | Type    | Constraints                  | Notes                  |
|-------------|---------|------------------------------|------------------------|
| id          | INTEGER | PK AUTOINCREMENT             |                        |
| item_id     | INTEGER | NOT NULL REFERENCES items    |                        |
| channel     | TEXT    | NOT NULL                     | eBay / Etsy / etc.     |
| list_price  | REAL    | NOT NULL                     |                        |
| list_type   | TEXT    | NOT NULL DEFAULT 'fixed'     | fixed / auction        |
| auction_end | TEXT    |                              |                        |
| listing_url | TEXT    |                              |                        |
| views       | INTEGER | NOT NULL DEFAULT 0           |                        |
| watchers    | INTEGER | NOT NULL DEFAULT 0           |                        |
| status      | TEXT    | NOT NULL DEFAULT 'active'    | active / ended / sold  |
| created_at  | TEXT    | NOT NULL DEFAULT now()       |                        |

---

### sales
Completed sales. Tax rate and amount stored immutably at time of sale.

| Column          | Type    | Constraints                | Notes                              |
|-----------------|---------|----------------------------|------------------------------------|
| id              | INTEGER | PK AUTOINCREMENT           |                                    |
| item_id         | INTEGER | NOT NULL REFERENCES items  |                                    |
| listing_id      | INTEGER | REFERENCES listings        | NULL for direct/in-person sales    |
| buyer_name      | TEXT    |                            |                                    |
| buyer_email     | TEXT    |                            |                                    |
| sale_price      | REAL    | NOT NULL                   | Gross sale price                   |
| platform_fee    | REAL    | NOT NULL DEFAULT 0         |                                    |
| shipping_cost   | REAL    | NOT NULL DEFAULT 0         |                                    |
| net_proceeds    | REAL    | NOT NULL DEFAULT 0         | sale_price - platform_fee - shipping |
| tax_rate        | REAL    | NOT NULL DEFAULT 0         | Rate at time of sale. Immutable.   |
| tax_amount      | REAL    | NOT NULL DEFAULT 0         | round(sale_price * tax_rate, 2)    |
| tax_exempt      | INTEGER | NOT NULL DEFAULT 0         | 1 = resale certificate / exempt    |
| payment_method  | TEXT    |                            | cash / card / check / etc.         |
| payment_method2 | TEXT    | NOT NULL DEFAULT ''        | Split tender: second method        |
| payment_amount1 | REAL    | NOT NULL DEFAULT 0         | Split tender: first amount         |
| payment_amount2 | REAL    | NOT NULL DEFAULT 0         | Split tender: second amount        |
| sale_date       | TEXT    | NOT NULL DEFAULT now()     |                                    |
| channel         | TEXT    |                            | Direct / eBay / Etsy / etc.        |
| notes           | TEXT    |                            |                                    |

---

### appraisals
Professional appraisals per item.

| Column      | Type    | Constraints                | Notes                   |
|-------------|---------|----------------------------|-------------------------|
| id          | INTEGER | PK AUTOINCREMENT           |                         |
| item_id     | INTEGER | NOT NULL REFERENCES items  |                         |
| appraiser   | TEXT    |                            |                         |
| appraised_at| TEXT    | NOT NULL DEFAULT now()     |                         |
| value_low   | REAL    |                            |                         |
| value_high  | REAL    |                            |                         |
| condition   | TEXT    |                            |                         |
| notes       | TEXT    |                            |                         |
| status      | TEXT    | NOT NULL DEFAULT 'pending' | pending / complete       |

---

### purchases
Acquisition records per item with full cost breakdown.

| Column             | Type    | Constraints                        | Notes                  |
|--------------------|---------|-------------------------------------|------------------------|
| id                 | INTEGER | PK AUTOINCREMENT                   |                        |
| item_id            | INTEGER | NOT NULL REFERENCES items ON DELETE CASCADE |          |
| vendor_name        | TEXT    | NOT NULL DEFAULT ''                |                        |
| vendor_contact     | TEXT    | NOT NULL DEFAULT ''                |                        |
| acquisition_date   | TEXT    | NOT NULL DEFAULT date('now')       |                        |
| purchase_price     | REAL    | NOT NULL DEFAULT 0                 |                        |
| buyers_premium     | REAL    | NOT NULL DEFAULT 0                 | Auction premium        |
| transport_cost     | REAL    | NOT NULL DEFAULT 0                 |                        |
| restoration_budget | REAL    | NOT NULL DEFAULT 0                 |                        |
| total_cost         | REAL    | NOT NULL DEFAULT 0                 | Sum of all costs       |
| purchase_channel   | TEXT    | NOT NULL DEFAULT ''                | estate / auction / etc.|
| payment_method     | TEXT    | NOT NULL DEFAULT ''                |                        |
| receipt_ref        | TEXT    | NOT NULL DEFAULT ''                |                        |
| notes              | TEXT    | NOT NULL DEFAULT ''                |                        |
| created_at         | TEXT    | NOT NULL DEFAULT now()             |                        |

---

### consignments
Consignor agreements and payout tracking.

| Column         | Type    | Constraints                        | Notes                  |
|----------------|---------|-------------------------------------|------------------------|
| id             | INTEGER | PK AUTOINCREMENT                   |                        |
| item_id        | INTEGER | REFERENCES items ON DELETE SET NULL|                        |
| consignor_name | TEXT    | NOT NULL                           |                        |
| consignor_email| TEXT    | NOT NULL DEFAULT ''                |                        |
| consignor_phone| TEXT    | NOT NULL DEFAULT ''                |                        |
| description    | TEXT    | NOT NULL DEFAULT ''                |                        |
| agreed_pct     | REAL    | NOT NULL DEFAULT 0                 | Commission %           |
| agreed_floor   | REAL    | NOT NULL DEFAULT 0                 | Floor price            |
| received_date  | TEXT    | NOT NULL DEFAULT date('now')       |                        |
| sold_date      | TEXT    |                                    |                        |
| sale_price     | REAL    |                                    |                        |
| payout_amount  | REAL    |                                    |                        |
| payout_date    | TEXT    |                                    |                        |
| status         | TEXT    | NOT NULL DEFAULT 'active'          | active / sold / paid   |
| notes          | TEXT    | NOT NULL DEFAULT ''                |                        |
| created_at     | TEXT    | NOT NULL DEFAULT now()             |                        |

---

### expenses
Business expenses by category.

| Column        | Type    | Constraints              | Notes                  |
|---------------|---------|--------------------------|------------------------|
| id            | INTEGER | PK AUTOINCREMENT         |                        |
| category      | TEXT    | NOT NULL                 |                        |
| description   | TEXT    | NOT NULL                 |                        |
| amount        | REAL    | NOT NULL                 |                        |
| expense_date  | TEXT    | NOT NULL DEFAULT now()   |                        |
| payment_method| TEXT    | NOT NULL DEFAULT ''      |                        |
| vendor        | TEXT    | NOT NULL DEFAULT ''      |                        |
| receipt_ref   | TEXT    | NOT NULL DEFAULT ''      |                        |
| notes         | TEXT    | NOT NULL DEFAULT ''      |                        |
| created_at    | TEXT    | NOT NULL DEFAULT now()   |                        |

---

### rentals
Booth and space rental agreements.

| Column         | Type    | Constraints              | Notes                     |
|----------------|---------|--------------------------|---------------------------|
| id             | INTEGER | PK AUTOINCREMENT         |                           |
| rental_type    | TEXT    | NOT NULL DEFAULT 'booth' |                           |
| location       | TEXT    | NOT NULL DEFAULT ''      |                           |
| vendor         | TEXT    | NOT NULL DEFAULT ''      |                           |
| vendor_user_id | INTEGER | REFERENCES users ON DELETE SET NULL | |
| monthly_rate   | REAL    | NOT NULL DEFAULT 0       |                           |
| discount_pct   | REAL    | NOT NULL DEFAULT 0       |                           |
| discount_label | TEXT    | NOT NULL DEFAULT ''      |                           |
| start_date     | TEXT    | NOT NULL DEFAULT now()   |                           |
| end_date       | TEXT    |                          | NULL = open-ended         |
| payment_method | TEXT    | NOT NULL DEFAULT ''      |                           |
| auto_renew     | INTEGER | NOT NULL DEFAULT 1       |                           |
| due_day        | INTEGER | NOT NULL DEFAULT 1       | Day of month payment due  |
| grace_days     | INTEGER | NOT NULL DEFAULT 5       |                           |
| late_fee_pct   | REAL    | NOT NULL DEFAULT 0       |                           |
| notes          | TEXT    | NOT NULL DEFAULT ''      |                           |
| created_at     | TEXT    | NOT NULL DEFAULT now()   |                           |

---

### rental_payments
Individual rental payment records.

| Column          | Type    | Constraints                         |
|-----------------|---------|-------------------------------------|
| id              | INTEGER | PK AUTOINCREMENT                    |
| rental_id       | INTEGER | NOT NULL REFERENCES rentals ON DELETE CASCADE |
| period          | TEXT    | NOT NULL                            |
| due_date        | TEXT    | NOT NULL DEFAULT now()              |
| base_amount     | REAL    | NOT NULL DEFAULT 0                  |
| discount_pct    | REAL    | NOT NULL DEFAULT 0                  |
| discount_amount | REAL    | NOT NULL DEFAULT 0                  |
| late_fee        | REAL    | NOT NULL DEFAULT 0                  |
| amount          | REAL    | NOT NULL                            |
| paid_date       | TEXT    |                                     |
| status          | TEXT    | NOT NULL DEFAULT 'pending'          |
| receipt_ref     | TEXT    | NOT NULL DEFAULT ''                 |
| notes           | TEXT    | NOT NULL DEFAULT ''                 |
| created_at      | TEXT    | NOT NULL DEFAULT now()              |

---

### booth_invoices
Invoices generated from rental payments.

| Column      | Type    | Constraints                          |
|-------------|---------|--------------------------------------|
| id          | INTEGER | PK AUTOINCREMENT                     |
| rental_id   | INTEGER | NOT NULL REFERENCES rentals ON DELETE CASCADE |
| payment_id  | INTEGER | REFERENCES rental_payments ON DELETE SET NULL |
| period      | TEXT    | NOT NULL                             |
| amount_due  | REAL    | NOT NULL DEFAULT 0                   |
| discount_amt| REAL    | NOT NULL DEFAULT 0                   |
| late_fee    | REAL    | NOT NULL DEFAULT 0                   |
| total_due   | REAL    | NOT NULL DEFAULT 0                   |
| status      | TEXT    | NOT NULL DEFAULT 'sent'              |
| sent_at     | TEXT    | NOT NULL DEFAULT now()               |
| paid_at     | TEXT    |                                      |
| notes       | TEXT    | NOT NULL DEFAULT ''                  |
| created_at  | TEXT    | NOT NULL DEFAULT now()               |

---

### advertising
Ad campaign tracking by platform.

| Column      | Type    | Constraints              |
|-------------|---------|--------------------------|
| id          | INTEGER | PK AUTOINCREMENT         |
| platform    | TEXT    | NOT NULL                 |
| campaign    | TEXT    | NOT NULL DEFAULT ''      |
| ad_type     | TEXT    | NOT NULL DEFAULT 'listing'|
| start_date  | TEXT    | NOT NULL DEFAULT now()   |
| end_date    | TEXT    |                          |
| budget      | REAL    | NOT NULL DEFAULT 0       |
| spent       | REAL    | NOT NULL DEFAULT 0       |
| impressions | INTEGER | NOT NULL DEFAULT 0       |
| clicks      | INTEGER | NOT NULL DEFAULT 0       |
| conversions | INTEGER | NOT NULL DEFAULT 0       |
| status      | TEXT    | NOT NULL DEFAULT 'active'|
| notes       | TEXT    | NOT NULL DEFAULT ''      |
| created_at  | TEXT    | NOT NULL DEFAULT now()   |

---

### cc_fees
Credit card processing fee records.

| Column         | Type    | Constraints              | Notes                  |
|----------------|---------|--------------------------|------------------------|
| id             | INTEGER | PK AUTOINCREMENT         |                        |
| sale_id        | INTEGER | REFERENCES sales ON DELETE SET NULL | |
| processor      | TEXT    | NOT NULL DEFAULT ''      |                        |
| fee_pct        | REAL    | NOT NULL DEFAULT 0       |                        |
| fee_flat       | REAL    | NOT NULL DEFAULT 0       |                        |
| fee_amount     | REAL    | NOT NULL DEFAULT 0       |                        |
| transaction_ref| TEXT    | NOT NULL DEFAULT ''      |                        |
| fee_date       | TEXT    | NOT NULL DEFAULT now()   |                        |
| notes          | TEXT    | NOT NULL DEFAULT ''      |                        |
| created_at     | TEXT    | NOT NULL DEFAULT now()   |                        |

---

### settlements
Per-dealer revenue settlements.

| Column       | Type    | Constraints              | Notes                  |
|--------------|---------|--------------------------|------------------------|
| id           | INTEGER | PK AUTOINCREMENT         |                        |
| owner_id     | INTEGER | NOT NULL REFERENCES users|                        |
| period_start | TEXT    | NOT NULL                 |                        |
| period_end   | TEXT    | NOT NULL                 |                        |
| total_sales  | REAL    | NOT NULL DEFAULT 0       |                        |
| total_fees   | REAL    | NOT NULL DEFAULT 0       |                        |
| net_due      | REAL    | NOT NULL DEFAULT 0       |                        |
| status       | TEXT    | NOT NULL DEFAULT 'pending'|                       |
| sent_at      | TEXT    |                          |                        |
| notes        | TEXT    | NOT NULL DEFAULT ''      |                        |
| created_at   | TEXT    | NOT NULL DEFAULT now()   |                        |

---

### buyer_inquiries
Buyer questions submitted through the public storefront.

| Column      | Type    | Constraints                         | Notes                  |
|-------------|---------|-------------------------------------|------------------------|
| id          | INTEGER | PK AUTOINCREMENT                    |                        |
| listing_id  | INTEGER | NOT NULL REFERENCES listings ON DELETE CASCADE | |
| item_id     | INTEGER | NOT NULL REFERENCES items           |                        |
| buyer_name  | TEXT    | NOT NULL                            |                        |
| buyer_email | TEXT    | NOT NULL                            |                        |
| buyer_phone | TEXT    | NOT NULL DEFAULT ''                 |                        |
| subject     | TEXT    | NOT NULL DEFAULT ''                 |                        |
| body        | TEXT    | NOT NULL                            |                        |
| status      | TEXT    | NOT NULL DEFAULT 'open'             | open / closed          |
| created_at  | TEXT    | NOT NULL DEFAULT now()              |                        |

---

### inquiry_replies
Dealer replies to buyer inquiries.

| Column      | Type    | Constraints                          |
|-------------|---------|--------------------------------------|
| id          | INTEGER | PK AUTOINCREMENT                     |
| inquiry_id  | INTEGER | NOT NULL REFERENCES buyer_inquiries ON DELETE CASCADE |
| author      | TEXT    | NOT NULL                             |
| author_role | TEXT    | NOT NULL DEFAULT 'dealer'            |
| body        | TEXT    | NOT NULL                             |
| created_at  | TEXT    | NOT NULL DEFAULT now()               |

---

### layaway_plans

Layaway plan records. Tracks deposit, payments, balance, and due date.

| Column          | Type    | Constraints                   | Notes                          |
|-----------------|---------|-------------------------------|--------------------------------|
| id              | INTEGER | PK AUTOINCREMENT              |                                |
| item_id         | INTEGER | NOT NULL REFERENCES items     |                                |
| customer_name   | TEXT    | NOT NULL DEFAULT ''           |                                |
| customer_email  | TEXT    | NOT NULL DEFAULT ''           |                                |
| customer_phone  | TEXT    | NOT NULL DEFAULT ''           |                                |
| sale_price      | REAL    | NOT NULL DEFAULT 0            | Agreed sale price              |
| deposit_amount  | REAL    | NOT NULL DEFAULT 0            | Initial deposit paid           |
| balance_due     | REAL    | NOT NULL DEFAULT 0            | Remaining balance              |
| total_paid      | REAL    | NOT NULL DEFAULT 0            | Sum of all payments            |
| duration_days   | INTEGER | NOT NULL DEFAULT 90           | Plan length in days            |
| due_date        | TEXT    | NOT NULL                      | Final payment due date         |
| status          | TEXT    | NOT NULL DEFAULT 'active'     | active / completed / cancelled |
| notes           | TEXT    | NOT NULL DEFAULT ''           |                                |
| created_at      | TEXT    | NOT NULL DEFAULT now()        |                                |
| completed_at    | TEXT    |                               | Set when fully paid            |
| cancelled_at    | TEXT    |                               | Set when cancelled             |

---

### layaway_payments

Individual payment records for a layaway plan.

| Column         | Type    | Constraints                              | Notes              |
|----------------|---------|------------------------------------------|--------------------|
| id             | INTEGER | PK AUTOINCREMENT                         |                    |
| plan_id        | INTEGER | NOT NULL REFERENCES layaway_plans ON DELETE CASCADE |       |
| amount         | REAL    | NOT NULL                                 |                    |
| payment_method | TEXT    | NOT NULL DEFAULT ''                      |                    |
| receipt_ref    | TEXT    | NOT NULL DEFAULT ''                      |                    |
| notes          | TEXT    | NOT NULL DEFAULT ''                      |                    |
| paid_at        | TEXT    | NOT NULL DEFAULT now()                   |                    |

---

## Direct inspection

```bash
sqlite3 data/antique.db ".tables"
sqlite3 data/antique.db ".schema sales"
sqlite3 data/antique.db "SELECT COUNT(*) FROM items WHERE status='inventory';"
```
