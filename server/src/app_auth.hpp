#pragma once
#include "router.hpp"
#include "pson.hpp"
#include <string>

namespace metis::antique {

void register_auth_routes(Router& r, const Pson& cfg);
bool session_valid(const std::string& token, std::string& user_id);
std::string user_role(const std::string& user_id);
std::string make_token();   // v1.2.138 -- 64 hex chars from the platform CSPRNG, "" on failure

} // namespace metis::antique
