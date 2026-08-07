// app_tax.cpp -- ZIP code tax rate lookup and browser-based CSV import
//
// DESIGN:
//   - zip_rates.pson is a SEPARATE file from config.pson
//   - Loaded at startup into zip_rates_ Pson object in Server
//   - POST /api/tax/import writes ONLY to zip_rates.pson
//   - config.pson is NEVER modified by the ZIP import
//   - This keeps config.pson small and human-readable
//
#include "app_tax.hpp"
#include "router.hpp"
#include "pson.hpp"
#include "util.hpp"
#include "json.hpp"
#include "logger.hpp"
#include <string>
#include <sstream>
#include <fstream>
#include <iomanip>

namespace metis::antique {

static std::string je(const std::string& s) {
    std::string o;
    for (char c : s) {
        if (c=='"') o+="\\\""; else if (c=='\\') o+="\\\\";
        else if (c=='\n') o+="\\n"; else if (c!='\r') o+=c;
    }
    return o;
}

static HttpResponse err(int code, const std::string& msg) {
    return HttpResponse{code, "{\"error\":\"" + je(msg) + "\"}"};
}

// zip_rates: separate Pson loaded from zip_rates.pson (NOT config.pson)
// cfg: read-only for tax defaults
void register_tax_routes(Router& r, Pson& zip_rates, const Pson& cfg) {

    // -----------------------------------------------------------------------
    // GET /api/tax/lookup?zip=77001
    // -----------------------------------------------------------------------
    r.add("GET", "/api/tax/lookup",
          [&zip_rates, &cfg](const HttpRequest& req) {
        std::string zip = util::query_param(req.query, "zip");
        while (zip.size() < 5) zip = "0" + zip;
        if (zip.size() > 5) zip = zip.substr(0, 5);

        std::string entry = zip_rates.get("zip_rates", zip, "");
        if (!entry.empty()) {
            std::string rate_s, state, county, city;
            std::istringstream ss(entry);
            std::getline(ss, rate_s, '|');
            std::getline(ss, state,  '|');
            std::getline(ss, county, '|');
            std::getline(ss, city,   '|');
            double rate = 0.0;
            try { rate = std::stod(rate_s); } catch (...) {}
            std::ostringstream pct;
            pct << std::fixed << std::setprecision(2) << (rate * 100.0) << "%";
            return HttpResponse{200,
                "{\"zip\":\"" + zip + "\","
                "\"state\":\"" + je(state) + "\","
                "\"county\":\"" + je(county) + "\","
                "\"city\":\"" + je(city) + "\","
                "\"rate\":" + rate_s + ","
                "\"label\":\"Sales Tax (" + pct.str() + ")\","
                "\"source\":\"zip_rates\"}"};
        }
        // Fallback to tax defaults from config.pson
        std::string def_rate  = cfg.get("tax", "rate",        "0.0825");
        std::string def_label = cfg.get("tax", "label",       "Sales Tax");
        std::string def_state = cfg.get("tax", "nexus_state", "TX");
        return HttpResponse{200,
            "{\"zip\":\"" + zip + "\","
            "\"state\":\"" + je(def_state) + "\","
            "\"county\":\"\","
            "\"city\":\"\","
            "\"rate\":" + def_rate + ","
            "\"label\":\"" + je(def_label) + "\","
            "\"source\":\"default\"}"};
    });

    // -----------------------------------------------------------------------
    // GET /api/tax/stats
    // -----------------------------------------------------------------------
    r.add("GET", "/api/tax/stats", [&zip_rates](const HttpRequest&) {
        int sample = 0;
        for (const char* z : {"77001","75201","78701","10001","90210","60601"})
            if (!zip_rates.get("zip_rates", z, "").empty()) sample++;
        std::string status = sample > 3 ? "full" : sample > 0 ? "partial" : "sample_only";
        return HttpResponse{200,
            "{\"status\":\"" + status + "\","
            "\"sample_hits\":" + std::to_string(sample) + "}"};
    });

    // -----------------------------------------------------------------------
    // POST /api/tax/import   -- admin only
    // Writes ONLY to zip_rates.pson -- config.pson is never touched.
    // Hot-reloads into zip_rates Pson object so lookup works immediately.
    // -----------------------------------------------------------------------
    r.add("POST", "/api/tax/import", [&zip_rates](const HttpRequest& req) {
        if (req.role != "admin")
            return err(403, "admin only");

        nlohmann::json j;
        try { j = nlohmann::json::parse(req.body); }
        catch (...) { return err(400, "invalid JSON"); }

        if (!j.contains("rows") || !j["rows"].is_array())
            return err(400, "rows array required");

        // Write to zip_rates.pson (NOT config.pson)
        std::string zip_path = util::resolve_exe_relative("zip_rates.pson");
        std::ofstream out(zip_path, std::ios::app); // append mode for chunked imports
        if (!out)
            return err(500, "cannot write zip_rates.pson");

        // Write header only if file is empty
        out.seekp(0, std::ios::end);
        bool is_new = (out.tellp() == 0);
        if (is_new) {
            out << "# zip_rates.pson -- imported via Settings > ZIP Rate Table\n";
            out << "# Format: ZIP = \"rate|state|county|city\"\n";
            out << "zip_rates {\n";
        }

        int written = 0, skipped = 0;
        for (auto& row : j["rows"]) {
            std::string zip    = row.value("zip",    "");
            std::string state  = row.value("state",  "");
            std::string county = row.value("county", "");
            std::string city   = row.value("city",   "");
            double rate        = row.value("rate",   -1.0);

            if (zip.size() != 5 || rate < 0 || rate > 0.25) { skipped++; continue; }
            for (auto* s : {&county, &city})
                for (char& c : *s) if (c == '|') c = ' ';

            std::ostringstream rs;
            rs << std::fixed << std::setprecision(6) << rate;
            std::string val = rs.str() + "|" + state + "|" + county + "|" + city;

            out << "    " << zip << " = \"" << val << "\"\n";
            zip_rates.set("zip_rates", zip, val); // hot-reload
            written++;
        }
        out.close();

        LOG_SYSTEM("ZIP rates imported: " + std::to_string(written) +
                   " ZIPs written to zip_rates.pson");

        return HttpResponse{200,
            "{\"ok\":true,"
            "\"written\":" + std::to_string(written) + ","
            "\"skipped\":" + std::to_string(skipped) + "}"};
    });

    // -----------------------------------------------------------------------
    // POST /api/tax/import/finalize   -- called after last chunk
    // Closes the zip_rates.pson file with the closing brace
    // -----------------------------------------------------------------------
    r.add("POST", "/api/tax/import/finalize", [](const HttpRequest& req) {
        if (req.role != "admin")
            return err(403, "admin only");
        std::string zip_path = util::resolve_exe_relative("zip_rates.pson");
        std::ofstream out(zip_path, std::ios::app);
        if (!out) return err(500, "cannot write zip_rates.pson");
        out << "}\n";
        LOG_SYSTEM("ZIP rate table finalized: zip_rates.pson closed");
        return HttpResponse{200, "{\"ok\":true}"};
    });

    // -----------------------------------------------------------------------
    // DELETE /api/tax/import/reset   -- clears zip_rates.pson before re-import
    // -----------------------------------------------------------------------
    r.add("DELETE", "/api/tax/import/reset", [](const HttpRequest& req) {
        if (req.role != "admin")
            return err(403, "admin only");
        std::string zip_path = util::resolve_exe_relative("zip_rates.pson");
        std::ofstream out(zip_path, std::ios::trunc);
        if (!out) return err(500, "cannot clear zip_rates.pson");
        LOG_SYSTEM("ZIP rate table reset");
        return HttpResponse{200, "{\"ok\":true}"};
    });
}

} // namespace metis::antique
