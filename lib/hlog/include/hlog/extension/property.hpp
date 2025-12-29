#pragma once

namespace hlog {

/*
 * prop_master_swi: set debug transfer to release level
 * prop_single_swi: set debug infor open in debug level
 * return:
 *   0. debug Level
 *   1. release Level
 *   2. debug transfer release level
 */
int set_level_with_prop(const char *prop_master_swi, const char *prop_single_swi);

}  // namespace hlog