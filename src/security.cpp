#include "security_internal.hpp"

#include <algorithm>
#include <limits>

namespace universal::security {

Result<Principal> Principal::windows(Domain domain, std::span<const std::uint8_t> sid) {
    if (sid.size() < 8 || sid[0] != 1 || sid[1] > 15 || sid.size() != 8u + 4u * sid[1])
        return fail(ErrorCode::invalid_argument);
    Sid value{};
    std::ranges::copy(sid, value.begin());
    return Principal{domain, value};
}

Result<Principal> Principal::linux_uid(Domain domain, std::uint64_t uid) {
    if (uid >= std::numeric_limits<std::uint32_t>::max())
        return fail(ErrorCode::invalid_argument);
    return Principal{domain, static_cast<std::uint32_t>(uid)};
}

bool Evidence::eligible() const {
    return (facts_.source == Source::simulated || facts_.source == Source::process) &&
           facts_.identity == Fact::established &&
           facts_.domain == Fact::established && facts_.restrictions == Fact::established &&
           facts_.outcome == Restrictions::preserved && facts_.transport == Fact::not_applicable;
}

Result<Context> Boundary::admit(const std::shared_ptr<State>& state, const Evidence& proof) try {
    if (!state || !proof.eligible() || proof.facts_.source == Source::process)
        return fail(ErrorCode::permission_denied);
    std::lock_guard lock{state->mutex};
    for (std::size_t i = 0; i < contexts; ++i) {
        if (!state->slots[i]) {
            // Fixed storage and nonthrowing handle transfer. No allocation after reservation.
            auto& entry = state->slots[i].emplace(proof, state->policy.owner);
            if (entry.owner)
                entry.controls = state->controls;
            state->associations[i] = &*state->slots[i];
            return Context{state, i};
        }
    }
    return fail(ErrorCode::resource_exhausted);
} catch (...) {
    return fail(ErrorCode::internal_error);
}

Context::Context(std::shared_ptr<State> state, std::size_t index)
    : state_(std::move(state)), index_(index) {
}
Context::Context(Context&&) noexcept = default;

Context::~Context() {
    if (!state_)
        return;
    std::lock_guard lock{state_->mutex};
    auto& slot = state_->slots[index_];
    slot->invalidate();
    slot->owned = false;
    state_->reclaim(index_);
}

void Context::invalidate() const noexcept {
    if (state_) {
        std::lock_guard lock{state_->mutex};
        state_->slots[index_]->invalidate();
    }
}

Result<Lease> Context::acquire() const try {
    if (!state_)
        return fail(ErrorCode::invalid_state);
    std::lock_guard lock{state_->mutex};
    auto& entry = *state_->slots[index_];
    if (!entry.valid)
        return fail(ErrorCode::permission_denied);
    if (entry.leases == Entry::max_leases)
        return fail(ErrorCode::resource_exhausted);
    ++entry.leases;
    return Lease{state_, index_};
} catch (...) {
    return fail(ErrorCode::internal_error);
}

Lease::Lease(std::shared_ptr<State> state, std::size_t index)
    : state_(std::move(state)), index_(index) {
}
Lease::Lease(Lease&&) noexcept = default;

Lease::~Lease() {
    if (!state_)
        return;
    std::lock_guard lock{state_->mutex};
    auto& slot = state_->slots[index_];
    --slot->leases;
    state_->reclaim(index_);
}

const Caller& Lease::caller() const& {
    return state_->slots[index_]->caller;
}

Reason State::evaluate(const AccessRequest& request) noexcept try {
    if (request.access == Access::startup)
        return policy.evaluate(request);
    if (!request.caller)
        return Reason::unassociated;
    // The validity check orders this evaluation against invalidation. The immutable
    // policy needs no lock. A previously permitted decision cannot pin future effects.
    bool associated = false;
    {
        std::lock_guard lock{mutex};
        for (const auto& slot : slots) {
            if (!slot || &slot->caller != request.caller)
                continue;
            if (!slot->valid)
                return Reason::invalidated;
            if (!slot->leases)
                return Reason::unassociated;
            if (!slot->owner)
                return Reason::non_owner;
            associated = true;
            break;
        }
    }
    return associated ? policy.evaluate(request) : Reason::unassociated;
} catch (...) {
    return Reason::fault;
}

Decision State::decide(const AccessRequest& request) noexcept {
    const auto reason = evaluate(request);
    if (reason == Reason::fault)
        return Decision::uncertain;
    return reason == Reason::permitted ? Decision::allow : Decision::deny;
}

} // namespace universal::security
