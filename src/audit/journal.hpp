#pragma once
#include "codec.hpp"
#include <chrono>
#include <expected>
#include <mutex>

namespace universal::audit {
inline constexpr std::size_t segment_bytes = 4 * 1024 * 1024, segment_count = 4,
                             health_bytes = 64 * 1024;
inline constexpr Id retention_us = 30ULL * 86400 * 1000000;
inline constexpr auto lifetime = std::chrono::seconds(30);
using Clock = std::chrono::steady_clock;
enum class Error {
    unavailable,
    saturated,
    expired,
    corrupt,
    incomplete,
    io,
    codec,
    clock,
    unresolved,
    interrupted
};
[[nodiscard]] constexpr Reason reason_for(Error error) noexcept {
    switch (error) {
    case Error::unavailable:
    case Error::io:
        return Reason::unavailable;
    case Error::saturated:
        return Reason::capacity;
    case Error::expired:
        return Reason::expired;
    case Error::corrupt:
    case Error::interrupted:
        return Reason::integrity;
    case Error::incomplete:
    case Error::unresolved:
    case Error::clock:
        return Reason::uncertain;
    case Error::codec:
        return Reason::internal;
    }
    return Reason::internal;
}
enum class Health { cold, healthy, degraded, closed };

struct Inventory {
    std::size_t used{}, count{1};
    Id first{1};
    std::optional<Id> oldest;
    Id latest{};
};

// Exclusively borrowed by one journal. Only its serialized writer enters these operations.
struct Store {
    virtual std::expected<Inventory, Error> recover(Codec&, const Token&) noexcept = 0;
    virtual bool append_and_sync(std::string_view line, Id utc) noexcept = 0;
    virtual std::expected<Inventory, Error> rotate(bool retire) noexcept = 0;
    virtual ~Store() = default;
};

// These are exact bounded host values. Parameters and effects never enter the codec.
struct Binding {
    Id request, context, policy;
    Operation operation;
    std::optional<Id> target;
    Id parameters, effects;
    bool operator==(const Binding&) const = default;
};
struct Status {
    Health health{};
    std::size_t calls{}, sources{}, pins{}, reserved{}, used{};
    Id losses{}, synchronized{};
};
struct TimeSource {
    // Optional borrowed deterministic readings. Never dispatch callbacks under admission locks.
    const Clock::time_point* tick{};
    const std::optional<Id>* wall{};
    Clock::time_point now() const noexcept;
    std::optional<Id> utc() const noexcept;
};

class Journal;
class Coordinator;
class Proof {
    friend class Journal;
    friend class Coordinator;
    Journal* owner_;
    std::size_t slot_;
    Id attempt_, generation_;
    Proof(Journal&, std::size_t, Id, Id) noexcept;

  public:
    Proof(Proof&&) noexcept;
    Proof(const Proof&) = delete;
    ~Proof();
    [[nodiscard]] std::expected<void, Error> finish(Outcome,
                                                    std::optional<Reason> reason = {}) noexcept;
    [[nodiscard]] std::expected<void, Error> abort(Reason) noexcept;
};

class Journal {
    friend class Proof;
    friend class Coordinator;
    struct Slot {
        Id attempt{};
        Binding binding{};
        Clock::time_point start{};
        const void* association{};
        const void* registry{};
        bool consumed{};
        std::optional<Reason> pending;
    };
    struct Call {
        Journal& journal;
        std::optional<Error> refusal;
        explicit Call(Journal&, bool required = false) noexcept;
        Call(const Call&) = delete;
        ~Call();
    };
    Store& store_;
    TimeSource time_;
    Clock::time_point origin_{};
    Token instance_, run_{};
    std::mutex admission_, writer_;
    Status state_;
    Codec codec_;
    Inventory inventory_;
    std::array<Slot, 64> slots_{};
    std::array<Id, 64> sources_{};
    Id next_{}, sequence_{}, generation_{1}, mono_{};
    Id oldest_utc_{}, latest_utc_{};
    bool started_{};
    std::expected<void, Error> initialize(bool restoring) noexcept;

    void discard_invalidated() noexcept;
    void release(Slot&) noexcept;
    void expire(Clock::time_point) noexcept;
    void count_loss() noexcept;
    void lose() noexcept;
    std::unexpected<Error> failure(Error) noexcept;
    std::expected<void, Error> write(Payload) noexcept;
    std::expected<void, Error> maintain(std::size_t, bool force = false) noexcept;
    std::expected<void, Error> drain() noexcept;
    std::expected<Proof, Error> prepare_bound(Binding, const void*, const void*) noexcept;

  public:
    explicit Journal(Store& store, Token instance, TimeSource time = {},
                     std::size_t capacity = Codec::pool_bytes) noexcept;
    [[nodiscard]] std::expected<void, Error> start() noexcept;
    [[nodiscard]] std::expected<void, Error> restore() noexcept;
    [[nodiscard]] std::expected<Proof, Error> prepare(Binding binding) noexcept;
    [[nodiscard]] std::expected<void, Error> record(Id source, Payload) noexcept;
    [[nodiscard]] std::expected<void, Error> rotate() noexcept;
    [[nodiscard]] std::expected<void, Error> reconcile() noexcept;
    // After the first synchronized event, wake by the oldest record's UTC expiry.
    [[nodiscard]] Id next_expiry() noexcept {
        std::lock_guard lock(admission_);
        return oldest_utc_ + retention_us;
    }
    [[nodiscard]] Status status() noexcept;
    void close() noexcept;
};
} // namespace universal::audit
