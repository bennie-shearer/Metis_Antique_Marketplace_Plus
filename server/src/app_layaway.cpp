// app_layaway.cpp -- Layaway plan tracking
// Full CRUD for layaway plans and partial payment records.
#include "app_layaway.hpp"
#include "router.hpp"
#include "db.hpp"
#include "util.hpp"
#include "logger.hpp"
#include "json.hpp"
#include <sstream>
#include <iomanip>

namespace metis::antique {

static std::string je(const std::string& s) { return util::json_escape(s); }
static std::string fmt2(double v) {
    std::ostringstream s; s << std::fixed << std::setprecision(2) << v; return s.str();
}

static HttpResponse err(int code, const std::string& msg) {
    return HttpResponse{code, "{\"error\":\"" + je(msg) + "\"}"};
}

static std::string plan_to_json(const std::vector<std::string>& r) {
    // cols: id, item_id, title(joined), customer_name, customer_email, customer_phone,
    //       sale_price, deposit_amount, balance_due, total_paid, duration_days,
    //       due_date, status, notes, created_at, completed_at, cancelled_at
    return "{\"id\":" + r[0] +
           ",\"item_id\":" + r[1] +
           ",\"item_title\":\"" + je(r[2]) + "\"" +
           ",\"customer_name\":\"" + je(r[3]) + "\"" +
           ",\"customer_email\":\"" + je(r[4]) + "\"" +
           ",\"customer_phone\":\"" + je(r[5]) + "\"" +
           ",\"sale_price\":" + (r[6].empty()?"0":r[6]) +
           ",\"deposit_amount\":" + (r[7].empty()?"0":r[7]) +
           ",\"balance_due\":" + (r[8].empty()?"0":r[8]) +
           ",\"total_paid\":" + (r[9].empty()?"0":r[9]) +
           ",\"duration_days\":" + (r[10].empty()?"90":r[10]) +
           ",\"due_date\":\"" + r[11] + "\"" +
           ",\"status\":\"" + je(r[12]) + "\"" +
           ",\"notes\":\"" + je(r[13]) + "\"" +
           ",\"created_at\":\"" + r[14] + "\"" +
           ",\"completed_at\":\"" + r[15] + "\"" +
           ",\"cancelled_at\":\"" + r[16] + "\"}";
}

void register_layaway_routes(Router& r, const Pson& cfg) {
    const double min_deposit_pct   = cfg.get_double("layaway","min_deposit_pct",   20.0) / 100.0;
    const int    max_duration_days = cfg.get_int   ("layaway","max_duration_days", 180);
    const double cancel_fee_pct    = cfg.get_double("layaway","cancellation_fee_pct", 10.0) / 100.0;

    static const std::string SELECT_PLAN =
        "SELECT lp.id, lp.item_id, COALESCE(i.title,''), "
        " lp.customer_name, lp.customer_email, lp.customer_phone, "
        " lp.sale_price, lp.deposit_amount, lp.balance_due, lp.total_paid, "
        " lp.duration_days, lp.due_date, lp.status, lp.notes, "
        " lp.created_at, COALESCE(lp.completed_at,''), COALESCE(lp.cancelled_at,'') "
        "FROM layaway_plans lp "
        "LEFT JOIN items i ON i.id = lp.item_id ";

    // -----------------------------------------------------------------------
    // GET /api/layaway -- list all plans
    // -----------------------------------------------------------------------
    r.add("GET", "/api/layaway", [](const HttpRequest& req) {
        std::string status = util::query_param(req.query, "status");
        std::string sql = SELECT_PLAN;
        std::vector<std::string> params;
        if (!status.empty()) {
            sql += "WHERE lp.status=? ";
            params.push_back(status);
        }
        sql += "ORDER BY lp.created_at DESC";
        Rows rows = Db::instance().query(sql, params);
        std::string j = "[";
        for (size_t i = 0; i < rows.size(); ++i) {
            if (i) j += ",";
            j += plan_to_json(rows[i]);
        }
        return HttpResponse{200, j + "]"};
    });

    // -----------------------------------------------------------------------
    // GET /api/layaway/:id
    // -----------------------------------------------------------------------
    r.add("GET", "/api/layaway/:id", [](const HttpRequest& req) {
        auto it = req.params.find("id");
        if (it == req.params.end()) return err(400, "missing id");
        Rows rows = Db::instance().query(SELECT_PLAN + "WHERE lp.id=?", {it->second});
        if (rows.empty()) return err(404, "not found");
        return HttpResponse{200, plan_to_json(rows[0])};
    });

    // -----------------------------------------------------------------------
    // POST /api/layaway -- create new layaway plan
    // -----------------------------------------------------------------------
    r.add("POST", "/api/layaway", [min_deposit_pct, max_duration_days](const HttpRequest& req) {
        nlohmann::json j;
        try { j = nlohmann::json::parse(req.body); }
        catch (...) { return err(400, "invalid JSON"); }

        std::string item_id       = std::to_string(j.value("item_id", 0));
        std::string customer_name = j.value("customer_name", "");
        double sale_price         = j.value("sale_price", 0.0);
        double deposit_amount     = j.value("deposit_amount", 0.0);
        int duration_days         = j.value("duration_days", 90);

        if (item_id == "0" || customer_name.empty() || sale_price <= 0)
            return err(400, "item_id, customer_name, and sale_price required");
        if (deposit_amount < sale_price * min_deposit_pct)
            return err(400, "deposit must be at least " +
                       std::to_string((int)(min_deposit_pct*100)) + "% of sale price");
        if (duration_days > max_duration_days)
            duration_days = max_duration_days;

        double balance_due = sale_price - deposit_amount;
        std::string due_date_expr = "date('now', '+" + std::to_string(duration_days) + " days')";

        std::string new_id = Db::instance().exec_id(   // v1.2.137 atomic id
            "INSERT INTO layaway_plans(item_id,customer_name,customer_email,customer_phone,"
            "sale_price,deposit_amount,balance_due,total_paid,duration_days,due_date,status,notes) "
            "VALUES(?,?,?,?,?,?,?,?,?," + due_date_expr + ",'active',?)",
            {item_id,
             customer_name,
             j.value("customer_email",""),
             j.value("customer_phone",""),
             fmt2(sale_price),
             fmt2(deposit_amount),
             fmt2(balance_due),
             fmt2(deposit_amount),
             std::to_string(duration_days),
             j.value("notes","")});

        if (new_id.empty()) return err(500, "insert failed");   // v1.2.137

        // Record the initial deposit as first payment
        Db::instance().exec(
            "INSERT INTO layaway_payments(plan_id,amount,payment_method,notes) VALUES(?,?,?,?)",
            {new_id, fmt2(deposit_amount),
             j.value("payment_method","cash"), "Initial deposit"});

        LOG_SYSTEM("Layaway plan created: #" + new_id + " for " + customer_name);
        return HttpResponse{201, "{\"ok\":true,\"id\":" + new_id + "}"};
    });

    // -----------------------------------------------------------------------
    // POST /api/layaway/:id/payment -- record a partial payment
    // -----------------------------------------------------------------------
    r.add("POST", "/api/layaway/:id/payment", [](const HttpRequest& req) {
        auto it = req.params.find("id");
        if (it == req.params.end()) return err(400, "missing id");

        nlohmann::json j;
        try { j = nlohmann::json::parse(req.body); }
        catch (...) { return err(400, "invalid JSON"); }

        double amount = j.value("amount", 0.0);
        if (amount <= 0) return err(400, "amount must be positive");

        // Get current plan
        Rows plan = Db::instance().query(
            "SELECT sale_price, total_paid, balance_due, status FROM layaway_plans WHERE id=?",
            {it->second});
        if (plan.empty()) return err(404, "plan not found");
        if (plan[0][3] != "active") return err(400, "plan is not active");

        double total_paid  = std::stod(plan[0][1]) + amount;
        double balance_due = std::stod(plan[0][0]) - total_paid;
        if (balance_due < 0) balance_due = 0;

        std::string new_status = (balance_due <= 0.01) ? "completed" : "active";
        std::string completed_at = (new_status == "completed") ?
            "datetime('now')" : "NULL";

        Db::instance().exec(
            "INSERT INTO layaway_payments(plan_id,amount,payment_method,receipt_ref,notes) "
            "VALUES(?,?,?,?,?)",
            {it->second, fmt2(amount),
             j.value("payment_method","cash"),
             j.value("receipt_ref",""),
             j.value("notes","")});

        Db::instance().exec(
            "UPDATE layaway_plans SET total_paid=?, balance_due=?, status=?,"
            " completed_at=CASE WHEN ?='completed' THEN datetime('now') ELSE completed_at END"
            " WHERE id=?",
            {fmt2(total_paid), fmt2(balance_due),
             new_status, new_status, it->second});

        if (new_status == "completed")
            LOG_SYSTEM("Layaway plan #" + it->second + " completed -- fully paid");

        return HttpResponse{200,
            "{\"ok\":true,\"total_paid\":" + fmt2(total_paid) +
            ",\"balance_due\":" + fmt2(balance_due) +
            ",\"status\":\"" + new_status + "\"}"};
    });

    // -----------------------------------------------------------------------
    // GET /api/layaway/:id/payments -- payment history for a plan
    // -----------------------------------------------------------------------
    r.add("GET", "/api/layaway/:id/payments", [](const HttpRequest& req) {
        auto it = req.params.find("id");
        if (it == req.params.end()) return err(400, "missing id");
        Rows rows = Db::instance().query(
            "SELECT id, amount, payment_method, receipt_ref, notes, paid_at "
            "FROM layaway_payments WHERE plan_id=? ORDER BY paid_at",
            {it->second});
        std::string out = "[";
        for (size_t i = 0; i < rows.size(); ++i) {
            if (i) out += ",";
            out += "{\"id\":" + rows[i][0] +
                   ",\"amount\":" + rows[i][1] +
                   ",\"payment_method\":\"" + je(rows[i][2]) + "\"" +
                   ",\"receipt_ref\":\"" + je(rows[i][3]) + "\"" +
                   ",\"notes\":\"" + je(rows[i][4]) + "\"" +
                   ",\"paid_at\":\"" + rows[i][5] + "\"}";
        }
        return HttpResponse{200, out + "]"};
    });

    // -----------------------------------------------------------------------
    // POST /api/layaway/:id/cancel -- cancel a plan
    // -----------------------------------------------------------------------
    r.add("POST", "/api/layaway/:id/cancel", [cancel_fee_pct](const HttpRequest& req) {
        auto it = req.params.find("id");
        if (it == req.params.end()) return err(400, "missing id");

        Rows plan = Db::instance().query(
            "SELECT total_paid, status FROM layaway_plans WHERE id=?", {it->second});
        if (plan.empty()) return err(404, "not found");
        if (plan[0][1] != "active") return err(400, "plan is not active");

        double total_paid   = std::stod(plan[0][0]);
        double cancel_fee   = total_paid * cancel_fee_pct;
        double refund_amount = total_paid - cancel_fee;

        Db::instance().exec(
            "UPDATE layaway_plans SET status='cancelled', cancelled_at=datetime('now') WHERE id=?",
            {it->second});

        LOG_SYSTEM("Layaway plan #" + it->second + " cancelled. Refund: $" + fmt2(refund_amount));
        return HttpResponse{200,
            "{\"ok\":true,\"cancel_fee\":" + fmt2(cancel_fee) +
            ",\"refund_amount\":" + fmt2(refund_amount) + "}"};
    });

    // -----------------------------------------------------------------------
    // DELETE /api/layaway/:id -- hard delete (admin only)
    // -----------------------------------------------------------------------
    r.add("DELETE", "/api/layaway/:id", [](const HttpRequest& req) {
        if (req.role != "admin") return err(403, "admin only");
        auto it = req.params.find("id");
        if (it == req.params.end()) return err(400, "missing id");
        Db::instance().exec("DELETE FROM layaway_payments WHERE plan_id=?", {it->second});
        Db::instance().exec("DELETE FROM layaway_plans WHERE id=?", {it->second});
        return HttpResponse{200, "{\"ok\":true}"};
    });

    // -----------------------------------------------------------------------
    // GET /api/layaway/summary -- counts by status and total balance due
    // -----------------------------------------------------------------------
    r.add("GET", "/api/layaway/summary", [](const HttpRequest&) {
        Rows rows = Db::instance().query(
            "SELECT status, COUNT(*), COALESCE(SUM(balance_due),0), COALESCE(SUM(total_paid),0) "
            "FROM layaway_plans GROUP BY status", {});
        std::string j = "{";
        double total_balance = 0;
        bool first = true;
        for (auto& row : rows) {
            if (!first) j += ",";
            first = false;
            double bal = std::stod(row[2]);
            total_balance += bal;
            j += "\"" + row[0] + "\":{\"count\":" + row[1] +
                 ",\"balance_due\":" + row[2] +
                 ",\"total_collected\":" + row[3] + "}";
        }
        j += ",\"total_balance_due\":" + fmt2(total_balance) + "}";
        return HttpResponse{200, j};
    });
}

} // namespace metis::antique
