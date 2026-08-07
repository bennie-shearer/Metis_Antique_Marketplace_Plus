# Metis Antique Marketplace Plus -- Configuration Reference

**Version 1.3.3**

All operational parameters are in `config.pson`. No hardcoded operational
values exist in source. Changes take effect on server restart unless noted.

---

## Table of Contents

1. [server](#server)
2. [auth](#auth)
3. [database](#database)
4. [app](#app)
5. [tax](#tax)
6. [email](#email)
7. [cc_fees](#cc_fees)
8. [settlements](#settlements)
9. [sku](#sku)
10. [booth_rent](#booth_rent)
11. [pos](#pos)
12. [sync](#sync)
13. [sync_hosts](#sync_hosts)
14. [compute](#compute)

---

## server

```pson
server {
    host       = "0.0.0.0"
    port       = 8480
    tls_port   = 8481
    cert_file  = "certs/server.crt"
    key_file   = "certs/server.key"
    web_root   = "web"
    log_dir    = "logs"
    log_max_mb = 10
}
```

| Key          | Default             | Description                                       |
|--------------|---------------------|---------------------------------------------------|
| `host`       | `0.0.0.0`           | Bind address. Use `127.0.0.1` for localhost-only. |
| `port`       | `8480`              | HTTP listener port.                               |
| `tls_port`   | `8481`              | HTTPS/TLS listener port. Set to 0 to disable.    |
| `cert_file`  | `certs/server.crt`  | TLS certificate (PEM). Exe-relative path.         |
| `key_file`   | `certs/server.key`  | TLS private key (PEM). Exe-relative path.         |
| `web_root`   | `web`               | Static file directory. Exe-relative path.         |
| `log_dir`    | `logs`              | Log output directory. Exe-relative path.          |
| `log_max_mb`            | `10`        | Log rotation size threshold in megabytes.                       |
| `thread_pool_workers`   | `0` (auto)  | Worker threads for HTTP+TLS. 0 = hw_concurrency*2, min 4.      |
| `thread_pool_queue`     | `512`       | Max queued connections before accept blocks.                    |

---

## auth

```pson
auth {
    enabled                  = true
    session_hours            = 8
    bcrypt_cost              = 12
    rate_limit_max_attempts  = 5
    rate_limit_window_sec    = 60

    admin_user    = "admin"
    admin_pass    = "Antique#2026"

    dealer_user   = "dealer"
    dealer_pass   = "Dealer#2026"

    viewer_user   = "viewer"
    viewer_pass   = "Viewer#2026"
}
```

| Key                        | Default        | Description                                           |
|----------------------------|----------------|-------------------------------------------------------|
| `enabled`                  | `true`         | Enable authentication. Always set true in production. |
| `session_hours`            | `8`            | Session lifetime before automatic expiry.             |
| `bcrypt_cost`              | `12`           | bcrypt work factor. Higher = slower but more secure.  |
| `rate_limit_max_attempts`  | `5`            | Failed login attempts before temporary lockout.       |
| `rate_limit_window_sec`    | `60`           | Window in seconds for rate limit counting.            |
| `admin_user` / `admin_pass`| `admin` / ...  | Default admin credentials. Change before deployment.  |
| `dealer_user` / `dealer_pass` | `dealer` / ... | Default dealer credentials.                        |
| `viewer_user` / `viewer_pass` | `viewer` / ... | Default viewer credentials.                        |

**Security note:** Change all default passwords immediately after first login.
Navigate to Users (admin) and use Change Password for your own account.

---

## database

```pson
database {
    path = "data/antique.db"
}
```

| Key    | Default          | Description                                          |
|--------|------------------|------------------------------------------------------|
| `path` | `data/antique.db`| SQLite database path. Exe-relative. Auto-created.   |

---

## app

```pson
app {
    version           = "1.3.3"
    name              = "Metis Antique Marketplace Plus"
    currency          = "USD"
    currency_symbol   = "$"
    currency_code     = "USD"
    currency_locale   = "en-US"
    items_per_page    = 20
    photos_dir        = "photos"
    backup_dir        = "backups"
    backup_keep       = 7
    backup_hour       = 2
}
```

| Key               | Default                          | Description                                         |
|-------------------|----------------------------------|-----------------------------------------------------|
| `name`            | `Metis Antique Marketplace Plus` | Application name shown in UI title, login screen, and dashboard banner. |
| `prefix`          | *(first word of name)*           | Short label on the top line of the logo beside the version. If blank, defaults to the first word of `name` uppercased. The full `name` always appears on the bottom line. Example: `name = "Open Road Antique Marketplace"` with `prefix = "Open Road"` shows "OPEN ROAD" on top and the full name below. |
| `version`         | `1.3.3`                         | Version string returned by `/api/config` and shown in the dashboard. |
| `currency`        | `USD`                            | ISO 4217 currency code.                             |
| `currency_symbol` | `$`                              | Currency symbol for display.                        |
| `currency_code`   | `USD`                            | BCP 47 currency code for `Intl.NumberFormat`.       |
| `currency_locale` | `en-US`                          | BCP 47 locale for number formatting.                |
| `items_per_page`  | `20`                             | Default page size for inventory lists.              |
| `photos_dir`      | `photos`                         | Photo upload directory. Exe-relative.               |
| `backup_dir`      | `backups`                        | Backup output directory. Exe-relative.              |
| `backup_keep`     | `7`                              | Number of daily backups to retain.                  |
| `backup_hour`     | `2`                              | Hour (0-23) to run the nightly backup.              |

**Currency examples:**

| Region              | currency | currency_symbol | currency_code | currency_locale |
|---------------------|----------|-----------------|---------------|-----------------|
| US Dollar           | USD      | $               | USD           | en-US           |
| Euro (Germany)      | EUR      | EUR             | EUR           | de-DE           |
| British Pound       | GBP      | GBP             | GBP           | en-GB           |
| Canadian Dollar     | CAD      | $               | CAD           | en-CA           |
| Japanese Yen        | JPY      | JPY             | JPY           | ja-JP           |

---

## tax

Sales tax collection. Tax is calculated on the gross `sale_price` at the time
of the sale and stored immutably. Changing the rate applies only to future
sales — historical sales retain their recorded rate.

Default is Texas (6.25% state + up to 2.00% local = 8.25% combined). To
switch to another state, update `rate`, `label`, and `nexus_state` in
`config.pson` and restart — no rebuild needed.

```pson
tax {
    enabled       = true
    rate          = 0.0825              # 8.25% = TX 6.25% state + 2.00% local
    label         = "Sales Tax (8.25%)"
    nexus_state   = "TX"
    resale_exempt = true
}
```

| Key             | Default               | Description                                                   |
|-----------------|-----------------------|---------------------------------------------------------------|
| `enabled`       | `false`               | Set `true` to collect and display tax on sales, invoices, receipts. |
| `rate`          | `0.0825`              | Combined state + local rate as a decimal. 0.0825 = 8.25%.    |
| `label`         | `"Sales Tax (8.25%)"` | Label shown on invoices, receipts, and the tax report.        |
| `nexus_state`   | `"TX"`                | Two-letter state code where you have sales tax nexus. Informational. |
| `resale_exempt` | `true`                | Enable the "Tax exempt (resale certificate)" checkbox in the Record Sale modal. |

**US State base rates** (add your local/county rate to get your combined rate):

| State | Code | Base Rate | Notes |
|-------|------|-----------|-------|
| Alabama | AL | 4.00% | Local rates up to 7.00% |
| Alaska | AK | 0.00% | No state sales tax; local rates may apply |
| Arizona | AZ | 5.60% | |
| Arkansas | AR | 6.50% | |
| California | CA | 7.25% | Highest state base rate |
| Colorado | CO | 2.90% | Lowest state rate; high local rates common |
| Connecticut | CT | 6.35% | No local sales tax |
| Delaware | DE | 0.00% | No sales tax |
| Florida | FL | 6.00% | |
| Georgia | GA | 4.00% | |
| Hawaii | HI | 4.00% | General Excise Tax, not traditional sales tax |
| Idaho | ID | 6.00% | |
| Illinois | IL | 6.25% | |
| Indiana | IN | 7.00% | No local sales tax |
| Iowa | IA | 6.00% | |
| Kansas | KS | 6.50% | |
| Kentucky | KY | 6.00% | No local sales tax |
| Louisiana | LA | 4.45% | High local rates common |
| Maine | ME | 5.50% | No local sales tax |
| Maryland | MD | 6.00% | No local sales tax |
| Massachusetts | MA | 6.25% | No local sales tax |
| Michigan | MI | 6.00% | No local sales tax |
| Minnesota | MN | 6.875% | |
| Mississippi | MS | 7.00% | |
| Missouri | MO | 4.225% | |
| Montana | MT | 0.00% | No sales tax |
| Nebraska | NE | 5.50% | |
| Nevada | NV | 6.85% | |
| New Hampshire | NH | 0.00% | No sales tax |
| New Jersey | NJ | 6.625% | No local sales tax |
| New Mexico | NM | 5.00% | Gross Receipts Tax |
| New York | NY | 4.00% | High local rates (NYC = 8.875% combined) |
| North Carolina | NC | 4.75% | |
| North Dakota | ND | 5.00% | |
| Ohio | OH | 5.75% | |
| Oklahoma | OK | 4.50% | |
| Oregon | OR | 0.00% | No sales tax |
| Pennsylvania | PA | 6.00% | |
| Rhode Island | RI | 7.00% | No local sales tax |
| South Carolina | SC | 6.00% | |
| South Dakota | SD | 4.50% | |
| Tennessee | TN | 7.00% | |
| **Texas** | **TX** | **6.25%** | **Default. Local max 2.00%; combined max 8.25%** |
| Utah | UT | 4.85% | |
| Vermont | VT | 6.00% | |
| Virginia | VA | 5.30% | |
| Washington | WA | 6.50% | |
| West Virginia | WV | 6.00% | |
| Wisconsin | WI | 5.00% | |
| Wyoming | WY | 4.00% | |
| Washington DC | DC | 6.00% | No local sales tax |

**No sales tax states:** Alaska, Delaware, Montana, New Hampshire, Oregon.
Set `tax.enabled = false` if you operate in one of these states.

**To change your state:** update three keys in `config.pson` and restart:
```pson
# Example: Florida, 7% combined (6% state + 1% county)
rate          = 0.07
label         = "Sales Tax (7.0%)"
nexus_state   = "FL"
```

**To disable tax collection:** set `tax.enabled = false` and restart.

**Tax exempt sales:** check "Tax exempt (resale certificate)" in the Record
Sale modal. No tax is calculated or stored for that sale.

**Where tax appears:**
- Record Sale modal: live calculation updates as sale price is typed
- HTML invoice (GET /api/sales/:id/invoice): tax line between Shipping and Net proceeds
- Sales PDF export (GET /api/sales/export/pdf): Tax column in table and totals
- P&L report and PDF: "Tax collected (remit to state)" line when nonzero
- POS receipt: tax line printed between Shipping and NET PROCEEDS
- Reports → Tax Report tab: monthly breakdown for state Comptroller filing

**Compliance notes:**
- Antiques are taxable tangible personal property in most US states
- Remittance frequency (monthly/quarterly/annually) varies by state and revenue
- Buyers with a valid Resale Certificate are typically exempt — use the exempt checkbox
- Always verify your combined rate with your state and local taxing authority
- This software stores and reports tax collected; consult a tax professional for filing

---

## audit

Audit trail signing. When `signing_key` is set, every field change written to
`item_history` receives an HMAC-SHA256 signature. Use `GET /api/audit/verify`
to check integrity. Entries created before the key was set are marked unsigned.

```pson
audit {
    signing_key = ""   # leave empty to disable signing
                       # generate: openssl rand -hex 32
}
```

| Key           | Default | Description |
|---------------|---------|-------------|
| `signing_key` | `""`    | 32+ character random key. Do NOT change after going live -- existing signatures will not verify. |

**To enable:** generate a key (`openssl rand -hex 32`), set it in config.pson, restart. All future item edits will be signed. Existing entries remain unsigned but are flagged as such in the verify report.

---

## layaway

Layaway plan configuration. These values are applied at plan creation time;
changing them does not affect existing plans.

```pson
layaway {
    min_deposit_pct      = 20    # minimum deposit as % of sale price
    max_duration_days    = 180   # maximum plan length in days
    late_fee_pct         = 0     # late fee % (0 = disabled)
    cancellation_fee_pct = 10    # % of total_paid charged on cancellation
}
```

| Key                    | Default | Description |
|------------------------|---------|-------------|
| `min_deposit_pct`      | `20`    | Minimum deposit as a percentage of the sale price. |
| `max_duration_days`    | `180`   | Maximum plan duration. Plans longer than this are capped. |
| `late_fee_pct`         | `0`     | Percentage late fee applied to overdue plans (0 = disabled). |
| `cancellation_fee_pct` | `10`    | Percentage of total paid kept as a cancellation fee. |

---

## s3

S3-compatible cloud backup. Works with AWS S3, Backblaze B2, MinIO,
Cloudflare R2, and Wasabi. Set `enabled = true` and fill in credentials
to push nightly backups to cloud storage. Uses AWS Signature V4 -- zero
external dependencies.

```pson
s3 {
    enabled     = false
    endpoint    = ""           # e.g. https://s3.us-east-1.amazonaws.com
                               #      https://s3.us-west-001.backblazeb2.com
                               #      http://localhost:9000 (MinIO)
    bucket      = ""
    region      = "us-east-1"  # "us-east-1" works for MinIO and B2
    access_key  = ""           # AWS Access Key ID / MinIO user / B2 keyID
    secret_key  = ""           # AWS Secret Key / MinIO password / B2 applicationKey
    prefix      = "metis-backups/"
    push_hour   = 3            # hour (0-23) to push; runs after local backup
}
```

| Key          | Default            | Description |
|--------------|--------------------|-------------|
| `enabled`    | `false`            | Set `true` to enable cloud push. |
| `endpoint`   | `""`               | Full URL of the S3-compatible endpoint including protocol. |
| `bucket`     | `""`               | Bucket name. Must exist before enabling. |
| `region`     | `"us-east-1"`      | AWS region string. Use `"us-east-1"` for MinIO and Backblaze B2. |
| `access_key` | `""`               | AWS Access Key ID, MinIO username, or Backblaze keyID. |
| `secret_key` | `""`               | AWS Secret Access Key, MinIO password, or Backblaze applicationKey. |
| `prefix`     | `"metis-backups/"` | Key prefix (folder) inside the bucket. |
| `push_hour`  | `3`                | Hour (0-23 UTC) to push. Runs after the local backup at `app.backup_hour`. |

Manual push: `POST /api/backup/push-s3` (admin only, requires `enabled = true`).

---

## email

```pson
email {
    enabled      = false
    smtp_host    = "smtp.gmail.com"
    smtp_port    = 587
    smtp_user    = ""
    smtp_pass    = ""
    from_address = ""
    from_name    = "Metis Antique Marketplace"
}
```

| Key            | Default                        | Description                                       |
|----------------|--------------------------------|---------------------------------------------------|
| `enabled`      | `false`                        | Set `true` to enable SMTP email (sale receipts).  |
| `smtp_host`    | `smtp.gmail.com`               | SMTP server hostname.                             |
| `smtp_port`    | `587`                          | SMTP port. 587 = STARTTLS. 465 = implicit TLS.   |
| `smtp_user`    | (empty)                        | SMTP authentication username.                     |
| `smtp_pass`    | (empty)                        | SMTP authentication password / app password.      |
| `from_address` | (empty)                        | Sender email address.                             |
| `from_name`    | `Metis Antique Marketplace`    | Sender display name.                              |

---

## cc_fees

Credit card fee defaults used by `GET /api/cc-fees/calculate`. Add custom
processors by following the `<name>_pct` / `<name>_flat` pattern.

```pson
cc_fees {
    stripe_pct   = 2.9
    stripe_flat  = 0.30
    square_pct   = 2.6
    square_flat  = 0.10
    paypal_pct   = 3.49
    paypal_flat  = 0.49
    venmo_pct    = 1.9
    venmo_flat   = 0.10
    cash_pct     = 0.0
    cash_flat    = 0.0
    check_pct    = 0.0
    check_flat   = 0.0
}
```

---

## settlements

```pson
settlements {
    enabled    = false
    grace_days = 7
    check_hour = 3
}
```

| Key          | Default | Description                                              |
|--------------|---------|----------------------------------------------------------|
| `enabled`    | `false` | Enable nightly settlement generation for dealers.        |
| `grace_days` | `7`     | Days after sale before a settlement is generated.        |
| `check_hour` | `3`     | Hour (0-23) for the nightly settlement check thread.    |

---

## sku

```pson
sku {
    prefix = "AMP"
}
```

| Key      | Default | Description                                                       |
|----------|---------|-------------------------------------------------------------------|
| `prefix` | `AMP`   | Prefix for auto-generated SKUs: `PREFIX-YYYY-NNNNN` (AMP-2026-00042). |

---

## booth_rent

```pson
booth_rent {
    collection_enabled      = false
    collection_hour         = 8
    invoice_day             = 1
    due_day                 = 5
    grace_days              = 5
    early_pay_discount_pct  = 5.0
    early_pay_before_day    = 3
    loyalty_discount_pct    = 10.0
    loyalty_months          = 12
    multi_booth_discount_pct = 7.5
    multi_booth_count       = 3
    late_fee_pct            = 5.0
    send_invoice_email      = false
    send_reminder_email     = false
    send_overdue_email      = false
}
```

| Key                       | Default | Description                                                |
|---------------------------|---------|------------------------------------------------------------|
| `collection_enabled`      | `false` | Enable automated monthly rent invoice generation.          |
| `collection_hour`         | `8`     | Hour to run daily collection check.                        |
| `invoice_day`             | `1`     | Day of month to generate rent invoices.                    |
| `due_day`                 | `5`     | Day of month rent is due.                                  |
| `grace_days`              | `5`     | Days after due before late fee applies.                    |
| `early_pay_discount_pct`  | `5.0`   | Percentage discount for early payment.                     |
| `early_pay_before_day`    | `3`     | Payment before this day of month qualifies for discount.   |
| `loyalty_discount_pct`    | `10.0`  | Discount after consecutive loyalty_months payments.        |
| `loyalty_months`          | `12`    | Months of consecutive payment to earn loyalty discount.    |
| `multi_booth_discount_pct`| `7.5`   | Discount for vendors with multiple booths.                 |
| `multi_booth_count`       | `3`     | Minimum booths to qualify for multi-booth discount.        |
| `late_fee_pct`            | `5.0`   | Late fee as percentage of monthly rent rate.               |
| `send_invoice_email`      | `false` | Email invoice to dealer on generation.                     |
| `send_reminder_email`     | `false` | Email reminder 2 days before due date.                     |
| `send_overdue_email`      | `false` | Email overdue notice after grace period.                   |

---

## pos

```pson
pos {
    enabled              = false
    receipt_printer_ip   = "192.168.1.100"
    receipt_printer_port = 9100
    receipt_printer_type = "network"
    cash_drawer_enabled  = false
    receipt_header       = "Metis Antique Marketplace"
    receipt_footer       = "Thank you for your purchase!"
    receipt_show_logo    = false
    barcode_scanner_enabled = true
}
```

| Key                      | Default                    | Description                                         |
|--------------------------|----------------------------|-----------------------------------------------------|
| `enabled`                | `false`                    | Enable POS hardware integration.                    |
| `receipt_printer_ip`     | `192.168.1.100`            | ESC/POS network receipt printer IP address.         |
| `receipt_printer_port`   | `9100`                     | ESC/POS standard TCP port.                          |
| `receipt_printer_type`   | `network`                  | `network` / `usb_serial` / `none`                  |
| `cash_drawer_enabled`    | `false`                    | Trigger cash drawer via printer pulse on sale.      |
| `receipt_header`         | `Metis Antique Marketplace`| Text printed at top of receipt.                     |
| `receipt_footer`         | `Thank you...`             | Text printed at bottom of receipt.                  |
| `receipt_show_logo`      | `false`                    | Print logo bitmap on receipt.                       |
| `barcode_scanner_enabled`| `true`                     | Enable HID keyboard-wedge barcode scanner support.  |

---

## sync

eBay, Etsy, Chairish, and 1stDibs API sync. Each channel is independently
configurable. Changes take effect on restart.

```pson
sync {
    ebay {
        enabled            = false
        client_id          = ""
        client_secret      = ""
        refresh_token      = ""
        sandbox            = true
        sync_interval_min  = 30
        auto_mark_sold     = true
    }
    etsy {
        enabled            = false
        api_key            = ""
        api_secret         = ""
        access_token       = ""
        shop_id            = ""
        sync_interval_min  = 30
        auto_mark_sold     = true
    }
    chairish {
        enabled            = false
        api_key            = ""
        sync_interval_min  = 60
        auto_mark_sold     = true
    }
    onedibs {
        enabled            = false
        api_key            = ""
        dealer_id          = ""
        sync_interval_min  = 60
        auto_mark_sold     = false
    }
}
```

---

## sync_hosts

Override API endpoint URLs for sandbox or custom domains.

```pson
sync_hosts {
    ebay_sandbox    = "api.sandbox.ebay.com"
    ebay_production = "api.ebay.com"
    etsy            = "openapi.etsy.com"
    onedibs         = "api.1stdibs.com"
    chairish        = "api.chairish.com"
}
```

---

## compute

Future compute infrastructure. All settings are currently inactive (`enabled = false`).
GPU acceleration, Kubernetes orchestration, and container management will be
implemented as native C++20 for Windows, Linux, and macOS -- no Docker, no
external tools required.

```pson
compute {
    gpu_enabled          = false
    gpu_backend          = "opencl"
    gpu_device_index     = 0
    kubernetes_enabled   = false
    kubernetes_api_host  = "localhost"
    kubernetes_api_port  = 6443
    kubernetes_namespace = "metis"
    containers_enabled   = false
    container_runtime    = "none"
}
```

| Key                    | Default     | Description                                              |
|------------------------|-------------|----------------------------------------------------------|
| `gpu_enabled`          | `false`     | Enable GPU-accelerated image processing / analytics.     |
| `gpu_backend`          | `opencl`    | GPU API: `opencl` (cross-platform) or `cuda` (NVIDIA).  |
| `gpu_device_index`     | `0`         | GPU device index (0 = first available).                  |
| `kubernetes_enabled`   | `false`     | Enable native C++20 Kubernetes-style orchestration.      |
| `kubernetes_api_host`  | `localhost` | Kubernetes API server hostname.                          |
| `kubernetes_api_port`  | `6443`      | Kubernetes API server port.                              |
| `kubernetes_namespace` | `metis`     | Kubernetes namespace for Metis workloads.                |
| `containers_enabled`   | `false`     | Enable native OCI container management.                  |
| `container_runtime`    | `none`      | Container runtime: `none` / `oci` / `custom`.           |
