#pragma once

#include <universal/runtime.hpp>

namespace universal::cli {
int daemon(int argc, char** argv);

// Process-exclusive, one-shot foreground receiver. Install before creating threads.
// Keep native handling active until process exit, including through cleanup.
[[nodiscard]] bool install_controls() noexcept;
// Run on a dedicated thread. A broken wait also requests a safety stop.
[[nodiscard]] bool receive_stop(Runtime&) noexcept;
// Release the receiver when another path has already closed admission.
void wake_receiver() noexcept;
} // namespace universal::cli
