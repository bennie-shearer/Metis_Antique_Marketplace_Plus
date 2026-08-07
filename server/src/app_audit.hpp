#pragma once
#include "router.hpp"
#include "pson.hpp"
namespace metis::antique {
void register_audit_routes(Router& r, const Pson& cfg);
// Returns HMAC-SHA256 hex of message using key
std::string audit_hmac(const std::string& key, const std::string& message);
// v1.2.139 -- false when built without OpenSSL; signing is then unavailable
bool audit_signing_available();
} // namespace metis::antique
