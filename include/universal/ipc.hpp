#pragma once

#include <chrono>
#include <expected>
#include <stop_token>
#include <string_view>

namespace universal::ipc {
enum class Error { unavailable, denied, timeout, cancelled, transport, protocol };
using Deadline = std::chrono::steady_clock::time_point;

/// Serve one connection and one hello, then close. The instance is 1-32 lowercase ASCII
/// letters or digits. Use one owner per instance. Optional synchronous ready callback must
/// return promptly. The steady deadline (capped at five seconds) includes accept and I/O.
/// Both calls own their handles, borrow inputs only until return and never retry a session.
/// Independent instances can run concurrently. Cancellation does not retract sent bytes.
std::expected<void, Error> serve(std::string_view instance, Deadline deadline,
                                 std::stop_token stop = {}, void (*ready)() noexcept = nullptr) noexcept;

/// Hold one endpoint until cancellation. Serve sequential, independently verified
/// connections with five seconds each. Same instance and callback rules as serve.
/// Peer failures close only that connection. Listener failures end the call.
/// Requires a stoppable token. Cancellation returns Error::cancelled after cleanup.
std::expected<void, Error> serve_until_stopped(std::string_view instance, std::stop_token stop,
                                              void (*ready)() noexcept = nullptr) noexcept;

/// Verify the local owner and exchange one hello. Returns only version 1 on success.
/// Same instance and timing rules as serve. Failure grants no rights.
std::expected<unsigned, Error> hello(std::string_view instance, Deadline deadline,
                                     std::stop_token stop = {}) noexcept;
} // namespace universal::ipc
