#pragma once
#include "types.hpp"
#include <string>
#include <mutex>

struct sqlite3;

namespace metis::antique {

class Db {
public:
    static Db& instance();
    bool open(const std::string& path);
    void create_schema();
    bool exec(const std::string& sql, const std::vector<std::string>& params = {});
    // v1.2.137 -- atomic insert-and-fetch-id. exec() releases mu_ on return, so
    // a following last_insert_id() call could observe another thread's INSERT.
    // exec_id() reads sqlite3_last_insert_rowid() while still holding the lock.
    // Returns "" if the statement failed.
    std::string exec_id(const std::string& sql, const std::vector<std::string>& params = {});
    Rows query(const std::string& sql, const std::vector<std::string>& params = {});
    std::string last_insert_id();
    bool backup(const std::string& dest_path);
    bool restore(const std::string& src_path);
    bool checkpoint();                // WAL checkpoint -- flush WAL to main db file
private:
    Db() = default;
    void run_migration(const std::string& sql);
    sqlite3*   db_ = nullptr;
    std::mutex mu_;
};

} // namespace metis::antique
