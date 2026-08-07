#pragma once
#include "router.hpp"
#include "pson.hpp"
namespace metis::antique {
// zip_rates: separate Pson for zip_rates.pson (NOT config.pson)
// cfg: read-only tax defaults from config.pson
void register_tax_routes(Router& r, Pson& zip_rates, const Pson& cfg);
} // namespace metis::antique
