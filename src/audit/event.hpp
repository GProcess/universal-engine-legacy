#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <variant>

namespace universal::audit {
using Id = std::uint64_t;
using Token = std::array<char, 32>;
inline constexpr Id max_utc_us = 253402300799999999ULL;

enum class Operation { os, cpu, memory, uptime, hostname, info, logging, shutdown };
[[nodiscard]] std::optional<Operation> identify(std::string_view name) noexcept;
enum class Reason {
    invalid,
    expired,
    revoked,
    denied,
    uncertain,
    unavailable,
    capacity,
    timeout,
    cancelled,
    integrity,
    internal
};
enum class Outcome { succeeded, failed, cancelled, indeterminate };
enum class State { running, stopped, failed };

struct Authenticated {
    Id request{};
    Id context{};
};
struct Rejected {
    Id request{};
    Reason reason{};
};
struct Invalidated {
    Id context{};
    Reason reason{};
};
struct Denied {
    Id request{};
    std::optional<Id> context{};
    std::optional<Operation> op{};
    Reason reason{};
};
struct Uncertain {
    Id request{};
    std::optional<Id> context{};
    std::optional<Operation> op{};
    Reason reason{};
};
struct Failure {
    Id request{};
    std::optional<Operation> op{};
    Reason reason{};
};
struct Loaded {
    Id policy{};
    std::optional<Id> request{};
};
struct PolicyRejected {
    std::optional<Id> request{};
    Reason reason{};
};
struct Intent {
    Id request{};
    Id attempt{};
    Id context{};
    Id policy{};
    Operation op{};
    std::optional<Id> target{};
};
struct Committed {
    Id attempt{};
};
struct Completed {
    Id attempt{};
    Outcome outcome{};
    std::optional<Reason> reason{};
};
struct Aborted {
    Id attempt{};
    Reason reason{};
};
struct Read {
    Id request{};
    Id context{};
    Operation op{};
    std::optional<Id> target{};
};
struct Quarantined {
    Id provider{};
    Reason reason{};
    std::optional<Id> attempt{};
};
struct Started {
    State state{};
};
struct Stopped {
    State state{};
    std::optional<Reason> reason{};
};
struct Degraded {
    Reason reason{};
    Id lost{};
};
struct Recovered {
    Id lost{};
};
struct Suppressed {
    Id count{};
    Reason reason{};
    std::optional<Id> source{};
};
struct RetentionApplied {
    Id first{};
    Id last{};
    Id count{};
};

using Payload =
    std::variant<Authenticated, Rejected, Invalidated, Denied, Uncertain, Failure, Loaded,
                 PolicyRejected, Intent, Committed, Completed, Aborted, Read, Quarantined, Started,
                 Stopped, Degraded, Recovered, Suppressed, RetentionApplied>;

struct Event {
    Token instance{}, run{};
    Id seq{}, utc_us{}, mono_us{};
    Payload payload{};
};
} // namespace universal::audit
