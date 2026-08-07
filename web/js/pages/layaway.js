// pages/layaway.js -- Layaway plan tracking
/* global Api, Pages, CurrencySymbol */

Pages.renderLayaway = async function(el) {
    const [plans, summary] = await Promise.all([
        Api.get('/api/layaway'),
        Api.get('/api/layaway/summary')
    ]);

    const sym = (typeof CurrencySymbol !== 'undefined') ? CurrencySymbol : '$';
    const sum = summary.ok ? summary.data : {};
    const active = sum.active || {count:0, balance_due:0};

    function usd(v) { return sym + parseFloat(v||0).toFixed(2); }
    function statusBadge(s) {
        const cls = s==='active'?'badge-amber':s==='completed'?'badge-green':'badge-red';
        return `<span class="badge ${cls}">${esc(s)}</span>`;
    }

    const rows = (plans.data||[]).map(p => `<tr>
      <td>#${p.id}</td>
      <td>${esc(p.item_title)}</td>
      <td>${esc(p.customer_name)}<br><small style="color:var(--text2)">${esc(p.customer_email)}</small></td>
      <td class="num">${usd(p.sale_price)}</td>
      <td class="num">${usd(p.total_paid)}</td>
      <td class="num" style="color:${p.balance_due>0?'var(--amber)':'var(--green)'}">
        <strong>${usd(p.balance_due)}</strong></td>
      <td>${esc(p.due_date)}</td>
      <td>${statusBadge(p.status)}</td>
      <td style="white-space:nowrap">
        ${p.status==='active' ? `<button class="btn-ghost" onclick="Pages.openLayawayPayment(${p.id})">&#x1F4B5; Payment</button>` : ''}
        <button class="btn-ghost" onclick="Pages.viewLayaway(${p.id})">&#x1F4CB;</button>
        ${p.status==='active' ? `<button class="btn-ghost" onclick="Pages.cancelLayaway(${p.id})">Cancel</button>` : ''}
      </td>
    </tr>`).join('');

    el.innerHTML = `
<div class="page-wrap">
  <div class="page-header">
    <h2 class="page-title">&#x1F4C5; Layaway Plans</h2>
    <button class="btn" onclick="Pages.openNewLayaway()">&#x2B; New Plan</button>
  </div>
  <div class="kpi-row" style="margin-bottom:16px">
    <div class="kpi-card"><div class="kpi-val">${active.count||0}</div><div class="kpi-label">Active plans</div></div>
    <div class="kpi-card"><div class="kpi-val">${usd(active.balance_due)}</div><div class="kpi-label">Total balance due</div></div>
    <div class="kpi-card"><div class="kpi-val">${sum.completed?.count||0}</div><div class="kpi-label">Completed</div></div>
  </div>
  <div class="table-wrap"><table>
    <thead><tr><th>#</th><th>Item</th><th>Customer</th><th class="num">Price</th>
    <th class="num">Paid</th><th class="num">Balance</th><th>Due date</th>
    <th>Status</th><th></th></tr></thead>
    <tbody>${rows||'<tr><td colspan="9" style="color:var(--text2)">No layaway plans yet</td></tr>'}</tbody>
  </table></div>
</div>`;
};

Pages.openNewLayaway = async function() {
    // Load inventory items for selection
    const r = await Api.get('/api/items?status=inventory&limit=200');
    const items = r.ok ? (r.data||[]) : [];
    const sym = (typeof CurrencySymbol !== 'undefined') ? CurrencySymbol : '$';

    const opts = items.map(i =>
        `<option value="${i.id}" data-price="${i.asking_price}">${esc(i.title)} -- ${sym}${parseFloat(i.asking_price||0).toFixed(2)}</option>`
    ).join('');

    document.getElementById('modal-title').textContent = 'New Layaway Plan';
    document.getElementById('modal-body').innerHTML = `
<div class="form-group"><label>Item *</label>
  <select id="ly-item" onchange="Pages.onLayawayItemChange()">
    <option value="">-- select item --</option>${opts}
  </select></div>
<div class="form-group"><label>Customer name *</label>
  <input type="text" id="ly-name" placeholder="Customer full name"></div>
<div class="form-group"><label>Customer email</label>
  <input type="email" id="ly-email"></div>
<div class="form-group"><label>Customer phone</label>
  <input type="tel" id="ly-phone"></div>
<div class="form-group"><label>Sale price (${sym}) *</label>
  <input type="number" id="ly-price" min="0" step="0.01" oninput="Pages.onLayawayPriceChange()"></div>
<div class="form-group"><label>Deposit (${sym}) *</label>
  <input type="number" id="ly-deposit" min="0" step="0.01"></div>
<div class="form-group"><label>Payment method</label>
  <select id="ly-pay">
    <option>Cash</option><option>Check</option><option>Card</option><option>Venmo</option>
  </select></div>
<div class="form-group"><label>Duration (days)</label>
  <input type="number" id="ly-days" value="90" min="7" max="180"></div>
<div class="form-group"><label>Notes</label>
  <textarea id="ly-notes" rows="2"></textarea></div>
<div style="text-align:right;margin-top:16px">
  <button class="btn" onclick="Pages.saveNewLayaway()">Create Plan</button>
</div>`;
    document.getElementById('modal-overlay').classList.remove('hidden');
};

Pages.onLayawayItemChange = function() {
    const sel = document.getElementById('ly-item');
    const opt = sel.options[sel.selectedIndex];
    const price = parseFloat(opt?.dataset?.price || 0);
    const priceEl = document.getElementById('ly-price');
    if (priceEl && price > 0) priceEl.value = price.toFixed(2);
    Pages.onLayawayPriceChange();
};

Pages.onLayawayPriceChange = function() {
    const price = parseFloat(document.getElementById('ly-price')?.value || 0);
    const deposit = document.getElementById('ly-deposit');
    if (deposit && price > 0) deposit.value = (price * 0.20).toFixed(2);
};

Pages.saveNewLayaway = async function() {
    const item_id = parseInt(document.getElementById('ly-item')?.value || '0');
    const customer_name = document.getElementById('ly-name')?.value?.trim() || '';
    const sale_price = parseFloat(document.getElementById('ly-price')?.value || '0');
    const deposit_amount = parseFloat(document.getElementById('ly-deposit')?.value || '0');

    if (!item_id || !customer_name || sale_price <= 0 || deposit_amount <= 0) {
        alert('Item, customer name, sale price, and deposit are required.'); return;
    }

    const r = await Api.post('/api/layaway', {
        item_id, customer_name,
        customer_email: document.getElementById('ly-email')?.value || '',
        customer_phone: document.getElementById('ly-phone')?.value || '',
        sale_price, deposit_amount,
        payment_method: document.getElementById('ly-pay')?.value || 'Cash',
        duration_days: parseInt(document.getElementById('ly-days')?.value || '90'),
        notes: document.getElementById('ly-notes')?.value || ''
    });

    if (r.ok) {
        document.getElementById('modal-overlay').classList.add('hidden');
        Pages.renderLayaway(document.getElementById('page-layaway'));
    } else {
        alert('Error: ' + (r.data?.error || 'unknown'));
    }
};

Pages.openLayawayPayment = function(id) {
    const sym = (typeof CurrencySymbol !== 'undefined') ? CurrencySymbol : '$';
    document.getElementById('modal-title').textContent = 'Record Payment';
    document.getElementById('modal-body').innerHTML = `
<p style="color:var(--text2);font-size:13px">Plan #${id}</p>
<div class="form-group"><label>Payment amount (${sym}) *</label>
  <input type="number" id="lyp-amount" min="0.01" step="0.01" autofocus></div>
<div class="form-group"><label>Payment method</label>
  <select id="lyp-pay">
    <option>Cash</option><option>Check</option><option>Card</option><option>Venmo</option>
  </select></div>
<div class="form-group"><label>Receipt ref</label>
  <input type="text" id="lyp-ref" placeholder="Optional receipt number"></div>
<div class="form-group"><label>Notes</label>
  <input type="text" id="lyp-notes"></div>
<div style="text-align:right;margin-top:16px">
  <button class="btn" onclick="Pages.saveLayawayPayment(${id})">Record Payment</button>
</div>`;
    document.getElementById('modal-overlay').classList.remove('hidden');
};

Pages.saveLayawayPayment = async function(id) {
    const amount = parseFloat(document.getElementById('lyp-amount')?.value || '0');
    if (amount <= 0) { alert('Amount required'); return; }
    const r = await Api.post(`/api/layaway/${id}/payment`, {
        amount,
        payment_method: document.getElementById('lyp-pay')?.value || 'Cash',
        receipt_ref: document.getElementById('lyp-ref')?.value || '',
        notes: document.getElementById('lyp-notes')?.value || ''
    });
    if (r.ok) {
        document.getElementById('modal-overlay').classList.add('hidden');
        const sym = (typeof CurrencySymbol !== 'undefined') ? CurrencySymbol : '$';
        const msg = r.data.status === 'completed'
            ? 'Plan COMPLETED -- fully paid!'
            : `Payment recorded. Balance due: ${sym}${parseFloat(r.data.balance_due).toFixed(2)}`;
        alert(msg);
        Pages.renderLayaway(document.getElementById('page-layaway'));
    } else {
        alert('Error: ' + (r.data?.error || 'unknown'));
    }
};

Pages.cancelLayaway = async function(id) {
    if (!confirm('Cancel layaway plan #' + id + '?\nA cancellation fee may apply.')) return;
    const r = await Api.post(`/api/layaway/${id}/cancel`, {});
    if (r.ok) {
        const sym = (typeof CurrencySymbol !== 'undefined') ? CurrencySymbol : '$';
        alert(`Plan cancelled.\nCancellation fee: ${sym}${parseFloat(r.data.cancel_fee).toFixed(2)}\nRefund due: ${sym}${parseFloat(r.data.refund_amount).toFixed(2)}`);
        Pages.renderLayaway(document.getElementById('page-layaway'));
    } else {
        alert('Error: ' + (r.data?.error || 'unknown'));
    }
};

Pages.viewLayaway = async function(id) {
    const [plan, payments] = await Promise.all([
        Api.get(`/api/layaway/${id}`),
        Api.get(`/api/layaway/${id}/payments`)
    ]);
    if (!plan.ok) { alert('Not found'); return; }
    const p = plan.data;
    const sym = (typeof CurrencySymbol !== 'undefined') ? CurrencySymbol : '$';
    function usd(v) { return sym + parseFloat(v||0).toFixed(2); }

    const payRows = (payments.data||[]).map(pay =>
        `<tr><td>${esc(pay.paid_at?.slice(0,10))}</td>
         <td class="num">${usd(pay.amount)}</td>
         <td>${esc(pay.payment_method)}</td>
         <td>${esc(pay.receipt_ref)}</td>
         <td>${esc(pay.notes)}</td></tr>`
    ).join('');

    document.getElementById('modal-title').textContent = `Layaway #${id}`;
    document.getElementById('modal-body').innerHTML = `
<p><strong>${esc(p.customer_name)}</strong> &nbsp; ${esc(p.customer_email)} &nbsp; ${esc(p.customer_phone)}</p>
<p>${esc(p.item_title)} &nbsp; | &nbsp; Sale price: ${usd(p.sale_price)}
   &nbsp; | &nbsp; Due: ${esc(p.due_date)} &nbsp; | &nbsp; Status: <strong>${esc(p.status)}</strong></p>
<div class="kpi-row" style="margin:12px 0">
  <div class="kpi-card"><div class="kpi-val">${usd(p.total_paid)}</div><div class="kpi-label">Total paid</div></div>
  <div class="kpi-card"><div class="kpi-val" style="color:var(--amber)">${usd(p.balance_due)}</div><div class="kpi-label">Balance due</div></div>
</div>
<table><thead><tr><th>Date</th><th class="num">Amount</th><th>Method</th><th>Ref</th><th>Notes</th></tr></thead>
<tbody>${payRows||'<tr><td colspan="5">No payments</td></tr>'}</tbody></table>`;
    document.getElementById('modal-overlay').classList.remove('hidden');
};
