// pages/reports.js -- Reports & Analytics page (tax, aging, category trends, backup)
/* global Api, Pages, CurrencySymbol, TaxLabel, TaxEnabled */

Pages.renderReports = async function(el) {
    el.innerHTML = `
<div class="page-wrap">
  <div class="page-header">
    <h2 class="page-title">&#x1F4CA; Reports &amp; Analytics</h2>
  </div>
  <div class="tab-bar">
    <button class="tab-btn active" onclick="Pages.reportsTab('tax',this)">&#x1F4B0; Tax Report</button>
    <button class="tab-btn" onclick="Pages.reportsTab('aging',this)">&#x23F3; Inventory Aging</button>
    <button class="tab-btn" onclick="Pages.reportsTab('trends',this)">&#x1F4C8; Category Trends</button>
    <button class="tab-btn" onclick="Pages.reportsTab('buyers',this)">&#x1F465; Buyers</button>
    <button class="tab-btn" onclick="Pages.reportsTab('source-roi',this)">&#x1F3AF; Source ROI</button>
    <button class="tab-btn" onclick="Pages.reportsTab('backup',this)">&#x1F4BE; Backup &amp; Restore</button>
  </div>
  <div id="reports-content"></div>
</div>`;
    Pages.reportsTab('tax', el.querySelector('.tab-btn'));
};

Pages.reportsTab = async function(tab, btn) {
    document.querySelectorAll('.tab-btn').forEach(b => b.classList.remove('active'));
    if (btn) btn.classList.add('active');
    const c = document.getElementById('reports-content');
    if (!c) return;
    c.innerHTML = '<p style="color:var(--text2);padding:24px">Loading...</p>';
    try {
        if (tab === 'tax') await Pages.renderTaxReport(c);
        else if (tab === 'aging') await Pages.renderAgingReport(c);
        else if (tab === 'trends') await Pages.renderTrendReport(c);
        else if (tab === 'buyers') await Pages.renderBuyerReport(c);
        else if (tab === 'source-roi') await Pages.renderSourceRoi(c);
        else if (tab === 'backup') await Pages.renderBackupPanel(c);
    } catch (err) {
        c.innerHTML = '<p style="color:var(--red);padding:24px">Error loading report: ' + esc(String(err)) + '</p>';
        console.error('Reports tab error:', err);
    }
};

// ---------------------------------------------------------------------------
// TAX REPORT
// ---------------------------------------------------------------------------
Pages.renderTaxReport = async function(el) {
    const year = new Date().getFullYear();
    const r = await Api.get('/api/reports/tax?year=' + year);
    if (!r.ok) { el.innerHTML = '<p class="err">Failed to load tax report.</p>'; return; }
    const d = r.data;

    function usd(v) { return CurrencySymbol + parseFloat(v||0).toFixed(2); }

    let rows = '';
    (d.months||[]).forEach(m => {
        rows += `<tr>
          <td>${esc(m.month)}</td>
          <td class="num">${m.sales_count}</td>
          <td class="num">${usd(m.gross)}</td>
          <td class="num">${usd(m.taxable_gross)}</td>
          <td class="num">${m.exempt_count}</td>
          <td class="num"><strong>${usd(m.tax_collected)}</strong></td>
        </tr>`;
    });

    el.innerHTML = `
<div class="report-toolbar">
  <label>Year:
    <select id="tax-year" onchange="Pages.updateTaxYear()">
      ${[year, year-1, year-2].map(y => `<option${y===year?' selected':''}>${y}</option>`).join('')}
    </select>
  </label>
  <button class="btn" onclick="Api.openUrl('/api/reports/tax/pdf?year=${year}')">&#x1F5A8; Print / PDF</button>
</div>
<div class="kpi-row" style="margin:16px 0">
  <div class="kpi-card"><div class="kpi-val">${usd(d.total_tax_collected)}</div><div class="kpi-label">Tax collected (remit to state)</div></div>
  <div class="kpi-card"><div class="kpi-val">${usd(d.total_taxable_gross)}</div><div class="kpi-label">Taxable gross</div></div>
  <div class="kpi-card"><div class="kpi-val">${usd(d.total_gross)}</div><div class="kpi-label">Total gross</div></div>
</div>
<div class="table-wrap">
<table>
  <thead><tr><th>Month</th><th class="num">Sales</th><th class="num">Gross</th>
  <th class="num">Taxable Gross</th><th class="num">Exempt</th><th class="num">${esc(d.tax_label||'Tax')}</th></tr></thead>
  <tbody>${rows||'<tr><td colspan="6" style="color:var(--text2)">No sales in '+year+'</td></tr>'}</tbody>
</table>
</div>`;
};

Pages.updateTaxYear = async function() {
    const yr = document.getElementById('tax-year')?.value;
    const r = await Api.get('/api/reports/tax?year=' + yr);
    if (!r.ok) return;
    const d = r.data;
    const sym = (typeof CurrencySymbol !== 'undefined' ? CurrencySymbol : '$');
    function usd(v) { return sym + parseFloat(v||0).toFixed(2); }
    let rows = '';
    (d.months||[]).forEach(m => {
        rows += `<tr>
          <td>${esc(m.month)}</td><td class="num">${m.sales_count}</td>
          <td class="num">${usd(m.gross)}</td><td class="num">${usd(m.taxable_gross)}</td>
          <td class="num">${m.exempt_count}</td>
          <td class="num"><strong>${usd(m.tax_collected)}</strong></td></tr>`;
    });
    const kpis = document.querySelectorAll('.kpi-val');
    if (kpis[0]) kpis[0].textContent = usd(d.total_tax_collected);
    if (kpis[1]) kpis[1].textContent = usd(d.total_taxable_gross);
    if (kpis[2]) kpis[2].textContent = usd(d.total_gross);
    const tb = document.querySelector('#reports-content tbody');
    if (tb) tb.innerHTML = rows || '<tr><td colspan="6" style="color:var(--text2)">No sales in '+yr+'</td></tr>';
    const pdfBtn = document.querySelector('#reports-content .report-toolbar .btn');
    if (pdfBtn) pdfBtn.onclick = () => Api.openUrl('/api/reports/tax/pdf?year=' + yr);
};

// ---------------------------------------------------------------------------
// INVENTORY AGING
// ---------------------------------------------------------------------------
Pages.renderAgingReport = async function(el) {
    const days = 90;
    const r = await Api.get('/api/reports/aging?days=' + days);
    if (!r.ok) { el.innerHTML = '<p class="err">Failed to load aging report.</p>'; return; }
    const items = r.data || [];

    const sym = (typeof CurrencySymbol !== 'undefined' ? CurrencySymbol : '$');
    function badge(d) {
        if (d >= 180) return `<span class="badge badge-red">${d}d</span>`;
        if (d >= 90)  return `<span class="badge badge-amber">${d}d</span>`;
        return `<span class="badge badge-green">${d}d</span>`;
    }

    function usd(v) { return sym + parseFloat(v||0).toFixed(2); }

    let rows = items.map(i => `<tr>
      <td>${esc(i.title)}</td>
      <td>${esc(i.sku||'')}</td>
      <td>${esc(i.category||'')}</td>
      <td>${esc(i.condition||'')}</td>
      <td class="num">${usd(i.asking_price)}</td>
      <td class="num">${usd(i.cost_price)}</td>
      <td>${esc(i.created_at?.slice(0,10)||'')}</td>
      <td class="num">${badge(i.days_in_stock)}</td>
    </tr>`).join('');

    el.innerHTML = `
<div class="report-toolbar">
  <label>Flag items unsold for more than:
    <select id="aging-days" onchange="Pages.updateAgingDays()">
      ${[30,60,90,120,180,365].map(d => `<option${d===days?' selected':''}>${d}</option>`).join('')}
    </select> days
  </label>
  <span style="color:var(--text2);font-size:13px">${items.length} item${items.length!==1?'s':''} flagged</span>
</div>
<div class="table-wrap">
<table>
  <thead><tr><th>Title</th><th>SKU</th><th>Category</th><th>Condition</th>
  <th class="num">Asking</th><th class="num">Cost</th><th>Added</th><th class="num">Age</th></tr></thead>
  <tbody>${rows||'<tr><td colspan="8" style="color:var(--text2)">No items exceed the threshold</td></tr>'}</tbody>
</table>
</div>`;
};

Pages.updateAgingDays = async function() {
    const days = document.getElementById('aging-days')?.value || 90;
    const r = await Api.get('/api/reports/aging?days=' + days);
    if (!r.ok) return;
    const items = r.data || [];
    function badge(d) {
        if (d >= 180) return `<span class="badge badge-red">${d}d</span>`;
        if (d >= 90)  return `<span class="badge badge-amber">${d}d</span>`;
        return `<span class="badge badge-green">${d}d</span>`;
    }
    function usd(v) { return CurrencySymbol + parseFloat(v||0).toFixed(2); }
    const tb = document.querySelector('#reports-content tbody');
    if (tb) tb.innerHTML = items.map(i => `<tr>
      <td>${esc(i.title)}</td><td>${esc(i.sku||'')}</td><td>${esc(i.category||'')}</td>
      <td>${esc(i.condition||'')}</td><td class="num">${usd(i.asking_price)}</td>
      <td class="num">${usd(i.cost_price)}</td>
      <td>${esc(i.created_at?.slice(0,10)||'')}</td>
      <td class="num">${badge(i.days_in_stock)}</td></tr>`).join('') ||
      '<tr><td colspan="8" style="color:var(--text2)">No items exceed the threshold</td></tr>';
    const span = document.querySelector('#reports-content .report-toolbar span');
    if (span) span.textContent = items.length + ' item' + (items.length!==1?'s':'') + ' flagged';
};

// ---------------------------------------------------------------------------
// CATEGORY TRENDS
// ---------------------------------------------------------------------------
Pages.renderTrendReport = async function(el) {
    const r = await Api.get('/api/reports/category-trend?months=12');
    if (!r.ok) { el.innerHTML = '<p class="err">Failed to load trend data.</p>'; return; }
    const data = r.data || [];

    if (!data.length) {
        el.innerHTML = '<p style="padding:24px;color:var(--text2)">No sales data available for trend analysis.</p>';
        return;
    }

    // Group by category -> sum revenue
    const cats = {};
    data.forEach(d => {
        if (!cats[d.category]) cats[d.category] = 0;
        cats[d.category] += parseFloat(d.revenue||0);
    });
    const sorted = Object.entries(cats).sort((a,b) => b[1]-a[1]);
    const maxVal = sorted[0]?.[1] || 1;
    function usd(v) { return CurrencySymbol + parseFloat(v||0).toLocaleString('en-US',{minimumFractionDigits:0,maximumFractionDigits:0}); }

    // SVG bar chart
    const barH = 28, gap = 8, labelW = 180, barAreaW = 400, svgW = labelW + barAreaW + 80;
    const svgH = sorted.length * (barH + gap) + 40;
    const bars = sorted.map(([cat, rev], i) => {
        const y = i * (barH + gap) + 20;
        const w = Math.max(2, (rev / maxVal) * barAreaW);
        return `<g>
          <text x="${labelW-8}" y="${y+barH/2+5}" text-anchor="end" font-size="12" fill="var(--text2)">${esc(cat||'Uncategorized')}</text>
          <rect x="${labelW}" y="${y}" width="${w}" height="${barH}" rx="3" fill="#F57F17" opacity="0.85"/>
          <text x="${labelW+w+6}" y="${y+barH/2+5}" font-size="11" fill="var(--text)">${usd(rev)}</text>
        </g>`;
    }).join('');

    el.innerHTML = `
<h3 style="margin:16px 0 8px">Revenue by Category (last 12 months)</h3>
<svg viewBox="0 0 ${svgW} ${svgH}" style="width:100%;max-width:680px;display:block;margin:0 auto 24px">
  ${bars}
</svg>
<div class="table-wrap">
<table>
  <thead><tr><th>Category</th><th class="num">Revenue</th></tr></thead>
  <tbody>${sorted.map(([cat,rev]) =>
    `<tr><td>${esc(cat||'Uncategorized')}</td><td class="num"><strong>${usd(rev)}</strong></td></tr>`
  ).join('')}</tbody>
</table>
</div>`;
};

// ---------------------------------------------------------------------------
// BACKUP & RESTORE
// ---------------------------------------------------------------------------
Pages.renderBackupPanel = async function(el) {
    const r = await Api.get('/api/backup/list');
    if (!r.ok) {
        el.innerHTML = '<p style="padding:24px;color:var(--text2)">Backup directory not configured or not found. Set <code>app.backup_dir</code> in config.pson.</p>';
        return;
    }
    const files = r.data || [];

    function fmtSize(b) {
        if (b > 1024*1024) return (b/1024/1024).toFixed(1) + ' MB';
        if (b > 1024) return (b/1024).toFixed(0) + ' KB';
        return b + ' B';
    }

    let rows = files.map(f => `<tr>
      <td>${esc(f.filename)}</td>
      <td>${esc(f.modified)}</td>
      <td class="num">${fmtSize(f.size_bytes)}</td>
      <td style="font-family:monospace;font-size:10px;color:var(--text2)">${f.sha256.slice(0,16)}...</td>
      <td><button class="btn-ghost" onclick="Pages.restoreBackup('${esc(f.filename)}','${f.sha256.slice(0,8)}')">&#x21BA; Restore</button></td>
    </tr>`).join('');

    el.innerHTML = `
<div style="padding:16px 0">
  <p style="color:var(--text2);font-size:13px;margin-bottom:16px">
    Backups are written nightly to <code>backup_dir</code>. SHA-256 is computed on the file at list time for integrity verification.
  </p>
  ${files.length ? `
  <div class="table-wrap">
  <table>
    <thead><tr><th>Filename</th><th>Date</th><th class="num">Size</th><th>SHA-256 (first 16)</th><th></th></tr></thead>
    <tbody>${rows}</tbody>
  </table>
  </div>` : '<p style="color:var(--text2)">No backup files found in the configured backup directory.</p>'}
</div>`;
};

Pages.restoreBackup = async function(filename, hashPrefix) {
    if (!confirm(
        'RESTORE DATABASE FROM BACKUP?\n\n' +
        'File: ' + filename + '\n' +
        'SHA-256 prefix: ' + hashPrefix + '...\n\n' +
        'This will REPLACE the current database with the backup.\n' +
        'All data added since this backup was created will be LOST.\n\n' +
        'Are you absolutely sure?'
    )) return;

    const r = await Api.post('/api/backup/restore', { filename });
    if (r.ok) {
        alert('Restore complete. SHA-256 verified: ' + (r.data?.sha256?.slice(0,16)||'') +
              '...\n\nThe page will reload.');
        window.location.reload();
    } else {
        alert('Restore failed: ' + (r.data?.error || 'unknown error'));
    }
};


// ---------------------------------------------------------------------------
// BUYER ANALYTICS
// ---------------------------------------------------------------------------
Pages.renderBuyerReport = async function(el) {
    const r = await Api.get('/api/reports/buyers');
    if (!r.ok) { el.innerHTML = '<p class="err">Failed to load buyer data.</p>'; return; }
    const buyers = r.data || [];
    const sym = (typeof CurrencySymbol !== 'undefined' ? CurrencySymbol : '$');
    function usd(v) { return sym + parseFloat(v||0).toFixed(2); }

    const repeat = buyers.filter(b => b.purchase_count > 1);

    el.innerHTML = `
<div class="kpi-row" style="margin:16px 0">
  <div class="kpi-card"><div class="kpi-val">${buyers.length}</div><div class="kpi-label">Unique buyers</div></div>
  <div class="kpi-card"><div class="kpi-val">${repeat.length}</div><div class="kpi-label">Repeat buyers</div></div>
  <div class="kpi-card"><div class="kpi-val">${buyers.length ? usd(buyers[0].lifetime_value) : '$0'}</div><div class="kpi-label">Top buyer LTV</div></div>
</div>
<div class="table-wrap">
<table>
  <thead><tr>
    <th>Buyer</th><th>Email</th><th class="num">Purchases</th>
    <th class="num">Lifetime Value</th><th class="num">Avg Order</th>
    <th>First</th><th>Last</th>
  </tr></thead>
  <tbody>${buyers.map(b => `<tr>
    <td>${esc(b.buyer_name||'')}</td>
    <td>${esc(b.buyer_email||'')}</td>
    <td class="num">${b.purchase_count}</td>
    <td class="num"><strong>${usd(b.lifetime_value)}</strong></td>
    <td class="num">${usd(b.avg_order_value)}</td>
    <td>${esc(b.first_purchase||'')}</td>
    <td>${esc(b.last_purchase||'')}</td>
  </tr>`).join('') || '<tr><td colspan="7" style="color:var(--text2)">No buyer data yet</td></tr>'}
  </tbody>
</table>
</div>`;
};

// ---------------------------------------------------------------------------
// SOURCE ROI
// ---------------------------------------------------------------------------
Pages.renderSourceRoi = async function(el) {
    const r = await Api.get('/api/reports/source-roi');
    if (!r.ok) { el.innerHTML = '<p class="err">Failed to load source data.</p>'; return; }
    const rows = r.data || [];
    const sym = (typeof CurrencySymbol !== 'undefined' ? CurrencySymbol : '$');
    function usd(v) { return sym + parseFloat(v||0).toFixed(2); }

    el.innerHTML = `
<p style="color:var(--text2);font-size:13px;margin-bottom:16px">
  Revenue, ROI, and sell-through by acquisition source. Set the source field when adding inventory.
</p>
<div class="table-wrap">
<table>
  <thead><tr>
    <th>Source</th>
    <th class="num">Acquired</th><th class="num">Sold</th>
    <th class="num">Sell-through</th>
    <th class="num">Total Cost</th><th class="num">Revenue</th>
    <th class="num">Net</th><th class="num">ROI</th>
    <th class="num">Avg Days to Sell</th>
  </tr></thead>
  <tbody>${rows.map(s => {
    const roi = parseFloat(s.roi_pct||0);
    const roiColor = roi >= 50 ? 'var(--green)' : roi >= 0 ? 'var(--text)' : 'var(--red)';
    return `<tr>
      <td><strong>${esc(s.source)}</strong></td>
      <td class="num">${s.items_acquired}</td>
      <td class="num">${s.items_sold}</td>
      <td class="num">${parseFloat(s.sell_through_pct||0).toFixed(1)}%</td>
      <td class="num">${usd(s.total_cost)}</td>
      <td class="num">${usd(s.total_revenue)}</td>
      <td class="num">${usd(s.total_net)}</td>
      <td class="num" style="color:${roiColor}"><strong>${roi.toFixed(1)}%</strong></td>
      <td class="num">${s.avg_days_to_sell ? Math.round(s.avg_days_to_sell)+'d' : '--'}</td>
    </tr>`;
  }).join('') || '<tr><td colspan="9" style="color:var(--text2)">No data yet</td></tr>'}
  </tbody>
</table>
</div>`;
};

// Add S3 push button to backup panel
const _origBackupPanel = Pages.renderBackupPanel;
Pages.renderBackupPanel = async function(el) {
    await _origBackupPanel(el);
    // Append S3 push section
    const wrap = el.querySelector('.page-wrap') || el;
    const s3div = document.createElement('div');
    s3div.style.marginTop = '24px';
    s3div.innerHTML = `
<h3 style="font-size:14px;margin-bottom:8px">&#x2601; Push to Cloud (S3-compatible)</h3>
<p style="font-size:12px;color:var(--text2);margin-bottom:12px">
  Pushes the most recent local backup to your configured S3-compatible storage
  (AWS S3, MinIO, Backblaze B2, Cloudflare R2, Wasabi).
  Configure the <code>s3 {}</code> section in config.pson to enable.
</p>
<button class="btn" onclick="Pages.pushS3Backup()">&#x1F4E4; Push to S3</button>
<span id="s3-push-status" style="margin-left:12px;font-size:13px"></span>`;
    el.appendChild(s3div);
};

Pages.pushS3Backup = async function() {
    const status = document.getElementById('s3-push-status');
    if (status) { status.textContent = 'Pushing...'; status.style.color = 'var(--text2)'; }
    const r = await Api.post('/api/backup/push-s3', {});
    if (r.ok) {
        if (status) {
            status.textContent = r.data.note + ': ' + (r.data.file || '') +
                ' (' + Math.round((r.data.size_bytes||0)/1024) + ' KB)';
            status.style.color = 'var(--green)';
        }
    } else {
        if (status) {
            status.textContent = 'Error: ' + (r.data?.error || 'unknown');
            status.style.color = 'var(--red)';
        }
    }
};
