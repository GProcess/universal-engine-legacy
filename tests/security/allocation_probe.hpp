#pragma once

#include <cstddef>

namespace allocation_probe {
inline constinit thread_local std::size_t allocations{}, bytes{}, fail_size{};
} // namespace allocation_probe
