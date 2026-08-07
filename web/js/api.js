// Metis Antique Marketplace Plus v1.3.3 - API client
const Api = (() => {
    const BASE = '';
    function token() { return localStorage.getItem('map_token') || ''; }
    async function req(method, path, body) {
        const opts = { method, headers: { 'Content-Type': 'application/json' } };
        const t = token();
        if (t) opts.headers['Authorization'] = 'Bearer ' + t;
        if (body !== undefined) opts.body = JSON.stringify(body);
        const r = await fetch(BASE + path, opts);
        const text = await r.text();
        let json;
        try { json = JSON.parse(text); } catch { json = { error: text }; }
        return { status: r.status, data: json, ok: r.ok };
    }
    return {
        get:        (path)       => req('GET',    path),
        post:       (path, body) => req('POST',   path, body),
        put:        (path, body) => req('PUT',    path, body),
        del:        (path)       => req('DELETE', path),
        setToken:   (t)          => localStorage.setItem('map_token', t),
        clearToken: ()           => localStorage.removeItem('map_token'),
        hasToken:   ()           => !!localStorage.getItem('map_token'),
        getToken:   ()           => localStorage.getItem('map_token') || '',
        // Open a URL in a new tab with the session token appended as ?token=
        // Required for endpoints that return HTML (PDFs, invoices, packing slips)
        // because window.open() cannot set Authorization headers.
        openUrl:    (url)        => {
            const t = localStorage.getItem('map_token') || '';
            const sep = url.includes('?') ? '&' : '?';
            window.open(url + (t ? sep + 'token=' + encodeURIComponent(t) : ''), '_blank');
        },
        getConfig:  ()           => req('GET', '/api/config')
    };
})();

// Global currency config -- loaded from /api/config after login
var CurrencySymbol = '$';
var CurrencyCode   = 'USD';
var CurrencyLocale = 'en-US';

// Global tax config -- loaded from /api/config after login
var TaxEnabled    = false;
var TaxRate       = 0;
var TaxLabel      = 'Sales Tax';
var TaxNexusState = 'TX';

// Base rates by 2-letter state code -- used for per-sale state override
var US_STATE_BASE_RATES = {
    AL:0.04,   AK:0,      AZ:0.056,  AR:0.065,  CA:0.0725, CO:0.029,
    CT:0.0635, DE:0,      FL:0.06,   GA:0.04,   HI:0.04,   ID:0.06,
    IL:0.0625, IN:0.07,   IA:0.06,   KS:0.065,  KY:0.06,   LA:0.0445,
    ME:0.055,  MD:0.06,   MA:0.0625, MI:0.06,   MN:0.06875,MS:0.07,
    MO:0.04225,MT:0,      NE:0.055,  NV:0.0685, NH:0,      NJ:0.06625,
    NM:0.05,   NY:0.04,   NC:0.0475, ND:0.05,   OH:0.0575, OK:0.045,
    OR:0,      PA:0.06,   RI:0.07,   SC:0.06,   SD:0.045,  TN:0.07,
    TX:0.0625, UT:0.0485, VT:0.06,   VA:0.053,  WA:0.065,  WV:0.06,
    WI:0.05,   WY:0.04,   DC:0.06
};
