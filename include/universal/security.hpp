#pragma once

#include <universal/registry.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <variant>

namespace universal::security {

/// Opaque within one issuing authority. No reserved value confers trust.
using Domain = std::array<std::uint8_t, 16>;

/// Owned structural identity only. Invalid native encodings return invalid_argument.
class Principal {
  public:
    [[nodiscard]] static Result<Principal> windows(Domain domain,
                                                   std::span<const std::uint8_t> sid);
    [[nodiscard]] static Result<Principal> linux_uid(Domain domain, std::uint64_t uid);
    bool operator==(const Principal&) const = default;

  private:
    using Sid = std::array<std::uint8_t, 68>;
    using Native = std::variant<Sid, std::uint32_t>;
    Principal(Domain domain, Native value) : domain_(domain), value_(value) {
    }
    Domain domain_;
    Native value_;
};

/// Borrowed during construction. Only removal of an explicit matching right is representable.
/// Invoke names a direct permission. Other categories use the DD005 request key, except
/// activation which names the factory (exact target, empty capability).
struct Removal {
    Access access;
    Selector target;
    std::string_view capability;
};

struct State;
class Context;
struct Boundary;

/// Pins the caller through one whole synchronous Registry operation, even after invalidation.
/// Only borrow caller() from a live, unmoved lease. Never retain the reference.
class Lease {
  public:
    Lease(Lease&&) noexcept;
    ~Lease();
    [[nodiscard]] const Caller& caller() const&;
    const Caller& caller() const&& = delete;

  private:
    friend class Context;
    Lease(std::shared_ptr<State>, std::size_t);
    std::shared_ptr<State> state_;
    std::size_t index_;
};

/// Unique host association. Destruction invalidates. Acquire and invalidate may race
/// while the handle remains stationary and alive. Invalidation never waits for leases.
class Context {
  public:
    Context(Context&&) noexcept;
    ~Context();
    void invalidate() const noexcept;
    /// Refuse invalidated contexts with permission_denied and saturation with resource_exhausted.
    [[nodiscard]] Result<Lease> acquire() const;

  private:
    friend struct Boundary;
    Context(std::shared_ptr<State>, std::size_t);
    std::shared_ptr<State> state_;
    std::size_t index_;
};

} // namespace universal::security
