#include <iomanip>
#include "app_items.hpp"
#include "app_audit.hpp"
#include "db.hpp"
#include "util.hpp"
#include "logger.hpp"
#include "json.hpp"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <mutex>

namespace metis::antique {

// -----------------------------------------------------------------------
// Item JSON serializer
// -----------------------------------------------------------------------
static std::string item_to_json(const std::vector<std::string>& r) {
    // cols: id,title,category,era,maker,origin,material,source,description,
    //       condition,cost_price,asking_price,status,provenance,photo_ref,
    //       consignor_name,consignor_pct,created_at,updated_at,sku,owner_id
    return R"({"id":)" + r[0] +
           R"(,"title":")" + util::json_escape(r[1]) + "\"" +
           R"(,"category":")" + util::json_escape(r[2]) + "\"" +
           R"(,"era":")" + util::json_escape(r[3]) + "\"" +
           R"(,"maker":")" + util::json_escape(r[4]) + "\"" +
           R"(,"origin":")" + util::json_escape(r[5]) + "\"" +
           R"(,"material":")" + util::json_escape(r[6]) + "\"" +
           R"(,"source":")" + util::json_escape(r[7]) + "\"" +
           R"(,"description":")" + util::json_escape(r[8]) + "\"" +
           R"(,"condition":")" + util::json_escape(r[9]) + "\"" +
           R"(,"cost_price":)" + (r[10].empty() ? "0" : r[10]) +
           R"(,"asking_price":)" + (r[11].empty() ? "0" : r[11]) +
           R"(,"status":")" + r[12] + "\"" +
           R"(,"provenance":")" + util::json_escape(r[13]) + "\"" +
           R"(,"photo_ref":")" + util::json_escape(r[14]) + "\"" +
           R"(,"consignor_name":")" + util::json_escape(r[15]) + "\"" +
           R"(,"consignor_pct":)" + (r[16].empty() ? "null" : r[16]) +
           R"(,"created_at":")" + r[17] + "\"" +
           R"(,"updated_at":")" + r[18] + "\"" +
           R"(,"sku":")" + util::json_escape(r.size() > 19 ? r[19] : "") + "\"" +
           R"(,"owner_id":)" + (r.size() > 20 && !r[20].empty() ? r[20] : "null") +
           "}";
}

static const char* ITEM_COLS = R"(
    id,title,category,era,maker,origin,material,
    COALESCE(source,''),description,condition,cost_price,asking_price,
    status,COALESCE(provenance,''),COALESCE(photo_ref,''),
    COALESCE(consignor_name,''),COALESCE(consignor_pct,''),
    created_at,updated_at,
    COALESCE(sku,''),COALESCE(owner_id,''))";

// -----------------------------------------------------------------------
// Audit log helper
// -----------------------------------------------------------------------
// v1.2.141 -- audit entries are now hash-chained.
//
// Previously each row was signed independently over its own fields, so
// verification could only detect MODIFICATION of a surviving row. Deleting rows
// outright left the remainder individually valid and /api/audit/verify reported
// a clean ledger -- measured on v1.2.140: deleting 2 of 5 rows still returned
// {"total":3,"valid":3,"invalid":0}.
//
// Each entry now also commits to the previous entry's HMAC (prev_hmac), so any
// deletion from the middle breaks the link between its neighbours. A separate
// single-row audit_chain table records the latest HMAC and the running entry
// count, which additionally catches truncation from the tail -- a pure chain
// cannot detect that, because the surviving prefix remains internally
// consistent.
//
// Field separator: values are length-prefixed rather than delimited, so a value
// containing the delimiter can no longer shift field boundaries and forge a
// message that hashes identically.
static std::string chain_field(const std::string& v) {
    return std::to_string(v.size()) + ":" + v;
}

// Serialises writes to the audit chain. The read-prev / insert / update-head
// sequence spans several Db calls, and Db's own mutex only makes each
// individual call atomic; without this a concurrent change could interleave and
// fork the chain. Db is never called while this is held for anything other than
// the chain sequence itself, so there is no lock-order inversion.
static std::mutex audit_chain_mu_;

static void audit_change(const std::string& item_id, const std::string& field,
                          const std::string& old_v, const std::string& new_v,
                          const std::string& user_id,
                          const std::string& signing_key = "") {
    if (old_v == new_v) return;
    std::string now_ts = util::now_iso();
    std::string new_id;
    if (signing_key.empty()) {
        Db::instance().exec(
            "INSERT INTO item_history(item_id,field,old_value,new_value,changed_by) "
            "VALUES(?,?,?,?,?)",
            {item_id, field, old_v, new_v, user_id});
    } else {
        std::lock_guard<std::mutex> chain_lk(audit_chain_mu_);

        // Current chain head: the HMAC this entry will commit to.
        std::string prev_hmac;
        long long   prev_count = 0;
        Rows head = Db::instance().query(
            "SELECT last_hmac, entry_count FROM audit_chain WHERE id=1");
        if (!head.empty()) {
            prev_hmac  = head[0][0];
            prev_count = util::to_ll(head[0][1], 0);
        }

        // Insert first to get the rowid, then compute and store HMAC.
        // v1.2.137 -- exec_id() captures the rowid under the db lock; the old
        // exec()+last_insert_id() pair could pick up another thread's INSERT
        // and sign the wrong id, producing false tamper reports on verify.
        new_id = Db::instance().exec_id(
            "INSERT INTO item_history(item_id,field,old_value,new_value,changed_by,changed_at,prev_hmac) "
            "VALUES(?,?,?,?,?,?,?)",
            {item_id, field, old_v, new_v, user_id, now_ts, prev_hmac});
        if (new_id.empty()) return;

        std::string msg = chain_field(new_id) + chain_field(now_ts) +
                          chain_field(item_id) + chain_field(field) +
                          chain_field(old_v)  + chain_field(new_v) +
                          chain_field(user_id) + chain_field(prev_hmac);
        std::string hmac = audit_hmac(signing_key, msg);
        Db::instance().exec(
            "UPDATE item_history SET hmac=? WHERE id=?",
            {hmac, new_id});

        // Advance the chain head.
        Db::instance().exec(
            "INSERT INTO audit_chain(id,last_hmac,entry_count) VALUES(1,?,?) "
            "ON CONFLICT(id) DO UPDATE SET last_hmac=excluded.last_hmac, "
            "entry_count=excluded.entry_count",
            {hmac, std::to_string(prev_count + 1)});
    }
}

void register_items_routes(Router& r, const Pson& cfg) {
    const std::string signing_key = cfg.get("audit", "signing_key", "");
    std::string photos_dir = util::resolve_exe_relative(
        cfg.get("app", "photos_dir", "photos"));
    std::filesystem::create_directories(photos_dir);

    // GET /api/items
    r.add("GET", "/api/items", [&cfg](const HttpRequest& req) {
        std::string q    = util::query_param(req.query, "q");
        std::string cat  = util::query_param(req.query, "category");
        std::string stat = util::query_param(req.query, "status");
        std::string page_s = util::query_param(req.query, "page");
        std::string limit_s = util::query_param(req.query, "limit");
        int page  = std::max(1, util::to_int(page_s, 1));   // v1.2.136 non-throwing
        int default_limit = cfg.get_int("app", "items_per_page", 20);
        int limit = std::min(100, std::max(1, util::to_int(limit_s, default_limit)));  // v1.2.136
        int offset = (page - 1) * limit;

        std::string sql = std::string("SELECT") + ITEM_COLS +
            " FROM items WHERE 1=1";
        std::vector<std::string> params;
        // Dealers only see their own items
        if (req.role == "dealer" && !req.user_id.empty()) {
            sql += " AND owner_id=?";
            params.push_back(req.user_id);
        }
        if (!q.empty()) {
            sql += " AND (title LIKE ? OR maker LIKE ? OR era LIKE ? OR description LIKE ?)";
            std::string like = "%" + q + "%";
            params.insert(params.end(), {like, like, like, like});
        }
        if (!cat.empty())  { sql += " AND category=?"; params.push_back(cat); }
        if (!stat.empty()) { sql += " AND status=?";   params.push_back(stat); }

        // Count for pagination
        std::string count_sql = "SELECT COUNT(*) FROM items WHERE 1=1";
        std::vector<std::string> count_params;
        if (req.role == "dealer" && !req.user_id.empty()) {
            count_sql += " AND owner_id=?";
            count_params.push_back(req.user_id);
        }
        if (!q.empty()) {
            count_sql += " AND (title LIKE ? OR maker LIKE ? OR era LIKE ? OR description LIKE ?)";
            std::string like = "%" + q + "%";
            count_params.insert(count_params.end(), {like, like, like, like});
        }
        if (!cat.empty())  { count_sql += " AND category=?"; count_params.push_back(cat); }
        if (!stat.empty()) { count_sql += " AND status=?";   count_params.push_back(stat); }
        Rows cnt = Db::instance().query(count_sql, count_params);
        int total = cnt.empty() ? 0 : std::stoi(cnt[0][0]);

        sql += " ORDER BY updated_at DESC LIMIT ? OFFSET ?";
        params.push_back(std::to_string(limit));
        params.push_back(std::to_string(offset));

        Rows rows = Db::instance().query(sql, params);
        std::string out = R"({"total":)" + std::to_string(total) +
                          R"(,"page":)" + std::to_string(page) +
                          R"(,"limit":)" + std::to_string(limit) +
                          R"(,"items":[)";
        for (size_t i = 0; i < rows.size(); ++i) {
            if (i) out += ',';
            out += item_to_json(rows[i]);
        }
        return HttpResponse{200, out + "]}"};
    });

    // GET /api/items/stats
    r.add("GET", "/api/items/stats", [](const HttpRequest&) {
        Rows r1 = Db::instance().query("SELECT COUNT(*) FROM items WHERE status='inventory'");
        Rows r2 = Db::instance().query("SELECT COUNT(*) FROM items WHERE status='listed'");
        Rows r3 = Db::instance().query("SELECT COUNT(*) FROM items WHERE status='sold'");
        Rows r4 = Db::instance().query("SELECT COALESCE(SUM(asking_price),0) FROM items WHERE status='inventory'");
        Rows r5 = Db::instance().query("SELECT COALESCE(SUM(cost_price),0) FROM items WHERE status='inventory'");
        return HttpResponse{200,
            R"({"inventory":)" + (r1.empty() ? "0" : r1[0][0]) +
            R"(,"listed":)" + (r2.empty() ? "0" : r2[0][0]) +
            R"(,"sold":)" + (r3.empty() ? "0" : r3[0][0]) +
            R"(,"inventory_value":)" + (r4.empty() ? "0" : r4[0][0]) +
            R"(,"inventory_cost":)" + (r5.empty() ? "0" : r5[0][0]) + "}"};
    });

    // GET /api/items/:id
    r.add("GET", "/api/items/:id", [](const HttpRequest& req) {
        auto it = req.params.find("id");
        if (it == req.params.end()) return HttpResponse{400, R"({"error":"missing id"})"};
        Rows rows = Db::instance().query(
            std::string("SELECT") + ITEM_COLS + " FROM items WHERE id=?", {it->second});
        if (rows.empty()) return HttpResponse{404, R"({"error":"not found"})"};
        return HttpResponse{200, item_to_json(rows[0])};
    });

    // GET /api/items/:id/history
    r.add("GET", "/api/items/:id/history", [](const HttpRequest& req) {
        auto it = req.params.find("id");
        if (it == req.params.end()) return HttpResponse{400, R"({"error":"missing id"})"};
        Rows rows = Db::instance().query(
            "SELECT field,old_value,new_value,changed_by,changed_at "
            "FROM item_history WHERE item_id=? ORDER BY changed_at DESC", {it->second});
        std::string out = "[";
        for (size_t i = 0; i < rows.size(); ++i) {
            if (i) out += ',';
            const auto& r = rows[i];
            out += R"({"field":")" + util::json_escape(r[0]) + "\"" +
                   R"(,"old_value":")" + util::json_escape(r[1]) + "\"" +
                   R"(,"new_value":")" + util::json_escape(r[2]) + "\"" +
                   R"(,"changed_by":")" + util::json_escape(r[3]) + "\"" +
                   R"(,"changed_at":")" + r[4] + "\"}";
        }
        return HttpResponse{200, out + "]"};
    });

    // GET /api/items/:id/price-suggestion
    // Returns comparable sold items in same category + recommended asking price
    r.add("GET", "/api/items/:id/price-suggestion", [](const HttpRequest& req) {
        auto it = req.params.find("id");
        if (it == req.params.end()) return HttpResponse{400, "{\"error\":\"missing id\"}"}; 

        // Get the item's category and condition
        Rows item = Db::instance().query(
            "SELECT category, condition, cost_price FROM items WHERE id=?",
            {it->second});
        if (item.empty()) return HttpResponse{404, "{\"error\":\"not found\"}"}; 

        std::string category  = item[0][0];
        std::string condition = item[0][1];
        double cost_price     = item[0][2].empty() ? 0 : std::stod(item[0][2]);

        // Query comparable sold items -- same category, similar condition
        // Returns sale_price stats and individual comps
        Rows stats = Db::instance().query(
            "SELECT "
            " COUNT(*) AS cnt,"
            " MIN(s.sale_price) AS min_price,"
            " MAX(s.sale_price) AS max_price,"
            " AVG(s.sale_price) AS avg_price,"
            " AVG(CAST(julianday(s.sale_date) - julianday(i2.created_at) AS REAL)) AS avg_days"
            " FROM sales s"
            " JOIN items i2 ON i2.id = s.item_id"
            " WHERE i2.category = ?"
            " AND s.sale_date >= date('now', '-365 days')",
            {category});

        // Median: pull sorted prices and take middle
        Rows prices = Db::instance().query(
            "SELECT s.sale_price FROM sales s"
            " JOIN items i2 ON i2.id = s.item_id"
            " WHERE i2.category = ?"
            " AND s.sale_date >= date('now', '-365 days')"
            " ORDER BY s.sale_price",
            {category});

        double median = 0;
        if (!prices.empty()) {
            size_t mid = prices.size() / 2;
            median = std::stod(prices[mid][0]);
            if (prices.size() % 2 == 0 && mid > 0)
                median = (median + std::stod(prices[mid-1][0])) / 2.0;
        }

        // Recent comparable sales for reference
        Rows comps = Db::instance().query(
            "SELECT i2.title, i2.condition, s.sale_price, s.sale_date"
            " FROM sales s"
            " JOIN items i2 ON i2.id = s.item_id"
            " WHERE i2.category = ?"
            " AND s.sale_date >= date('now', '-365 days')"
            " ORDER BY s.sale_date DESC LIMIT 10",
            {category});

        int cnt = stats.empty() || stats[0][0].empty() ? 0 : std::stoi(stats[0][0]);
        double min_p = cnt ? std::stod(stats[0][1]) : 0;
        double max_p = cnt ? std::stod(stats[0][2]) : 0;
        double avg_p = cnt ? std::stod(stats[0][3]) : 0;
        double avg_days = cnt && !stats[0][4].empty() ? std::stod(stats[0][4]) : 0;

        // Suggested price: median of comparable sales, nudged up if cost is high
        double suggested = median > 0 ? median : (cost_price > 0 ? cost_price * 2.5 : 0);

        // Build comps JSON array
        std::string comps_json = "[";
        for (size_t i = 0; i < comps.size(); ++i) {
            if (i) comps_json += ",";
            comps_json += "{\"title\":\"" + util::json_escape(comps[i][0]) + "\"" +
                          ",\"condition\":\"" + util::json_escape(comps[i][1]) + "\"" +
                          ",\"sale_price\":" + comps[i][2] +
                          ",\"sale_date\":\"" + comps[i][3] + "\"}";
        }
        comps_json += "]";

        std::ostringstream j;
        j << std::fixed << std::setprecision(2);
        j << "{\"category\":\"" << util::json_escape(category) << "\"" 
          << ",\"comparable_sales\":" << cnt
          << ",\"min_price\":" << min_p
          << ",\"max_price\":" << max_p
          << ",\"avg_price\":" << avg_p
          << ",\"median_price\":" << median
          << ",\"avg_days_to_sell\":" << avg_days
          << ",\"suggested_price\":" << suggested
          << ",\"comps\":" << comps_json
          << "}";
        return HttpResponse{200, j.str()};
    });

    // POST /api/items
    r.add("POST", "/api/items", [&cfg](const HttpRequest& req) {
        nlohmann::json j;
        try { j = nlohmann::json::parse(req.body); } catch (...) {
            return HttpResponse{400, R"({"error":"invalid JSON"})"}; }
        std::string title    = j.value("title", "");
        std::string category = j.value("category", "");
        if (title.empty() || category.empty())
            return HttpResponse{400, R"({"error":"title and category required"})"};
        // v1.2.137 -- atomic id capture
        std::string id = Db::instance().exec_id(R"(
INSERT INTO items(title,category,era,maker,origin,material,source,description,
                 condition,cost_price,asking_price,status,provenance,photo_ref,
                 consignor_name,consignor_pct,owner_id)
VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,NULLIF(?,''),NULLIF(?,'')))",
            {title, category,
             j.value("era",""), j.value("maker",""), j.value("origin",""),
             j.value("material",""), j.value("source",""), j.value("description",""),
             j.value("condition","Good"),
             std::to_string(j.value("cost_price",0.0)),
             std::to_string(j.value("asking_price",0.0)),
             j.value("status","inventory"),
             j.value("provenance",""), j.value("photo_ref",""),
             j.value("consignor_name",""),
             j.contains("consignor_pct") ? std::to_string(j["consignor_pct"].get<double>()) : "",
             req.user_id});
        // Auto-generate SKU: PREFIX-YYYY-NNNNN (prefix from config.pson sku.prefix)
        {
            std::string prefix = cfg.get("sku", "prefix", "AMP");
            char skubuf[64];
            std::time_t t = std::time(nullptr);
            std::tm tm{};
#ifdef _WIN32
            localtime_s(&tm, &t);
#else
            localtime_r(&t, &tm);
#endif
            snprintf(skubuf, sizeof(skubuf), "%s-%04d-%05d",
                     prefix.c_str(), tm.tm_year + 1900, std::stoi(id));
            Db::instance().exec("UPDATE items SET sku=? WHERE id=? AND sku IS NULL",
                                {std::string(skubuf), id});
        }
        LOG_SYSTEM("Item created id=" + id + " title=\"" + title +
                   "\" category=\"" + category + "\" by user=" + req.user_id);
        return HttpResponse{201, R"({"id":)" + id + "}"};
    });

    // PUT /api/items/:id
    r.add("PUT", "/api/items/:id", [signing_key](const HttpRequest& req) {
        auto it = req.params.find("id");
        if (it == req.params.end()) return HttpResponse{400, R"({"error":"missing id"})"};
        std::string tid = it->second;
        nlohmann::json j;
        try { j = nlohmann::json::parse(req.body); } catch (...) {
            return HttpResponse{400, R"({"error":"invalid JSON"})"}; }

        // Fetch current values for audit log
        Rows cur = Db::instance().query(
            std::string("SELECT") + ITEM_COLS + " FROM items WHERE id=?", {tid});
        if (cur.empty()) return HttpResponse{404, R"({"error":"not found"})"};

        // Audit all mutable fields -- only records actual changes (old != new)
        auto jv = [&](const char* k, const std::string& cur_val) -> std::string {
            return j.contains(k) ? j.value(k, cur_val) : cur_val;
        };
        auto jd = [&](const char* k, const std::string& cur_val) -> std::string {
            return j.contains(k) ? std::to_string(j[k].get<double>()) : cur_val;
        };

        std::string new_title    = jv("title",          cur[0][1]);
        std::string new_cat      = jv("category",       cur[0][2]);
        std::string new_era      = jv("era",            cur[0][3]);
        std::string new_maker    = jv("maker",          cur[0][4]);
        std::string new_origin   = jv("origin",         cur[0][5]);
        std::string new_material = jv("material",       cur[0][6]);
        std::string new_source   = jv("source",         cur[0][7]);
        std::string new_desc     = jv("description",    cur[0][8]);
        std::string new_cond     = jv("condition",      cur[0][9]);
        std::string new_cost     = jd("cost_price",     cur[0][10]);
        std::string new_ask      = jd("asking_price",   cur[0][11]);
        std::string new_stat     = jv("status",         cur[0][12]);
        std::string new_prov     = jv("provenance",     cur[0][13]);
        std::string new_consignor= jv("consignor_name", cur[0][15]);
        std::string new_cpct     = j.contains("consignor_pct") ?
            std::to_string(j["consignor_pct"].get<double>()) : cur[0][16];

        audit_change(tid, "title",          cur[0][1],  new_title,     req.user_id, signing_key);
        audit_change(tid, "category",       cur[0][2],  new_cat,       req.user_id, signing_key);
        audit_change(tid, "era",            cur[0][3],  new_era,       req.user_id, signing_key);
        audit_change(tid, "maker",          cur[0][4],  new_maker,     req.user_id, signing_key);
        audit_change(tid, "origin",         cur[0][5],  new_origin,    req.user_id, signing_key);
        audit_change(tid, "material",       cur[0][6],  new_material,  req.user_id, signing_key);
        audit_change(tid, "source",         cur[0][7],  new_source,    req.user_id, signing_key);
        audit_change(tid, "description",    cur[0][8],  new_desc,      req.user_id, signing_key);
        audit_change(tid, "condition",      cur[0][9],  new_cond,      req.user_id, signing_key);
        audit_change(tid, "cost_price",     cur[0][10], new_cost,      req.user_id, signing_key);
        audit_change(tid, "asking_price",   cur[0][11], new_ask,       req.user_id, signing_key);
        audit_change(tid, "status",         cur[0][12], new_stat,      req.user_id, signing_key);
        audit_change(tid, "provenance",     cur[0][13], new_prov,      req.user_id, signing_key);
        audit_change(tid, "consignor_name", cur[0][15], new_consignor, req.user_id, signing_key);
        audit_change(tid, "consignor_pct",  cur[0][16], new_cpct,      req.user_id, signing_key);

        bool ok = Db::instance().exec(R"(
UPDATE items SET title=?,category=?,era=?,maker=?,origin=?,material=?,source=?,
                description=?,condition=?,cost_price=?,asking_price=?,status=?,
                provenance=?,photo_ref=?,consignor_name=?,consignor_pct=NULLIF(?,''),
                updated_at=datetime('now') WHERE id=?)",
            {new_title, new_cat, new_era, new_maker, new_origin, new_material,
             new_source, new_desc, new_cond, new_cost, new_ask, new_stat,
             new_prov,
             j.value("photo_ref", cur[0][14]),
             new_consignor, new_cpct,
             tid});
        if (ok) LOG_INFO("Item updated id=" + tid + " by user=" + req.user_id);
        return ok ? HttpResponse{200, R"({"ok":true})"}
                  : HttpResponse{500, R"({"error":"update failed"})"};
    });

    // POST /api/items/:id/duplicate
    r.add("POST", "/api/items/:id/duplicate", [](const HttpRequest& req) {
        auto it = req.params.find("id");
        if (it == req.params.end()) return HttpResponse{400, R"({"error":"missing id"})"};
        Rows cur = Db::instance().query(
            std::string("SELECT") + ITEM_COLS + " FROM items WHERE id=?", {it->second});
        if (cur.empty()) return HttpResponse{404, R"({"error":"not found"})"};
        const auto& c = cur[0];
        // v1.2.137 -- atomic id capture
        std::string id = Db::instance().exec_id(R"(
INSERT INTO items(title,category,era,maker,origin,material,source,description,
                 condition,cost_price,asking_price,status,provenance,
                 consignor_name,consignor_pct)
VALUES(?,?,?,?,?,?,?,?,?,?,?,'inventory',?,?,NULLIF(?,'')))",
            {c[1]+" (copy)",c[2],c[3],c[4],c[5],c[6],c[7],c[8],c[9],c[10],c[11],c[13],c[15],c[16]});
        LOG_INFO("Item duplicated from " + it->second + " -> " + id);
        return HttpResponse{201, R"({"id":)" + id + "}"};
    });

    // v1.2.147 -- listing statuses that block or permit deletion, from config.
    // Not hard-coded: which statuses count as "still live" is a business rule.
    const std::string block_status_cfg =
        cfg.get("items", "delete_blocking_listing_status", "active, listed");
    const std::string purge_status_cfg =
        cfg.get("items", "delete_purges_listing_status",   "removed, ended, expired");

    // DELETE /api/items/:id
    r.add("DELETE", "/api/items/:id",
          [signing_key, block_status_cfg, purge_status_cfg](const HttpRequest& req) {
        auto it = req.params.find("id");
        if (it == req.params.end()) return HttpResponse{400, R"({"error":"missing id"})"};

        // Split a comma-separated config value, trimmed and lowercased.
        auto split_status = [](const std::string& s) {
            std::vector<std::string> out;
            std::string cur;
            std::istringstream ss(s);
            while (std::getline(ss, cur, ',')) {
                size_t b = cur.find_first_not_of(" \t");
                size_t e = cur.find_last_not_of(" \t");
                if (b == std::string::npos) continue;
                std::string v = cur.substr(b, e - b + 1);
                for (auto& c : v) c = static_cast<char>(::tolower(c));
                out.push_back(v);
            }
            return out;
        };
        std::vector<std::string> blocking = split_status(block_status_cfg);
        std::vector<std::string> purgeable = split_status(purge_status_cfg);

        // v1.2.147 -- DELETE /api/listings/:id is a soft delete: it sets
        // status='removed' and keeps the row, which still carries
        // REFERENCES items(id) with no cascade. Deleting the item therefore
        // failed the constraint, and before the exec() check below that failure
        // was silent -- the API answered 200 while the item survived.
        Rows ls = Db::instance().query(
            "SELECT id, channel, status FROM listings WHERE item_id=?", {it->second});
        std::string blockers;
        for (auto& row : ls) {
            std::string st = row[2];
            for (auto& c : st) c = static_cast<char>(::tolower(c));
            if (std::find(blocking.begin(), blocking.end(), st) != blocking.end()) {
                if (!blockers.empty()) blockers += ", ";
                blockers += util::json_escape(row[1]) + " (" + util::json_escape(row[2]) + ")";
            }
        }
        if (!blockers.empty()) {
            LOG_INFO("Item delete refused id=" + it->second + " -- live listings: " + blockers);
            return HttpResponse{409,
                "{\"error\":\"item has live listings; remove them first\","
                "\"listings\":\"" + blockers + "\"}"};
        }

        // v1.2.146 -- item_history is deliberately NOT deleted here.
        //
        // It used to be, which meant anyone able to delete an item could erase
        // its entire change history, including the record of their own edits
        // beforehand. An audit trail the audited party can delete is not
        // evidence. It also broke the v1.2.141 hash chain on every legitimate
        // delete: measured on v1.2.145, deleting one of two items took verify
        // from intact:true to intact:false, chain_breaks:1, missing_entries:2 --
        // output identical to a malicious mid-chain deletion. Alarms that fire
        // during normal work get ignored, and then the real one is ignored too.
        //
        // History rows now outlive the item, leaving a dangling item_id, which
        // is the same trade already made for sales below.
        //
        // Capture the title before deletion so the trail stays readable once the
        // items row is gone.
        std::string title;
        Rows cur = Db::instance().query(
            "SELECT title FROM items WHERE id=?", {it->second});
        if (cur.empty()) return HttpResponse{404, R"({"error":"not found"})"};
        title = cur[0][0];

        // Record the deletion itself as a chained, signed entry, so a removed
        // item is visible in the trail rather than being a silent gap.
        audit_change(it->second, "__deleted", title, "", req.user_id, signing_key);

        // Purge only the listing statuses config says are finished with.
        for (auto& row : ls) {
            std::string st = row[2];
            for (auto& c : st) c = static_cast<char>(::tolower(c));
            if (std::find(purgeable.begin(), purgeable.end(), st) != purgeable.end())
                Db::instance().exec("DELETE FROM listings WHERE id=?", {row[0]});
        }

        // appraisals and buyer_inquiries are still removed: inquiries carry
        // buyer PII (name, email, phone) and there is a real argument for not
        // retaining it past the item. History carries no such data.
        Db::instance().exec("DELETE FROM appraisals       WHERE item_id=?", {it->second});
        Db::instance().exec("DELETE FROM buyer_inquiries  WHERE item_id=?", {it->second});
        // Note: sales are kept (historical record); item_id FK becomes dangling
        // but sales rows are preserved for P&L accuracy
        // v1.2.146 -- exec()'s result was previously discarded, so a delete that
        // failed a constraint still returned {"ok":true} with HTTP 200. Report
        // the failure instead of silently claiming success.
        if (!Db::instance().exec("DELETE FROM items WHERE id=?", {it->second})) {
            LOG_ERROR("Item delete failed id=" + it->second);
            return HttpResponse{500, R"({"error":"delete failed"})"};
        }
        LOG_INFO("Item deleted id=" + it->second + " title=" + title);
        return HttpResponse{200, R"({"ok":true})"};
    });

    // POST /api/items/:id/photo  -- multipart form-data upload
    r.add("POST", "/api/items/:id/photo", [photos_dir](const HttpRequest& req) {
        auto it = req.params.find("id");
        if (it == req.params.end()) return HttpResponse{400, R"({"error":"missing id"})"};
        std::string tid = it->second;
        // Extract binary content from multipart body
        // Look for boundary in Content-Type header
        std::string ct;
        auto cth = req.headers.find("content-type");
        if (cth != req.headers.end()) ct = cth->second;
        std::string boundary;
        auto bp = ct.find("boundary=");
        if (bp != std::string::npos) boundary = "--" + ct.substr(bp + 9);
        if (boundary.empty())
            return HttpResponse{400, R"({"error":"missing multipart boundary"})"};

        // Find file data after double CRLF
        auto body_start = req.body.find("\r\n\r\n");
        if (body_start == std::string::npos)
            return HttpResponse{400, R"({"error":"malformed multipart"})"};
        body_start += 4;
        std::string boundary_end = boundary + "--";
        auto body_end = req.body.find("\r\n" + boundary_end, body_start);
        if (body_end == std::string::npos) body_end = req.body.size();

        // Extract filename from Content-Disposition
        std::string fn = "photo_" + tid + ".jpg";
        auto cdn = req.body.find("filename=\"");
        if (cdn != std::string::npos && cdn < body_start) {
            auto fns = cdn + 10;
            auto fne = req.body.find('"', fns);
            if (fne != std::string::npos) fn = "item_" + tid + "_" + req.body.substr(fns, fne-fns);
        }

        std::string dest = photos_dir + "/" + fn;
        std::ofstream out(dest, std::ios::binary);
        if (!out.is_open()) return HttpResponse{500, R"({"error":"cannot write photo"})"};
        out.write(req.body.data() + body_start, body_end - body_start);
        out.close();

        Db::instance().exec("UPDATE items SET photo_ref=?,updated_at=datetime('now') WHERE id=?",
                            {fn, tid});
        LOG_INFO("Photo uploaded for item " + tid + ": " + fn);
        return HttpResponse{200, R"({"ok":true,"photo_ref":")" + util::json_escape(fn) + "\"}"};
    });

    // DELETE /api/items/:id/photo
    r.add("DELETE", "/api/items/:id/photo", [photos_dir](const HttpRequest& req) {
        auto it = req.params.find("id");
        if (it == req.params.end()) return HttpResponse{400, R"({"error":"missing id"})"};
        Rows cur = Db::instance().query("SELECT photo_ref FROM items WHERE id=?", {it->second});
        if (!cur.empty() && !cur[0][0].empty()) {
            std::error_code ec;
            std::filesystem::remove(photos_dir + "/" + cur[0][0], ec);
        }
        Db::instance().exec("UPDATE items SET photo_ref='',updated_at=datetime('now') WHERE id=?",
                            {it->second});
        return HttpResponse{200, R"({"ok":true})"};
    });

    // POST /api/items/import  -- CSV bulk import
    r.add("POST", "/api/items/import", [](const HttpRequest& req) {
        // Expect CSV with header: title,category,era,maker,origin,material,condition,cost_price,asking_price,provenance
        std::istringstream ss(req.body);
        std::string line;
        std::getline(ss, line); // skip header
        int imported = 0;
        std::vector<std::string> errors;

        auto split_csv = [](const std::string& s) {
            std::vector<std::string> fields;
            bool in_q = false;
            std::string cur;
            for (char c : s) {
                if (c == '"') { in_q = !in_q; }
                else if (c == ',' && !in_q) { fields.push_back(cur); cur.clear(); }
                else cur += c;
            }
            fields.push_back(cur);
            return fields;
        };

        int row = 1;
        while (std::getline(ss, line)) {
            ++row;
            if (line.empty() || line == "\r") continue;
            if (line.back() == '\r') line.pop_back();
            auto f = split_csv(line);
            while (f.size() < 10) f.push_back("");
            if (f[0].empty()) { errors.push_back("Row " + std::to_string(row) + ": missing title"); continue; }
            if (f[1].empty()) { errors.push_back("Row " + std::to_string(row) + ": missing category"); continue; }
            Db::instance().exec(R"(
INSERT INTO items(title,category,era,maker,origin,material,condition,
                 cost_price,asking_price,provenance,status)
VALUES(?,?,?,?,?,?,?,?,?,?,'inventory'))",
                {f[0],f[1],f[2],f[3],f[4],f[5],
                 f[6].empty()?"Good":f[6],
                 f[7].empty()?"0":f[7],
                 f[8].empty()?"0":f[8],
                 f[9]});
            ++imported;
        }
        std::string err_json = "[";
        for (size_t i = 0; i < errors.size(); ++i) {
            if (i) err_json += ',';
            err_json += "\"" + util::json_escape(errors[i]) + "\"";
        }
        LOG_INFO("CSV import: " + std::to_string(imported) + " rows");
        return HttpResponse{200,
            R"({"imported":)" + std::to_string(imported) +
            R"(,"errors":)" + err_json + "]}"};
    });
}

} // namespace metis::antique
