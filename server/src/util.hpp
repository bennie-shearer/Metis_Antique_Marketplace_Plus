#pragma once
#include <string>
#include <map>

// nlohmann/json -- bundled in third_party/json/json.hpp
// Include via: #include "json.hpp"  (CMake adds third_party/json to include path)

namespace metis::antique::util {

std::string exe_dir();
std::string resolve_exe_relative(const std::string& rel);
std::string url_decode(const std::string& s);
std::string json_escape(const std::string& s);
std::string html_escape(const std::string& s);
std::string now_iso();
std::string today_iso();
long        file_size(const std::string& path);
std::string query_param(const std::string& query, const std::string& key);

// v1.2.136 -- non-throwing numeric conversions.
// std::stoi/stod/stoll throw std::invalid_argument or std::out_of_range on
// malformed input. Those exceptions escaped the thread-pool worker and killed
// the process, so any request carrying a non-numeric page/limit/Content-Length
// was a remote crash. These return `def` instead of throwing.
int         to_int(const std::string& s, int def = 0);
long long   to_ll(const std::string& s, long long def = 0);
double      to_double(const std::string& s, double def = 0.0);

} // namespace metis::antique::util
