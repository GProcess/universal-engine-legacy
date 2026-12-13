#pragma once

#include <universal/system_provider.hpp>

#include <iosfwd>

namespace universal::cli {

int print_system_info(const Result<SystemInfo>& info, std::ostream& out, std::ostream& err);

} // namespace universal::cli
