// pages/settings.js -- Admin Settings page
/* global Api, Pages */

// All 50 states + DC with base rates
const US_TAX_STATES = [
    {code:'AL',name:'Alabama',base:0.04},
    {code:'AK',name:'Alaska',base:0.00},
    {code:'AZ',name:'Arizona',base:0.056},
    {code:'AR',name:'Arkansas',base:0.065},
    {code:'CA',name:'California',base:0.0725},
    {code:'CO',name:'Colorado',base:0.029},
    {code:'CT',name:'Connecticut',base:0.0635},
    {code:'DE',name:'Delaware',base:0.00},
    {code:'FL',name:'Florida',base:0.06},
    {code:'GA',name:'Georgia',base:0.04},
    {code:'HI',name:'Hawaii',base:0.04},
    {code:'ID',name:'Idaho',base:0.06},
    {code:'IL',name:'Illinois',base:0.0625},
    {code:'IN',name:'Indiana',base:0.07},
    {code:'IA',name:'Iowa',base:0.06},
    {code:'KS',name:'Kansas',base:0.065},
    {code:'KY',name:'Kentucky',base:0.06},
    {code:'LA',name:'Louisiana',base:0.0445},
    {code:'ME',name:'Maine',base:0.055},
    {code:'MD',name:'Maryland',base:0.06},
    {code:'MA',name:'Massachusetts',base:0.0625},
    {code:'MI',name:'Michigan',base:0.06},
    {code:'MN',name:'Minnesota',base:0.06875},
    {code:'MS',name:'Mississippi',base:0.07},
    {code:'MO',name:'Missouri',base:0.04225},
    {code:'MT',name:'Montana',base:0.00},
    {code:'NE',name:'Nebraska',base:0.055},
    {code:'NV',name:'Nevada',base:0.0685},
    {code:'NH',name:'New Hampshire',base:0.00},
    {code:'NJ',name:'New Jersey',base:0.06625},
    {code:'NM',name:'New Mexico',base:0.05},
    {code:'NY',name:'New York',base:0.04},
    {code:'NC',name:'North Carolina',base:0.0475},
    {code:'ND',name:'North Dakota',base:0.05},
    {code:'OH',name:'Ohio',base:0.0575},
    {code:'OK',name:'Oklahoma',base:0.045},
    {code:'OR',name:'Oregon',base:0.00},
    {code:'PA',name:'Pennsylvania',base:0.06},
    {code:'RI',name:'Rhode Island',base:0.07},
    {code:'SC',name:'South Carolina',base:0.06},
    {code:'SD',name:'South Dakota',base:0.045},
    {code:'TN',name:'Tennessee',base:0.07},
    {code:'TX',name:'Texas',base:0.0625},
    {code:'UT',name:'Utah',base:0.0485},
    {code:'VT',name:'Vermont',base:0.06},
    {code:'VA',name:'Virginia',base:0.053},
    {code:'WA',name:'Washington',base:0.065},
    {code:'WV',name:'West Virginia',base:0.06},
    {code:'WI',name:'Wisconsin',base:0.05},
    {code:'WY',name:'Wyoming',base:0.04},
    {code:'DC',name:'Washington DC',base:0.06},
];

const NO_TAX_STATES = new Set(['AK','DE','MT','NH','OR']);

Pages.renderSettings = async function(el) {
    const r = await Api.get('/api/config');
    if (!r.ok) { el.innerHTML = '<p class="err">Failed to load config.</p>'; return; }
    const cfg = r.data;

    const curState = cfg.tax_nexus_state || 'TX';
    const curRate  = parseFloat(cfg.tax_rate || 0.0825);
    const curLabel = cfg.tax_label || 'Sales Tax (8.25%)';
    const enabled  = cfg.tax_enabled !== false;

    const stateOpts = US_TAX_STATES.map(s =>
        `<option value="${s.code}" data-base="${s.base}"${s.code===curState?' selected':''}>
            ${s.code} -- ${s.name} (base ${(s.base*100).toFixed(3).replace(/\.?0+$/,'%')})
         </option>`
    ).join('');

    el.innerHTML = `
<div class="page-wrap">
  <div class="page-header">
    <h2 class="page-title">&#x2699;&#xFE0F; Settings</h2>
  </div>

  <div class="settings-card">
    <h3 class="settings-section-title">&#x1F4B0; Sales Tax</h3>
    <p class="settings-hint">Changes take effect immediately and are saved to config.pson. No restart required.</p>

    <div class="settings-row">
      <label class="settings-label">Tax collection</label>
      <div class="settings-control">
        <label class="toggle-label">
          <input type="checkbox" id="tax-enabled" ${enabled?'checked':''}>
          <span>Enable tax collection</span>
        </label>
        <p class="settings-hint" id="no-tax-hint" style="display:${NO_TAX_STATES.has(curState)?'block':'none'}">
          &#x26A0; The selected state has no state sales tax. Set a combined rate of 0% or disable tax collection.
        </p>
      </div>
    </div>

    <div class="settings-row">
      <label class="settings-label" for="tax-state">Nexus state</label>
      <div class="settings-control">
        <select id="tax-state" class="settings-select" onchange="Pages.onTaxStateChange()">
          ${stateOpts}
        </select>
        <p class="settings-hint">Your state of physical presence (nexus). Selecting a state pre-fills the base rate -- add your local rate.</p>
      </div>
    </div>

    <div class="settings-row">
      <label class="settings-label" for="tax-local">Local rate (%)</label>
      <div class="settings-control settings-rate-row">
        <span class="rate-part">
          <label>State base</label>
          <input type="number" id="tax-base" class="settings-input-sm" step="0.001" min="0" max="25" readonly
            value="${(curRate*100).toFixed(3)}">
          <span>%</span>
        </span>
        <span class="rate-plus">+</span>
        <span class="rate-part">
          <label>Local add-on</label>
          <input type="number" id="tax-local" class="settings-input-sm" step="0.001" min="0" max="10"
            value="0.000" oninput="Pages.onRateChange()">
          <span>%</span>
        </span>
        <span class="rate-plus">=</span>
        <span class="rate-part">
          <label>Combined rate</label>
          <input type="number" id="tax-combined" class="settings-input-sm" step="0.001" min="0" max="25"
            value="${(curRate*100).toFixed(3)}" oninput="Pages.onCombinedChange()">
          <span>%</span>
        </span>
      </div>
      <p class="settings-hint" style="margin-top:6px">You can edit the combined rate directly or use base + local add-on.</p>
    </div>

    <div class="settings-row">
      <label class="settings-label" for="tax-label">Tax label</label>
      <div class="settings-control">
        <input type="text" id="tax-label" class="settings-input" value="${esc(curLabel)}"
          placeholder="e.g. Sales Tax (8.25%)">
        <p class="settings-hint">Shown on invoices, receipts, and the tax report.</p>
      </div>
    </div>

    <div class="settings-row">
      <label class="settings-label"></label>
      <div class="settings-control">
        <button class="btn-primary" onclick="Pages.saveTaxSettings()">&#x1F4BE; Save Tax Settings</button>
        <span id="tax-save-status" style="margin-left:12px;font-size:13px"></span>
      </div>
    </div>
  </div>
</div>`;

    // Initialize local add-on field from current combined vs base
    Pages._initTaxRateFields(curState, curRate);
};

Pages._initTaxRateFields = function(stateCode, combinedRate) {
    const st = US_TAX_STATES.find(s => s.code === stateCode);
    const base = st ? st.base : 0;
    const local = Math.max(0, combinedRate - base);
    const baseEl = document.getElementById('tax-base');
    const localEl = document.getElementById('tax-local');
    if (baseEl) baseEl.value = (base * 100).toFixed(3);
    if (localEl) localEl.value = (local * 100).toFixed(3);
};

Pages.onTaxStateChange = function() {
    const sel = document.getElementById('tax-state');
    const opt = sel.options[sel.selectedIndex];
    const base = parseFloat(opt.dataset.base || 0);
    const stateCode = sel.value;

    // Update base field
    const baseEl = document.getElementById('tax-base');
    if (baseEl) baseEl.value = (base * 100).toFixed(3);

    // Reset local add-on to 0
    const localEl = document.getElementById('tax-local');
    if (localEl) localEl.value = '0.000';

    // Update combined
    const combEl = document.getElementById('tax-combined');
    if (combEl) combEl.value = (base * 100).toFixed(3);

    // Auto-generate label
    const labelEl = document.getElementById('tax-label');
    if (labelEl) {
        const pct = (base * 100).toFixed(2).replace(/\.?0+$/, '') + '%';
        labelEl.value = NO_TAX_STATES.has(stateCode)
            ? 'No Sales Tax'
            : `Sales Tax (${pct})`;
    }

    // Show/hide no-tax hint
    const hint = document.getElementById('no-tax-hint');
    if (hint) hint.style.display = NO_TAX_STATES.has(stateCode) ? 'block' : 'none';
};

Pages.onRateChange = function() {
    const base = parseFloat(document.getElementById('tax-base')?.value || 0);
    const local = parseFloat(document.getElementById('tax-local')?.value || 0);
    const combined = base + local;
    const combEl = document.getElementById('tax-combined');
    if (combEl) combEl.value = combined.toFixed(3);
    // Update label
    const labelEl = document.getElementById('tax-label');
    const sel = document.getElementById('tax-state');
    if (labelEl && sel) {
        const pct = combined.toFixed(2).replace(/\.?0+$/, '') + '%';
        labelEl.value = `Sales Tax (${pct})`;
    }
};

Pages.onCombinedChange = function() {
    const base = parseFloat(document.getElementById('tax-base')?.value || 0);
    const combined = parseFloat(document.getElementById('tax-combined')?.value || 0);
    const local = Math.max(0, combined - base);
    const localEl = document.getElementById('tax-local');
    if (localEl) localEl.value = local.toFixed(3);
    // Update label
    const labelEl = document.getElementById('tax-label');
    if (labelEl) {
        const pct = combined.toFixed(2).replace(/\.?0+$/, '') + '%';
        labelEl.value = `Sales Tax (${pct})`;
    }
};

Pages.saveTaxSettings = async function() {
    const state   = document.getElementById('tax-state')?.value || '';
    const combined = parseFloat(document.getElementById('tax-combined')?.value || 0);
    const label   = document.getElementById('tax-label')?.value?.trim() || '';
    const enabled = document.getElementById('tax-enabled')?.checked ?? true;
    const status  = document.getElementById('tax-save-status');

    if (!state || !label) {
        if (status) { status.textContent = 'State and label are required.'; status.style.color = 'var(--red)'; }
        return;
    }

    if (status) { status.textContent = 'Saving...'; status.style.color = 'var(--text2)'; }

    const r = await Api.post('/api/settings/tax', {
        enabled,
        rate: (combined / 100).toFixed(6),
        label,
        nexus_state: state
    });

    if (r.ok) {
        if (status) {
            status.textContent = r.data.saved
                ? '[OK] Saved to config.pson'
                : '[OK] Applied (could not write config.pson -- check file permissions)';
            status.style.color = r.data.saved ? 'var(--green)' : 'var(--amber)';
        }
        // Update global config so tax display updates without reload
        if (typeof TaxRate !== 'undefined') window.TaxRate = combined / 100;
        if (typeof TaxLabel !== 'undefined') window.TaxLabel = label;
        if (typeof TaxEnabled !== 'undefined') window.TaxEnabled = enabled;
    } else {
        if (status) {
            status.textContent = 'Error: ' + (r.data?.error || 'unknown');
            status.style.color = 'var(--red)';
        }
    }
};


// ---------------------------------------------------------------------------
// ZIP Rate Table section -- appended to Settings page after tax section
// ---------------------------------------------------------------------------
const _origRenderSettings = Pages.renderSettings;
Pages.renderSettings = async function(el) {
    await _origRenderSettings(el);

    // Check current ZIP table status
    const sr = await Api.get('/api/tax/stats');
    const status = sr.ok ? sr.data.status : 'unknown';
    const statusText = {
        full:        '&#x2705; Full US ZIP table loaded',
        partial:     '&#x26A0; Partial table loaded (some states missing)',
        sample_only: '&#x26A0; Sample data only (30 Texas ZIPs)',
        unknown:     '&#x2753; Status unknown'
    }[status] || '&#x2753; Unknown';

    const card = document.createElement('div');
    card.className = 'settings-card';
    card.innerHTML = `
<h3 class="settings-section-title">&#x1F4CD; ZIP Code Tax Rate Table</h3>
<p class="settings-hint">
  Upload a CSV from <a href="https://www.avalara.com/taxrates/" target="_blank" style="color:var(--accent)">Avalara</a>
  or <a href="https://www.evvytools.com/" target="_blank" style="color:var(--accent)">EvvyTools</a>
  to populate ZIP-to-rate lookups. Free download, no API key required.
  Changes take effect immediately -- no restart needed.
</p>

<div class="settings-row">
  <label class="settings-label">Current status</label>
  <div class="settings-control">
    <span id="zip-status-text">${statusText}</span>
  </div>
</div>

<div class="settings-row">
  <label class="settings-label">Upload CSV</label>
  <div class="settings-control">
    <input type="file" id="zip-csv-file" accept=".csv,.txt"
      style="font-size:13px" onchange="Pages.onZipCsvSelected()">
    <p class="settings-hint">Supported: Avalara free rate table, EvvyTools CSV.
    Any CSV with ZIP, state, county, city, and rate columns.</p>
  </div>
</div>

<div id="zip-preview-section" style="display:none">
  <div class="settings-row">
    <label class="settings-label">Column mapping</label>
    <div class="settings-control" id="zip-col-map"></div>
  </div>
  <div class="settings-row">
    <label class="settings-label">Preview</label>
    <div class="settings-control">
      <div id="zip-preview" style="font-size:12px;font-family:monospace;
        background:var(--bg3);padding:10px;border-radius:6px;overflow-x:auto"></div>
      <p class="settings-hint" id="zip-row-count"></p>
    </div>
  </div>
  <div class="settings-row">
    <label class="settings-label"></label>
    <div class="settings-control">
      <button class="btn-primary" onclick="Pages.importZipRates()">
        &#x1F4E5; Import ZIP Rates
      </button>
      <span id="zip-import-status" style="margin-left:12px;font-size:13px"></span>
    </div>
  </div>
</div>`;
    el.appendChild(card);
};

Pages._zipCsvRows = [];

Pages.onZipCsvSelected = function() {
    const file = document.getElementById('zip-csv-file')?.files[0];
    if (!file) return;
    const reader = new FileReader();
    reader.onload = (e) => Pages._parseZipCsv(e.target.result);
    reader.readAsText(file);
};

Pages._parseZipCsv = function(text) {
    // Simple CSV parser -- handles quoted fields
    function parseLine(line) {
        const fields = [];
        let cur = '', inQ = false;
        for (let i = 0; i < line.length; i++) {
            const c = line[i];
            if (c === '"') { inQ = !inQ; }
            else if (c === ',' && !inQ) { fields.push(cur.trim()); cur = ''; }
            else cur += c;
        }
        fields.push(cur.trim());
        return fields;
    }

    const lines = text.split(/\r?\n/).filter(l => l.trim());
    if (lines.length < 2) {
        document.getElementById('zip-preview-section').style.display = 'none';
        return;
    }

    const headers = parseLine(lines[0]).map(h => h.toLowerCase().replace(/[^a-z0-9]/g,'_'));

    // Auto-detect columns
    const find = (...cands) => {
        for (const c of cands) {
            const i = headers.findIndex(h => h.includes(c));
            if (i >= 0) return i;
        }
        return -1;
    };
    const colZip    = find('zip','postal');
    const colState  = find('state');
    const colCounty = find('county');
    const colCity   = find('city','municipality');
    const colRate   = find('combined','total','rate');

    if (colZip < 0 || colRate < 0) {
        const st = document.getElementById('zip-import-status');
        if (st) { st.textContent = 'Cannot find ZIP or rate column in CSV headers: ' +
            headers.join(', '); st.style.color = 'var(--red)'; }
        return;
    }

    // Show column mapping
    const mapEl = document.getElementById('zip-col-map');
    if (mapEl) mapEl.innerHTML =
        `<span style="font-size:12px">` +
        `ZIP: <b>${headers[colZip]}</b> &nbsp; ` +
        (colState  >= 0 ? `State: <b>${headers[colState]}</b> &nbsp; ` : '') +
        (colCounty >= 0 ? `County: <b>${headers[colCounty]}</b> &nbsp; ` : '') +
        (colCity   >= 0 ? `City: <b>${headers[colCity]}</b> &nbsp; ` : '') +
        `Rate: <b>${headers[colRate]}</b></span>`;

    // Parse all rows
    const rows = [];
    for (let i = 1; i < lines.length; i++) {
        const f = parseLine(lines[i]);
        const zipRaw = (f[colZip] || '').trim().replace(/\D/g,'').slice(0,5).padStart(5,'0');
        if (zipRaw.length !== 5) continue;
        let rateRaw = parseFloat((f[colRate] || '').trim().replace('%',''));
        if (isNaN(rateRaw)) continue;
        if (rateRaw > 1) rateRaw /= 100; // percentage format
        if (rateRaw < 0 || rateRaw > 0.25) continue;
        rows.push({
            zip:    zipRaw,
            state:  colState  >= 0 ? (f[colState]  || '').trim().toUpperCase().slice(0,2) : '',
            county: colCounty >= 0 ? (f[colCounty] || '').trim() : '',
            city:   colCity   >= 0 ? (f[colCity]   || '').trim() : '',
            rate:   Math.round(rateRaw * 1000000) / 1000000
        });
    }

    Pages._zipCsvRows = rows;

    // Show preview (first 8 rows)
    const preview = rows.slice(0, 8).map(r =>
        `${r.zip}  ${r.state.padEnd(2)}  ${(r.rate*100).toFixed(4)}%  ${r.city}, ${r.county}`
    ).join('\n') + (rows.length > 8 ? `\n... and ${rows.length - 8} more` : '');

    const preEl = document.getElementById('zip-preview');
    if (preEl) preEl.textContent = preview;

    const countEl = document.getElementById('zip-row-count');
    if (countEl) countEl.textContent = `${rows.length.toLocaleString()} valid ZIP codes parsed`;

    document.getElementById('zip-preview-section').style.display = '';
};

Pages.importZipRates = async function() {
    const rows = Pages._zipCsvRows;
    if (!rows.length) return;

    const status = document.getElementById('zip-import-status');
    if (status) { status.textContent = 'Resetting zip_rates.pson...'; status.style.color = 'var(--text2)'; }

    // Step 1: Reset the file (clear previous content)
    const resetR = await Api.del('/api/tax/import/reset');
    if (!resetR.ok) {
        if (status) { status.textContent = 'Reset failed: ' + (resetR.data?.error || 'unknown'); status.style.color = 'var(--red)'; }
        return;
    }

    // Step 2: Send in chunks of 5000
    const CHUNK = 5000;
    let written = 0, skipped = 0;

    for (let i = 0; i < rows.length; i += CHUNK) {
        const chunk = rows.slice(i, i + CHUNK);
        if (status) status.textContent = `Importing... ${Math.min(i+CHUNK, rows.length).toLocaleString()} / ${rows.length.toLocaleString()} ZIPs`;
        const r = await Api.post('/api/tax/import', { rows: chunk });
        if (!r.ok) {
            if (status) { status.textContent = 'Error: ' + (r.data?.error || 'unknown'); status.style.color = 'var(--red)'; }
            return;
        }
        written += r.data.written || 0;
        skipped += r.data.skipped || 0;
    }

    // Step 3: Finalize (write closing brace to zip_rates.pson)
    const finR = await Api.post('/api/tax/import/finalize', {});
    if (!finR.ok) {
        if (status) { status.textContent = 'Finalize failed'; status.style.color = 'var(--red)'; }
        return;
    }

    if (status) {
        status.textContent = `[OK] Imported ${written.toLocaleString()} ZIPs into zip_rates.pson` +
            (skipped ? `, ${skipped} skipped` : '') +
            '. config.pson was not modified. Lookup active immediately.';
        status.style.color = 'var(--green)';
    }

    // Refresh status badge
    const sr = await Api.get('/api/tax/stats');
    const stEl = document.getElementById('zip-status-text');
    if (stEl && sr.ok) {
        stEl.innerHTML = sr.data.status === 'full'
            ? '&#x2705; Full US ZIP table loaded'
            : '&#x26A0; Partial table';
    }
};
