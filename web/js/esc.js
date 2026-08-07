// Metis Antique Marketplace Plus v1.2.140 - Canonical HTML escaping
//
// This file replaces 31 separate esc()/escB()/escVal() definitions that were
// scattered across 14 files in four mutually incompatible variants. Most of
// them omitted the double-quote, which made them unsafe the moment a value was
// interpolated into an HTML attribute:
//
//     <input value="${esc(vendor)}">      with vendor = "  onfocus=alert(1) x="
//
// broke out of the attribute and executed. Two of the definitions were also at
// global scope (reports.js and settings.js), so whichever loaded last silently
// overrode the other -- and they differed in null handling (?? vs ||), which
// made numeric zeros render blank.
//
// Load this BEFORE every other script. All helpers are attached to window so
// that page modules inside IIFEs pick them up from global scope.

(function () {
    'use strict';

    // Full HTML escape. Safe in element text AND in quoted attributes.
    // Escapes both quote characters, plus the backtick, which older Edge
    // treated as an attribute delimiter.
    function esc(s) {
        return String(s ?? '')
            .replace(/&/g, '&amp;')
            .replace(/</g, '&lt;')
            .replace(/>/g, '&gt;')
            .replace(/"/g, '&quot;')
            .replace(/'/g, '&#39;')
            .replace(/`/g, '&#96;');
    }

    // URL-context escape for href/src. HTML-escaping alone does not help here:
    // javascript:alert(1) contains no escapable character. Only http, https,
    // mailto, tel and root-relative or fragment paths are allowed through;
    // anything else (javascript:, data:, vbscript:) collapses to '#'.
    function escUrl(s) {
        var raw = String(s ?? '').trim();
        if (!raw) return '#';
        // Strip control characters and whitespace that can be used to smuggle
        // a scheme past a naive prefix check (e.g. "java\tscript:").
        var probe = raw.replace(/[\u0000-\u0020]/g, '').toLowerCase();
        if (probe.startsWith('javascript:') ||
            probe.startsWith('data:') ||
            probe.startsWith('vbscript:')) return '#';
        if (/^(https?:|mailto:|tel:)/.test(probe) ||
            raw.startsWith('/') || raw.startsWith('#') ||
            /^[\w.\-]+(\/|$|\?)/.test(raw)) {
            return esc(raw);
        }
        return '#';
    }

    // Escape for embedding inside a single-quoted JS string in an inline
    // handler, e.g. onclick="doThing('${escJs(id)}')".
    function escJs(s) {
        return String(s ?? '')
            .replace(/\\/g, '\\\\')
            .replace(/'/g, "\\'")
            .replace(/"/g, '\\"')
            .replace(/\n/g, '\\n')
            .replace(/\r/g, '\\r')
            .replace(/</g, '\\u003C');
    }

    window.esc    = esc;
    window.escUrl = escUrl;
    window.escJs  = escJs;
    // Back-compat aliases for the names the old per-file helpers used, so any
    // call site missed by the sweep still gets the safe implementation.
    window.escB   = esc;
    window.escVal = esc;
})();
