// Metis Antique Marketplace Plus v1.3.3 - Audit page (admin only)

Pages.renderAudit = async function(el) {
    // Stat cards first, then tabs
    const statsR = await Api.get('/api/audit/stats');
    const s = statsR.data || {};


    el.innerHTML = `
<div class="page-header">
  <h1 class="page-title">Audit &amp; Logs</h1>
  <div style="display:flex;gap:8px">
    <button class="btn-ghost" onclick="AuditUI.refresh()">&#x21BA; Refresh</button>
  </div>
</div>

<div class="stat-grid" style="margin-bottom:20px">
  <div class="stat-card"><div class="stat-label">Active sessions</div><div class="stat-value">${esc(s.active_sessions||0)}</div></div>
  <div class="stat-card"><div class="stat-label">Item changes</div><div class="stat-value">${esc(s.item_changes||0)}</div></div>
  <div class="stat-card"><div class="stat-label">Failed logins</div><div class="stat-value${parseInt(s.failed_logins||0)>0?' amber':''}">${esc(s.failed_logins||0)}</div></div>
  <div class="stat-card"><div class="stat-label">Total sales</div><div class="stat-value green">${esc(s.total_sales||0)}</div></div>
  <div class="stat-card"><div class="stat-label">Buyer inquiries</div><div class="stat-value">${esc(s.buyer_inquiries||0)}</div></div>
</div>

<div class="pill-bar" id="audit-pills">
  <button class="pill active" data-pill="trail" onclick="AuditUI.showPill('trail')">&#x1F4CB; Audit trail</button>
  <button class="pill"        data-pill="log"   onclick="AuditUI.showPill('log')">&#x1F4C4; System log</button>
  <button class="pill"        data-pill="sessions" onclick="AuditUI.showPill('sessions')">&#x1F464; Active sessions</button>
  <button class="pill"        data-pill="verify" onclick="AuditUI.showPill('verify')">&#x1F512; Verify signatures</button>
</div>

<div id="audit-panel-trail"></div>
<div id="audit-panel-log"      style="display:none"></div>
<div id="audit-panel-sessions" style="display:none"></div>`;

    AuditUI.showPill('trail');
};

const AuditUI = (() => {

    const TYPE_LABELS = {
        item_change:  { label:'Item change',   color:'var(--blue)',   icon:'&#x270F;' },
        item_create:  { label:'Item added',    color:'var(--green)',  icon:'&#x2795;' },
        sale:         { label:'Sale',           color:'var(--green)',  icon:'&#x1F4B0;' },
        listing:      { label:'Listing',        color:'var(--accent2)',icon:'&#x1F4CB;' },
        photo:        { label:'Photo',          color:'var(--text2)',  icon:'&#x1F4F7;' },
        comment:      { label:'Note',           color:'var(--text2)',  icon:'&#x1F4AC;' },
        inquiry:      { label:'Inquiry',        color:'var(--amber)',  icon:'&#x2709;' },
        login:        { label:'Login',          color:'var(--green)',  icon:'&#x1F511;' },
        failed_login: { label:'Failed login',   color:'var(--red)',    icon:'&#x26A0;' },
    };

    const LOG_COLORS = {
        INFO:   'var(--text)',
        WARN:   'var(--amber)',
        ERROR:  'var(--red)',
        system: 'var(--blue)',
    };

    async function showPill(pill) {
        // Update pill styles
        document.querySelectorAll('#audit-pills .pill').forEach(b => {
            b.classList.toggle('active', b.dataset.pill === pill);
        });
        // Hide all panels
        ['trail','log','sessions'].forEach(p => {
            const el = document.getElementById('audit-panel-'+p);
            if (el) el.style.display = p === pill ? '' : 'none';
        });
        // Load content if empty
        const panel = document.getElementById('audit-panel-'+pill);
        if (!panel) return;
        if (panel.dataset.loaded) return;
        panel.dataset.loaded = '1';
        panel.innerHTML = '<p style="color:var(--text2);padding:20px">Loading...</p>';

        if (pill === 'trail')    await loadTrail(panel);
        if (pill === 'log')      await loadLog(panel);
        if (pill === 'sessions') await loadSessions(panel);
        if (pill === 'verify')   await loadVerify(panel);
    }

    async function loadTrail(panel) {
        const r = await Api.get('/api/audit/trail?limit=200');
        const rows = r.data?.trail || [];

        panel.innerHTML = `
<div class="toolbar" style="margin-top:14px">
  <select id="trail-type-filter" onchange="AuditUI.filterTrail()">
    <option value="">All event types</option>
    <option value="item_change">Item changes</option>
    <option value="item_create">Items added</option>
    <option value="sale">Sales</option>
    <option value="listing">Listings</option>
    <option value="photo">Photos</option>
    <option value="comment">Notes</option>
    <option value="inquiry">Inquiries</option>
    <option value="login">Logins</option>
    <option value="failed_login">Failed logins</option>
  </select>
  <input type="text" id="trail-search" placeholder="Search actor or description..."
    oninput="AuditUI.filterTrail()" style="flex:2">
</div>
<div id="trail-list" style="margin-top:12px;display:flex;flex-direction:column;gap:6px">
  ${renderTrailRows(rows)}
</div>`;
        window._trailRows = rows;
    }

    function renderTrailRows(rows) {
        if (!rows.length) return '<div class="empty-state"><div class="empty-icon">&#x1F4CB;</div><p>No audit events found</p></div>';
        return rows.map(r => {
            const meta = TYPE_LABELS[r.type] || { label: r.type, color:'var(--text2)', icon:'&#x2022;' };
            return `<div class="audit-row" data-type="${esc(r.type)}" data-text="${esc((r.actor+r.description+r.detail).toLowerCase())}">
  <div class="audit-row-icon" style="color:${meta.color}">${meta.icon}</div>
  <div class="audit-row-body">
    <div class="audit-row-desc">${esc(r.description)}</div>
    ${r.detail ? `<div class="audit-row-detail">${esc(r.detail)}</div>` : ''}
  </div>
  <div class="audit-row-right">
    <span class="audit-pill" style="color:${meta.color};background:${meta.color}22">${meta.label}</span>
    <span class="audit-actor">&#x1F464; ${esc(r.actor)}</span>
    <span class="audit-ts">${esc((r.ts||'').slice(0,16).replace('T',' '))}</span>
  </div>
</div>`;
        }).join('');
    }

    function filterTrail() {
        const type = document.getElementById('trail-type-filter')?.value || '';
        const q    = (document.getElementById('trail-search')?.value || '').toLowerCase();
        const rows = (window._trailRows || []).filter(r => {
            if (type && r.type !== type) return false;
            if (q && !(r.actor+r.description+r.detail).toLowerCase().includes(q)) return false;
            return true;
        });
        const list = document.getElementById('trail-list');
        if (list) list.innerHTML = renderTrailRows(rows);
    }

    async function loadLog(panel) {
        panel.innerHTML = `
<div class="toolbar" style="margin-top:14px">
  <select id="log-level-filter" onchange="AuditUI.filterLog()">
    <option value="">All levels</option>
    <option value="INFO">INFO</option>
    <option value="WARN">WARN</option>
    <option value="ERROR">ERROR</option>
    <option value="system">system</option>
  </select>
  <input type="text" id="log-search" placeholder="Search log messages..."
    oninput="AuditUI.filterLog()" style="flex:2">
  <span id="log-status" style="font-size:11px;color:var(--text2);white-space:nowrap">Connecting...</span>
  <button class="btn-ghost" style="font-size:12px" onclick="AuditUI.togglePause()">&#x23F8; Pause</button>
</div>
<div id="log-list" class="log-list" style="margin-top:12px;max-height:600px;overflow-y:auto">
  <p style="color:var(--text2);padding:20px;text-align:center;font-style:italic">Connecting to live log stream...</p>
</div>`;
        window._logLines   = [];
        window._logPaused  = false;
        window._logActive  = true;

        // Connect WebSocket
        const proto = location.protocol === 'https:' ? 'wss:' : 'ws:';
        const wsUrl = proto + '//' + location.host + '/ws/logs?token=' +
                      (sessionStorage.getItem('map_token')||'');
        let ws;
        try { ws = new WebSocket(wsUrl); } catch(e) { fallbackLog(panel); return; }

        panel._ws = ws;

        ws.onerror = ws.onclose = () => {
            const st = document.getElementById('log-status');
            if (st) { st.textContent = 'Disconnected'; st.style.color = 'var(--red)'; }
            // Re-connect with exponential backoff, max 3 retries then stop
            if (window._logActive) {
                const retries = (panel._wsRetries || 0) + 1;
                panel._wsRetries = retries;
                if (retries <= 3) {
                    const delay = Math.min(5000 * retries, 30000);
                    setTimeout(() => { if (window._logActive) loadLog(panel); }, delay);
                } else {
                    if (st) st.textContent = 'Unavailable -- refresh to retry';
                }
            }
        };
        ws.onopen = () => {
            panel._wsRetries = 0; // reset on successful connect
            const st = document.getElementById('log-status');
            if (st) st.textContent = 'Live';
            if (st) st.style.color = 'var(--green)';
        };
        ws.onmessage = (evt) => {
            if (window._logPaused || !window._logActive) return;
            try {
                const d = JSON.parse(evt.data);
                if (d.type === 'history_end') return;
                window._logLines.unshift(d); // newest first
                if (window._logLines.length > 1000) window._logLines.pop();
                renderLogTable();
            } catch(e) {}
        };

    }

    async function fallbackLog(panel) {
        // REST fallback when WebSocket not supported
        const r = await Api.get('/api/audit/log?limit=500');
        window._logLines = r.data?.lines || [];
        renderLogTable();
    }

    function renderLogTable() {
        const level = document.getElementById('log-level-filter')?.value||'';
        const q     = (document.getElementById('log-search')?.value||'').toLowerCase();
        const lines = (window._logLines||[]).filter(l => {
            if (level && l.level !== level) return false;
            if (q && !(l.msg||l.message||'').toLowerCase().includes(q)) return false;
            return true;
        });
        const list = document.getElementById('log-list');
        if (!list) return;
        if (!lines.length) {
            list.innerHTML = '<p style="color:var(--text2);padding:20px;text-align:center">No log lines</p>';
            return;
        }
        const LOG_COLORS = {INFO:'var(--text)',WARN:'var(--amber)',ERROR:'var(--red)',system:'var(--blue)'};
        list.innerHTML = `<table style="width:100%;border-collapse:collapse;font-family:monospace;font-size:12px"><tbody>
${lines.map(l => {
    const ts  = l.ts  || l.timestamp || '';
    const lv  = l.level  || '';
    const msg = l.msg || l.message || '';
    const col = LOG_COLORS[lv] || 'var(--text)';
    return `<tr class="log-line">
  <td class="log-ts">${esc(ts)}</td>
  <td class="log-lv" style="color:${col}">[${esc(lv)}]</td>
  <td class="log-msg" style="color:${col}">${esc(msg)}</td>
</tr>`;}).join('')}</tbody></table>`;
        // Auto-scroll to top (newest)
        list.scrollTop = 0;
    }

        function filterLog() {
        renderLogTable();
    }

    function togglePause() {
        window._logPaused = !window._logPaused;
        const btn = document.querySelector('#audit-panel-log button[onclick*="togglePause"]');
        if (btn) btn.textContent = window._logPaused ? '> Resume' : '|| Pause';
    }

    async function loadSessions(panel) {
        const r = await Api.get('/api/audit/sessions');
        const sessions = Array.isArray(r.data) ? r.data : [];
        panel.innerHTML = `
<div style="margin-top:14px" class="table-wrap">
  <table>
    <thead><tr>
      <th>Username</th><th>Role</th><th>Token</th>
      <th>Created</th><th>Expires</th><th>Status</th><th></th>
    </tr></thead>
    <tbody>${sessions.length ? sessions.map(s => `
<tr>
  <td><strong>${esc(s.username)}</strong></td>
  <td>${esc(s.role)}</td>
  <td style="font-family:monospace;font-size:11px;color:var(--text2)">${esc(s.token)}</td>
  <td style="font-size:12px">${esc((s.created_at||'').slice(0,16).replace('T',' '))}</td>
  <td style="font-size:12px">${esc((s.expires_at||'').slice(0,16).replace('T',' '))}</td>
  <td><span class="badge ${s.active==='1'?'badge-green':'badge-gray'}">${s.active==='1'?'Active':'Expired'}</span></td>
  <td>${s.active==='1'
    ? `<button class="btn-danger" style="font-size:11px;padding:3px 8px"
         onclick="AuditUI.kickSession('${esc(s.token)}',this)">Kick</button>`
    : ''}</td>
</tr>`).join('') :
'<tr><td colspan="7" style="text-align:center;color:var(--text2);padding:24px">No sessions found</td></tr>'}</tbody>
  </table>
</div>`;
    }

    async function kickSession(token, btn) {
        if (!confirm('Force-expire this session? That user will be logged out immediately.')) return;
        const r = await Api.del('/api/audit/sessions/' + token);
        if (r.ok) {
            const row = btn.closest('tr');
            if (row) {
                row.querySelector('.badge').className = 'badge badge-gray';
                row.querySelector('.badge').textContent = 'Expired';
                btn.remove();
            }
        } else alert('Error: ' + (r.data?.error || 'failed'));
    }

    function refresh() {
        // Clean up WebSocket if log panel active
        window._logActive = false;
        const logPanel = document.getElementById('audit-panel-log');
        if (logPanel && logPanel._ws) { try { logPanel._ws.close(); } catch(e){} }
        // Clear loaded flags and reload current pill
        ['trail','log','sessions'].forEach(p => {
            const el = document.getElementById('audit-panel-'+p);
            if (el) { el.dataset.loaded = ''; el.innerHTML = ''; }
        });
        const active = document.querySelector('#audit-pills .pill.active')?.dataset?.pill || 'trail';
        showPill(active);
    }

    async function loadVerify(panel) {
        panel.innerHTML = '<p style="color:var(--text2);padding:16px">Verifying audit trail signatures...</p>';
        const r = await Api.get('/api/audit/verify');
        if (!r.ok) { panel.innerHTML = '<p class="err">Failed to load.</p>'; return; }
        const d = r.data;
        if (!d.enabled) {
            panel.innerHTML = `
<div style="padding:24px;max-width:480px">
  <h3 style="margin-bottom:8px">&#x1F512; Audit Log Signing</h3>
  <p style="color:var(--text2)">Signing is not enabled. Set <code>audit.signing_key</code> in
  <code>config.pson</code> to a strong random key (32+ characters) and restart.</p>
  <p style="font-size:12px;color:var(--text2);margin-top:12px">
    Generate a key: <code>openssl rand -hex 32</code></p>
</div>`;
            return;
        }
        const allOk = d.invalid === 0;
        panel.innerHTML = `
<div style="padding:16px;max-width:560px">
  <h3 style="margin-bottom:16px">&#x1F512; Audit Trail Signature Verification</h3>
  <div class="kpi-row">
    <div class="kpi-card"><div class="kpi-val">${d.total}</div><div class="kpi-label">Total entries</div></div>
    <div class="kpi-card"><div class="kpi-val" style="color:var(--green)">${d.valid}</div><div class="kpi-label">Valid signatures</div></div>
    <div class="kpi-card"><div class="kpi-val" style="color:${d.invalid>0?'var(--red)':'var(--green)'}">${d.invalid}</div><div class="kpi-label">Invalid</div></div>
    <div class="kpi-card"><div class="kpi-val" style="color:var(--text2)">${d.unsigned}</div><div class="kpi-label">Unsigned</div></div>
  </div>
  <div style="margin-top:20px;padding:16px;border-radius:8px;background:${allOk?'var(--bg2)':'#ffebee'}">
    ${allOk
        ? '<span style="color:var(--green);font-weight:600">&#x2713; All signed entries verified -- audit trail is intact</span>'
        : `<span style="color:var(--red);font-weight:600">&#x26A0; ${d.invalid} invalid signature(s) detected -- possible tampering</span>`}
  </div>
  ${d.unsigned > 0 ? `<p style="font-size:12px;color:var(--text2);margin-top:12px">
    ${d.unsigned} entries pre-date signing (created before audit.signing_key was set). This is expected.</p>` : ''}
</div>`;
    }

    return { showPill, filterTrail, filterLog, togglePause, kickSession, refresh, loadVerify };
})();
