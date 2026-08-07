#include "app_sales.hpp"
#include "db.hpp"
#include "util.hpp"
#include "logger.hpp"
#include "json.hpp"
#include <sstream>
#include <iomanip>
#include <unordered_map>

namespace metis::antique {

static std::string he(const std::string& s) { return util::html_escape(s); }

static std::string sale_to_json(const std::vector<std::string>& r) {
    // cols: id,item_id,title,cost_price,sale_price,platform_fee,shipping_cost,
    //       net_proceeds,payment_method,buyer_name,buyer_email,sale_date,channel,notes,
    //       tax_rate,tax_amount,tax_exempt,payment_method2,payment_amount1,payment_amount2
    double cost  = r[3].empty() ? 0 : std::stod(r[3]);
    double price = r[4].empty() ? 0 : std::stod(r[4]);
    int margin = (cost > 0) ? static_cast<int>((price - cost) / cost * 100.0) : 0;
    return R"({"id":)" + r[0] +
           R"(,"item_id":)" + r[1] +
           R"(,"title":")" + util::json_escape(r[2]) + "\"" +
           R"(,"cost_price":)" + (r[3].empty()?"0":r[3]) +
           R"(,"sale_price":)" + (r[4].empty()?"0":r[4]) +
           R"(,"platform_fee":)" + (r[5].empty()?"0":r[5]) +
           R"(,"shipping_cost":)" + (r[6].empty()?"0":r[6]) +
           R"(,"net_proceeds":)" + (r[7].empty()?"0":r[7]) +
           R"(,"payment_method":")" + util::json_escape(r[8]) + "\"" +
           R"(,"buyer_name":")" + util::json_escape(r[9]) + "\"" +
           R"(,"buyer_email":")" + util::json_escape(r[10]) + "\"" +
           R"(,"sale_date":")" + r[11] + "\"" +
           R"(,"channel":")" + util::json_escape(r[12]) + "\"" +
           R"(,"notes":")" + util::json_escape(r[13]) + "\"" +
           R"(,"tax_rate":)" + (r.size()>14 && !r[14].empty() ? r[14] : "0") +
           R"(,"tax_amount":)" + (r.size()>15 && !r[15].empty() ? r[15] : "0") +
           R"(,"tax_exempt":)" + (r.size()>16 && r[16]=="1" ? "true" : "false") +
           R"(,"payment_method2":")" + (r.size()>17 ? util::json_escape(r[17]) : "") + "\"" +
           R"(,"payment_amount1":)" + (r.size()>18 && !r[18].empty() ? r[18] : "0") +
           R"(,"payment_amount2":)" + (r.size()>19 && !r[19].empty() ? r[19] : "0") +
           R"(,"margin_pct":)" + std::to_string(margin) + "}";
}

void register_sales_routes(Router& r, const Pson& cfg) {
    // Capture config values used by invoice and PDF endpoints.
    // All monetary display uses the currency symbol from config.
    const std::string app_name   = cfg.get("app",   "name",            "Metis Antique Marketplace Plus");
    const std::string cur_sym    = cfg.get("app",   "currency_symbol", "$");
    const std::string app_ver    = cfg.get("app",   "version",         "");

    // Tax config
    const bool        tax_enabled = cfg.get_bool("tax", "enabled", false);
    const double      tax_rate    = [&cfg]() -> double {
        try { return std::stod(cfg.get("tax", "rate", "0")); } catch (...) { return 0.0; }
    }();
    const std::string tax_label   = cfg.get("tax", "label", "Sales Tax");

    // GET /api/sales
    r.add("GET", "/api/sales", [](const HttpRequest& req) {
        std::string from = util::query_param(req.query, "from");
        std::string to   = util::query_param(req.query, "to");
        std::string sql = R"(
SELECT s.id,s.item_id,i.title,i.cost_price,s.sale_price,
       COALESCE(s.platform_fee,0),COALESCE(s.shipping_cost,0),
       COALESCE(s.net_proceeds,s.sale_price),
       COALESCE(s.payment_method,''),
       COALESCE(s.buyer_name,''),COALESCE(s.buyer_email,''),
       s.sale_date,COALESCE(s.channel,''),COALESCE(s.notes,''),
       COALESCE(s.tax_rate,0),COALESCE(s.tax_amount,0),COALESCE(s.tax_exempt,0),
       COALESCE(s.payment_method2,''),COALESCE(s.payment_amount1,0),COALESCE(s.payment_amount2,0)
FROM sales s JOIN items i ON i.id=s.item_id WHERE 1=1)";
        std::vector<std::string> params;
        // Dealers only see their own sales
        if (req.role == "dealer" && !req.user_id.empty()) {
            sql += " AND i.owner_id=?";
            params.push_back(req.user_id);
        }
        if (!from.empty()) { sql += " AND s.sale_date >= ?"; params.push_back(from); }
        if (!to.empty())   { sql += " AND s.sale_date <= ?"; params.push_back(to); }
        sql += " ORDER BY s.sale_date DESC";
        Rows rows = Db::instance().query(sql, params);
        std::string out = "[";
        for (size_t i = 0; i < rows.size(); ++i) {
            if (i) out += ',';
            out += sale_to_json(rows[i]);
        }
        return HttpResponse{200, out + "]"};
    });

    // GET /api/sales/:id
    r.add("GET", "/api/sales/:id", [](const HttpRequest& req) {
        auto it = req.params.find("id");
        if (it == req.params.end()) return HttpResponse{400, "{\"error\":\"missing id\"}"};
        Rows rows = Db::instance().query(R"(
SELECT s.id,s.item_id,i.title,i.cost_price,s.sale_price,
       COALESCE(s.platform_fee,0),COALESCE(s.shipping_cost,0),
       COALESCE(s.net_proceeds,s.sale_price),
       COALESCE(s.payment_method,''),
       COALESCE(s.buyer_name,''),COALESCE(s.buyer_email,''),
       s.sale_date,COALESCE(s.channel,''),COALESCE(s.notes,''),
       COALESCE(s.tax_rate,0),COALESCE(s.tax_amount,0),COALESCE(s.tax_exempt,0),
       COALESCE(s.payment_method2,''),COALESCE(s.payment_amount1,0),COALESCE(s.payment_amount2,0)
FROM sales s JOIN items i ON i.id=s.item_id WHERE s.id=?)", {it->second});
        if (rows.empty()) return HttpResponse{404, "{\"error\":\"not found\"}"};
        return HttpResponse{200, sale_to_json(rows[0])};
    });

    // POST /api/sales
    r.add("POST", "/api/sales", [tax_enabled, tax_rate, cfg](const HttpRequest& req) {
        nlohmann::json j;
        try { j = nlohmann::json::parse(req.body); } catch (...) {
            return HttpResponse{400, R"({"error":"invalid JSON"})"}; }
        std::string item_id = std::to_string(j.value("item_id", 0));
        double sale_price   = j.value("sale_price", 0.0);
        if (item_id == "0" || sale_price <= 0)
            return HttpResponse{400, R"({"error":"item_id and sale_price required"})"};
        double platform_fee  = j.value("platform_fee", 0.0);
        double shipping_cost = j.value("shipping_cost", 0.0);
        // Tax: calculated on gross sale_price; exempt if caller passes tax_exempt=true
        // tax_state override: if caller passes a 2-letter state code, use that state's
        // base rate instead of the configured default (for shipped sales to other states)
        bool   is_exempt    = j.value("tax_exempt", false);
        std::string tax_state_override = j.value("tax_state", "");
        double applied_rate = 0.0;
        if (tax_enabled && !is_exempt) {
            if (!tax_state_override.empty() && tax_state_override != cfg.get("tax","nexus_state","")) {
                // Use base rate for the specified state
                static const std::unordered_map<std::string,double> STATE_BASE = {
                    {"AL",0.04},{"AK",0},{"AZ",0.056},{"AR",0.065},{"CA",0.0725},
                    {"CO",0.029},{"CT",0.0635},{"DE",0},{"FL",0.06},{"GA",0.04},
                    {"HI",0.04},{"ID",0.06},{"IL",0.0625},{"IN",0.07},{"IA",0.06},
                    {"KS",0.065},{"KY",0.06},{"LA",0.0445},{"ME",0.055},{"MD",0.06},
                    {"MA",0.0625},{"MI",0.06},{"MN",0.06875},{"MS",0.07},{"MO",0.04225},
                    {"MT",0},{"NE",0.055},{"NV",0.0685},{"NH",0},{"NJ",0.06625},
                    {"NM",0.05},{"NY",0.04},{"NC",0.0475},{"ND",0.05},{"OH",0.0575},
                    {"OK",0.045},{"OR",0},{"PA",0.06},{"RI",0.07},{"SC",0.06},
                    {"SD",0.045},{"TN",0.07},{"TX",0.0625},{"UT",0.0485},{"VT",0.06},
                    {"VA",0.053},{"WA",0.065},{"WV",0.06},{"WI",0.05},{"WY",0.04},
                    {"DC",0.06}
                };
                auto it = STATE_BASE.find(tax_state_override);
                applied_rate = (it != STATE_BASE.end()) ? it->second : tax_rate;
            } else {
                applied_rate = tax_rate;
            }
        }
        double tax_amount = std::round(sale_price * applied_rate * 100.0) / 100.0;
        double net_proceeds = sale_price - platform_fee - shipping_cost;
        // net_proceeds is what the seller keeps after fees; tax is collected on behalf of state
        // v1.2.137 -- atomic id capture
        std::string id = Db::instance().exec_id(R"(
INSERT INTO sales(item_id,listing_id,buyer_name,buyer_email,sale_price,
                 platform_fee,shipping_cost,net_proceeds,
                 tax_rate,tax_amount,tax_exempt,
                 payment_method,payment_method2,payment_amount1,payment_amount2,
                 channel,notes,owner_id)
VALUES(?,NULLIF(?,'0'),?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,NULLIF(?,'')))",
            {item_id,
             std::to_string(j.value("listing_id", 0)),
             j.value("buyer_name",""), j.value("buyer_email",""),
             std::to_string(sale_price),
             std::to_string(platform_fee), std::to_string(shipping_cost),
             std::to_string(net_proceeds),
             std::to_string(applied_rate), std::to_string(tax_amount),
             std::to_string(is_exempt ? 1 : 0),
             j.value("payment_method",""),
             j.value("payment_method2",""),
             std::to_string(j.value("payment_amount1", 0.0)),
             std::to_string(j.value("payment_amount2", 0.0)),
             j.value("channel",""), j.value("notes",""),
             req.user_id});   // v1.2.149 -- record the real actor
        bool ok = !id.empty();
        if (ok) Db::instance().exec(
            "UPDATE items SET status='sold',updated_at=datetime('now') WHERE id=?", {item_id});
        LOG_INFO("Sale recorded id=" + id + " item=" + item_id +
                 " price=" + std::to_string(sale_price) +
                 " tax=" + std::to_string(tax_amount));
        return ok ? HttpResponse{201, R"({"id":)" + id + "}"}
                  : HttpResponse{500, R"({"error":"insert failed"})"};
    });

    // GET /api/sales/summary
    r.add("GET", "/api/sales/summary", [](const HttpRequest& req) {
        std::string from = util::query_param(req.query, "from");
        std::string to   = util::query_param(req.query, "to");
        std::vector<std::string> fp, tp;
        std::string date_filter = "";
        if (!from.empty()) { date_filter += " AND sale_date >= ?"; fp.push_back(from); tp.push_back(from); }
        if (!to.empty())   { date_filter += " AND sale_date <= ?"; fp.push_back(to);   tp.push_back(to); }

        Rows r1 = Db::instance().query(
            "SELECT COALESCE(SUM(sale_price),0),COUNT(*),COALESCE(SUM(net_proceeds),SUM(sale_price)) "
            "FROM sales WHERE sale_date >= date('now','start of month')" + date_filter, fp);
        Rows r2 = Db::instance().query(
            "SELECT COALESCE(SUM(sale_price),0),COALESCE(SUM(net_proceeds),SUM(sale_price)) "
            "FROM sales WHERE sale_date >= date('now','-30 days')" + date_filter, fp);
        Rows r3 = Db::instance().query(
            "SELECT COALESCE(SUM(s.sale_price),0),COALESCE(SUM(i.cost_price),0) "
            "FROM sales s JOIN items i ON i.id=s.item_id WHERE 1=1" + date_filter, tp);
        double total_rev  = r3.empty() || r3[0][0].empty() ? 0 : std::stod(r3[0][0]);
        double total_cost = r3.empty() || r3[0][1].empty() ? 0 : std::stod(r3[0][1]);
        int margin = (total_cost > 0) ?
            static_cast<int>((total_rev - total_cost) / total_cost * 100) : 0;
        return HttpResponse{200,
            R"({"month_revenue":)" + (r1.empty()?"0":r1[0][0]) +
            R"(,"month_net":)" + (r1.empty()?"0":r1[0][2]) +
            R"(,"month_count":)" + (r1.empty()?"0":r1[0][1]) +
            R"(,"rolling30_revenue":)" + (r2.empty()?"0":r2[0][0]) +
            R"(,"rolling30_net":)" + (r2.empty()?"0":r2[0][1]) +
            R"(,"avg_margin_pct":)" + std::to_string(margin) + "}"};
    });

    // GET /api/sales/export  -- CSV download
    r.add("GET", "/api/sales/export", [](const HttpRequest& req) {
        std::string year = util::query_param(req.query, "year");
        std::vector<std::string> params;
        std::string date_filter = "";
        if (!year.empty()) {
            int yr = 0;
            try { yr = std::stoi(year); } catch (...) {
                return HttpResponse{400, R"({"error":"year must be a 4-digit number"})"}; }
            date_filter = " AND s.sale_date >= ? AND s.sale_date < ?";
            params.push_back(std::to_string(yr) + "-01-01");
            params.push_back(std::to_string(yr + 1) + "-01-01");
        }
        Rows rows = Db::instance().query(R"(
SELECT s.id,i.title,i.category,s.sale_date,s.sale_price,
       COALESCE(s.platform_fee,0),COALESCE(s.shipping_cost,0),
       COALESCE(s.net_proceeds,s.sale_price),i.cost_price,
       COALESCE(s.payment_method,''),COALESCE(s.channel,''),
       COALESCE(s.buyer_name,''),COALESCE(s.notes,'')
FROM sales s JOIN items i ON i.id=s.item_id WHERE 1=1)" + date_filter +
" ORDER BY s.sale_date DESC", params);

        std::ostringstream csv;
        csv << "id,title,category,sale_date,sale_price,platform_fee,"
               "shipping_cost,net_proceeds,cost_price,margin_pct,"
               "payment_method,channel,buyer_name,notes\n";
        for (const auto& r : rows) {
            double sale = r[4].empty()?0:std::stod(r[4]);
            double cost = r[8].empty()?0:std::stod(r[8]);
            int mg = (cost>0)?static_cast<int>((sale-cost)/cost*100):0;
            for (int i = 0; i < 9; ++i)
                csv << "\"" << r[i] << "\",";
            csv << mg << ",";
            for (int i = 9; i < 13; ++i) {
                csv << "\"" << r[i] << "\"";
                if (i < 12) csv << ",";
            }
            csv << "\n";
        }
        HttpResponse resp;
        resp.status = 200;
        resp.body = csv.str();
        resp.content_type = "text/csv";
        resp.headers["Content-Disposition"] =
            "attachment; filename=\"sales" + (year.empty()?"":"-"+year) + ".csv\"";
        return resp;
    });

    // GET /api/sales/:id/invoice  -- printable HTML
    r.add("GET", "/api/sales/:id/invoice", [app_name, cur_sym, tax_label](const HttpRequest& req) {
        auto it = req.params.find("id");
        if (it == req.params.end()) return HttpResponse{400, R"({"error":"missing id"})"};
        Rows rows = Db::instance().query(R"(
SELECT s.id,i.title,i.category,i.era,i.maker,i.description,i.condition,
       s.sale_price,COALESCE(s.platform_fee,0),COALESCE(s.shipping_cost,0),
       COALESCE(s.net_proceeds,s.sale_price),
       COALESCE(s.buyer_name,''),COALESCE(s.buyer_email,''),
       s.sale_date,COALESCE(s.channel,''),COALESCE(s.notes,''),
       COALESCE(i.photo_ref,''),
       COALESCE(s.tax_amount,0),COALESCE(s.tax_exempt,0)
FROM sales s JOIN items i ON i.id=s.item_id WHERE s.id=?)", {it->second});
        if (rows.empty()) return HttpResponse{404, R"({"error":"not found"})"};
        const auto& r = rows[0];
        std::string html = R"(<!DOCTYPE html><html><head><meta charset="UTF-8">
<title>Receipt #)" + r[0] + R"(</title>
<style>body{font-family:Georgia,serif;max-width:680px;margin:40px auto;color:#222}
h1{border-bottom:2px solid #888;padding-bottom:8px}
table{width:100%;border-collapse:collapse;margin:16px 0}
td{padding:6px 10px;border:1px solid #ddd}
.label{font-weight:bold;width:140px;background:#f5f5f5}
.total{font-size:1.2em;font-weight:bold}
@media print{body{margin:0}}
</style></head><body>
<h1>Sale Receipt</h1>
<p><strong>Receipt #:)</strong> )" + r[0] + R"(</p>
<p><strong>Date:</strong> )" + r[13] + R"(</p>
<p><strong>Channel:</strong> )" + util::json_escape(r[14]) + R"(</p>
<h2>Item</h2>
<table>
<tr><td class="label">Title</td><td>)" + util::json_escape(r[1]) + R"(</td></tr>
<tr><td class="label">Category</td><td>)" + util::json_escape(r[2]) + R"(</td></tr>
<tr><td class="label">Era</td><td>)" + util::json_escape(r[3]) + R"(</td></tr>
<tr><td class="label">Maker</td><td>)" + util::json_escape(r[4]) + R"(</td></tr>
<tr><td class="label">Condition</td><td>)" + util::json_escape(r[6]) + R"(</td></tr>
<tr><td class="label">Description</td><td>)" + util::json_escape(r[5]) + R"(</td></tr>
</table>
<h2>Financial</h2>
<table>
<tr><td class="label">Sale price</td><td>)" + cur_sym + r[7] + R"(</td></tr>
<tr><td class="label">Platform fee</td><td>)" + cur_sym + r[8] + R"(</td></tr>
<tr><td class="label">Shipping</td><td>)" + cur_sym + r[9] + R"(</td></tr>)" +
((!r[17].empty() && r[17] != "0" && r[18] != "1") ?
  "<tr><td class=\"label\">" + he(tax_label) + "</td><td>" + cur_sym + r[17] + "</td></tr>" : "") + R"(
<tr><td class="label total">Net proceeds</td><td class="total">)" + cur_sym + r[10] + R"(</td></tr>
</table>
<h2>Buyer</h2>
<table>
<tr><td class="label">Name</td><td>)" + util::json_escape(r[11]) + R"(</td></tr>
<tr><td class="label">Email</td><td>)" + util::json_escape(r[12]) + R"(</td></tr>
</table>
)" + (r[15].empty() ? "" : "<p><strong>Notes:</strong> " + util::json_escape(r[15]) + "</p>") + R"(
<p style="margin-top:40px;color:#888;font-size:0.85em">)" + he(app_name) + R"(</p>
</body></html>)";
        HttpResponse resp;
        resp.status = 200;
        resp.body = html;
        resp.content_type = "text/html; charset=utf-8";
        return resp;
    });

    // GET /api/sales/export/pdf  -- print-ready HTML sales report; browser prints to PDF
    r.add("GET", "/api/sales/export/pdf", [app_name, cur_sym, tax_label](const HttpRequest& req) {
        std::string year = util::query_param(req.query, "year");
        std::vector<std::string> params;
        std::string date_filter;
        if (!year.empty()) {
            int yr = 0;
            try { yr = std::stoi(year); } catch (...) {
                return HttpResponse{400, R"({"error":"year must be a 4-digit number"})"}; }
            date_filter = " AND s.sale_date >= ? AND s.sale_date < ?";
            params.push_back(std::to_string(yr) + "-01-01");
            params.push_back(std::to_string(yr + 1) + "-01-01");
        }
        Rows rows = Db::instance().query(R"(
SELECT s.id,i.title,i.category,s.sale_date,s.sale_price,
       COALESCE(s.platform_fee,0),COALESCE(s.shipping_cost,0),
       COALESCE(s.net_proceeds,s.sale_price),i.cost_price,
       COALESCE(s.payment_method,''),COALESCE(s.channel,''),
       COALESCE(s.buyer_name,''),
       COALESCE(s.tax_amount,0),COALESCE(s.tax_exempt,0)
FROM sales s JOIN items i ON i.id=s.item_id WHERE 1=1)" + date_filter +
" ORDER BY s.sale_date DESC", params);

        auto fmt2 = [](const std::string& v) -> std::string {
            double d = v.empty() ? 0 : std::stod(v);
            std::ostringstream s;
            s << std::fixed << std::setprecision(2) << d;
            return s.str();
        };

        std::string period_label = year.empty() ? "All time" : year;
        std::string generated = util::now_iso();

        // Aggregate totals
        double total_gross = 0, total_fees = 0, total_ship = 0, total_net = 0, total_cogs = 0, total_tax = 0;
        for (const auto& r2 : rows) {
            total_gross += r2[4].empty() ? 0 : std::stod(r2[4]);
            total_fees  += r2[5].empty() ? 0 : std::stod(r2[5]);
            total_ship  += r2[6].empty() ? 0 : std::stod(r2[6]);
            total_net   += r2[7].empty() ? 0 : std::stod(r2[7]);
            total_cogs  += r2[8].empty() ? 0 : std::stod(r2[8]);
            if (r2.size() > 13 && r2[13] != "1")
                total_tax += r2.size() > 12 && !r2[12].empty() ? std::stod(r2[12]) : 0;
        }

        std::string tbl_rows;
        for (const auto& r2 : rows) {
            double sale = r2[4].empty() ? 0 : std::stod(r2[4]);
            double cost = r2[8].empty() ? 0 : std::stod(r2[8]);
            int    mg   = (sale > 0 && cost > 0)
                          ? static_cast<int>((sale - cost) / sale * 100) : 0;
            tbl_rows += "<tr>"
                "<td>" + he(r2[3].substr(0, 10)) + "</td>"
                "<td>" + he(r2[1]) + "</td>"
                "<td>" + he(r2[2]) + "</td>"
                "<td class=\"num\">" + fmt2(r2[4]) + "</td>"
                "<td class=\"num\" style=\"color:#888\">" + fmt2(r2[5]) + "</td>"
                "<td class=\"num\" style=\"color:#888\">" + fmt2(r2[6]) + "</td>"
                "<td class=\"num\">" + (r2.size()>13 && r2[13]!="1" && !r2[12].empty() && r2[12]!="0" ? fmt2(r2[12]) : "--") + "</td>"
                "<td class=\"num\" style=\"font-weight:600\">" + fmt2(r2[7]) + "</td>"
                "<td class=\"num\">" + (mg > 0 ? std::to_string(mg) + "%" : "--") + "</td>"
                "<td>" + he(r2[10]) + "</td>"
                "<td>" + he(r2[11]) + "</td>"
                "</tr>\n";
        }

        std::ostringstream tot_g, tot_f, tot_s, tot_n, tot_c, tot_t;
        tot_g << std::fixed << std::setprecision(2) << total_gross;
        tot_f << std::fixed << std::setprecision(2) << total_fees;
        tot_s << std::fixed << std::setprecision(2) << total_ship;
        tot_n << std::fixed << std::setprecision(2) << total_net;
        tot_c << std::fixed << std::setprecision(2) << total_cogs;
        tot_t << std::fixed << std::setprecision(2) << total_tax;

        std::string html =
R"(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<title>Sales Report -- )" + he(app_name) + R"(</title>
<style>
  * { box-sizing: border-box; margin: 0; padding: 0; }
  body { font-family: Arial, Helvetica, sans-serif; font-size: 11px;
         color: #1a1a1a; background: #fff; padding: 24px 32px; }
  h1   { font-size: 20px; font-weight: bold; margin-bottom: 4px; }
  .meta { font-size: 10px; color: #888; margin-bottom: 20px; }
  table { width: 100%; border-collapse: collapse; margin-bottom: 20px; font-size: 10.5px; }
  th { text-align: left; font-size: 9px; text-transform: uppercase;
       letter-spacing: .06em; color: #888; padding: 4px 6px;
       border-bottom: 1px solid #bbb; white-space: nowrap; }
  td { padding: 5px 6px; border-bottom: 1px solid #eee; vertical-align: top; }
  .num { text-align: right; font-variant-numeric: tabular-nums; }
  .totals td { font-weight: bold; border-top: 2px solid #333;
               border-bottom: none; padding-top: 7px; background: #f9f9f9; }
  footer { margin-top: 32px; font-size: 9px; color: #aaa;
           border-top: 1px solid #eee; padding-top: 10px; }
  @media print {
    body { padding: 8px 12px; }
    @page { margin: 14mm 10mm; size: A4 landscape; }
    h1 { font-size: 16px; }
    table { font-size: 9.5px; }
  }
</style>
</head>
<body>
<h1>Sales Report</h1>
<p class="meta">Period: )";
        html += period_label + " &nbsp;|&nbsp; " + std::to_string(rows.size()) +
                " transactions &nbsp;|&nbsp; Generated: " + generated + "</p>\n";

        if (rows.empty()) {
            html += "<p style=\"color:#888;padding:24px 0\">No sales records for the selected period.</p>";
        } else {
            html += R"(<table>
<thead><tr>
  <th>Date</th><th>Title</th><th>Category</th>
  <th class="num">Gross</th><th class="num">Fees</th><th class="num">Ship</th>
  <th class="num">Tax</th><th class="num">Net</th><th class="num">Margin</th>
  <th>Channel</th><th>Buyer</th>
</tr></thead>
<tbody>
)" + tbl_rows + R"(</tbody>
<tfoot>
<tr class="totals">
  <td colspan="3">Totals ()" + std::to_string(rows.size()) + R"( sales)</td>
  <td class="num">)" + tot_g.str() + R"(</td>
  <td class="num" style="color:#888">)" + tot_f.str() + R"(</td>
  <td class="num" style="color:#888">)" + tot_s.str() + R"(</td>
  <td class="num">)" + tot_t.str() + R"(</td>
  <td class="num">)" + tot_n.str() + R"(</td>
  <td></td><td></td><td></td>
</tr>
</tfoot>
</table>
)";
        }

        html += R"(<footer>)" + he(app_name) + R"( &nbsp;|&nbsp; Confidential &nbsp;|&nbsp; )" +
                generated + R"(</footer>
<script>
  setTimeout(function() { window.print(); }, 400);
</script>
</body>
</html>)";

        HttpResponse resp;
        resp.status = 200;
        resp.body = html;
        resp.content_type = "text/html; charset=utf-8";
        return resp;
    });
}

void register_sales_edit_routes(Router& r) {
    r.add("PUT", "/api/sales/:id", [](const HttpRequest& req) {
        auto it = req.params.find("id");
        if (it == req.params.end()) return HttpResponse{400, "{\"error\":\"missing id\"}"};
        nlohmann::json j;
        try { j = nlohmann::json::parse(req.body); } catch (...) {
            return HttpResponse{400, "{\"error\":\"invalid JSON\"}"}; }
        Rows cur = Db::instance().query(
            "SELECT item_id,sale_price,platform_fee,shipping_cost,net_proceeds,"
            "payment_method,channel,buyer_name,buyer_email,notes,sale_date "
            "FROM sales WHERE id=?", {it->second});
        if (cur.empty()) return HttpResponse{404, "{\"error\":\"not found\"}"};
        double sp  = j.value("sale_price",   std::stod(cur[0][1]));
        double pf  = j.value("platform_fee", std::stod(cur[0][2]));
        double sc  = j.value("shipping_cost",std::stod(cur[0][3]));
        double np  = sp - pf - sc;
        Db::instance().exec(
            "UPDATE sales SET sale_price=?,platform_fee=?,shipping_cost=?,net_proceeds=?,"
            "payment_method=?,channel=?,buyer_name=?,buyer_email=?,notes=?,sale_date=? WHERE id=?",
            {std::to_string(sp), std::to_string(pf), std::to_string(sc), std::to_string(np),
             j.value("payment_method", cur[0][5]),
             j.value("channel",        cur[0][6]),
             j.value("buyer_name",     cur[0][7]),
             j.value("buyer_email",    cur[0][8]),
             j.value("notes",          cur[0][9]),
             j.value("sale_date",      cur[0][10]),
             it->second});
        LOG_INFO("Sale updated id=" + it->second);
        return HttpResponse{200, "{\"ok\":true}"};
    });

    r.add("DELETE", "/api/sales/:id", [](const HttpRequest& req) {
        if (req.role != "admin") return HttpResponse{403, "{\"error\":\"admin only\"}"};
        auto it = req.params.find("id");
        if (it == req.params.end()) return HttpResponse{400, "{\"error\":\"missing id\"}"};
        // Restore item status to 'inventory'
        Rows sr = Db::instance().query("SELECT item_id FROM sales WHERE id=?", {it->second});
        if (!sr.empty())
            Db::instance().exec(
                "UPDATE items SET status='inventory',updated_at=datetime('now') WHERE id=?",
                {sr[0][0]});
        Db::instance().exec("DELETE FROM sales WHERE id=?", {it->second});
        LOG_INFO("Sale deleted id=" + it->second);
        return HttpResponse{200, "{\"ok\":true}"};
    });

    r.add("DELETE", "/api/appraisals/:id", [](const HttpRequest& req) {
        auto it = req.params.find("id");
        if (it == req.params.end()) return HttpResponse{400, "{\"error\":\"missing id\"}"};
        Db::instance().exec("DELETE FROM appraisals WHERE id=?", {it->second});
        return HttpResponse{200, "{\"ok\":true}"};
    });
}

} // namespace metis::antique
