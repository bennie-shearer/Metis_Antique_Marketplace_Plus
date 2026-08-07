#pragma once
#include "router.hpp"
#include "pson.hpp"
namespace metis::antique {
void register_sales_routes(Router& r, const Pson& cfg);
void register_sales_edit_routes(Router& r);
} // namespace metis::antique
