#pragma once

#include <universal/security.hpp>

#include <mutex>

namespace universal::security {

constexpr std::size_t contexts = 64, grants = 256, reductions = 256, contracts = 256,
                      bindings = 256, entries = 256, per_list = 16, nested = 4096,
                      text_bytes = 1048576;

inline bool charge(std::size_t& used, std::size_t amount, std::size_t limit) {
    if (used > limit || amount > limit - used)
        return false;
    used += amount;
    return true;
}

inline auto fail(ErrorCode code) {
    return std::unexpected{Error{code}};
}

enum class Fact { unknown, established, not_applicable };
enum class Source { unknown, simulated };
enum class Restrictions { unknown, preserved, incompatible };
struct Facts {
    Source source{};
    Fact identity{}, domain{}, restrictions{}, transport{};
    Restrictions outcome{};
};

/// Only the test translation units define Simulation. There is no native issuer yet.
class Evidence {
  public:
    bool eligible() const;
    const Principal& principal() const {
        return principal_;
    }

  private:
    friend struct Simulation;
    Evidence(Principal value, Facts facts) : principal_(value), facts_(facts) {
    }
    Principal principal_;
    Facts facts_;
};

struct Entry {
    explicit Entry(Evidence proof) : evidence(proof) {
    }
    Entry(const Entry&) = delete;
    Entry& operator=(const Entry&) = delete;
    Caller caller;
    const Evidence evidence;
    bool valid{true};
    // Leave room for all context handles and host/Registry references even with
    // a signed 32-bit shared ownership count on the target implementations.
    static constexpr auto max_leases = INT32_MAX / (contexts + 1);
    std::uint32_t leases{};
    bool owned{true};
};

struct Right {
    Access access;
    std::string provider, instance, capability;
    bool enabled{true}, bound{};
    bool matches(Access category, Selector target, std::string_view id) const;
};

enum class Reason { permitted, malformed, unassociated, invalidated, non_owner, restricted, fault };

struct Policy {
    Principal owner;
    std::vector<Descriptor> reviewed;
    std::vector<Right> rights;
    std::size_t bytes{};
    Reason evaluate(const AccessRequest&) const;
    bool has(Access, Selector, std::string_view) const;
    bool visible(Selector, std::string_view) const;
};

struct State {
    explicit State(Policy&& value) : policy(std::move(value)) {
    }
    const Policy policy;
    std::mutex mutex;
    std::array<std::optional<Entry>, contexts> slots;
    Reason evaluate(const AccessRequest&) noexcept;
    Decision decide(const AccessRequest&) noexcept;
};

/// The trusted reviewer seals the actual factory with its reviewed binding template.
/// This slice admits only factories reviewed to construct without collection.
enum class FactoryEffects { unknown, construction_only };
class Acquisition {
  public:
    Acquisition(Provider actual, Provider expected, FactoryEffects review)
        : actual_(std::move(actual)), expected_(std::move(expected)), review_(review) {
    }

  private:
    friend struct Boundary;
    Provider actual_, expected_;
    FactoryEffects review_;
};

struct Plan {
    std::vector<Contract> actual, expected;
    std::vector<Acquisition> providers;
    std::vector<Removal> baseline;
};

struct Composition {
    std::shared_ptr<State> state;
    std::unique_ptr<Registry> registry;
};

struct Boundary {
    static Result<Context> admit(const std::shared_ptr<State>&, const Evidence&);
    static Result<Composition> compose(const Evidence&, Plan&&,
                                       std::optional<std::span<const Removal>> = {});
};

} // namespace universal::security
