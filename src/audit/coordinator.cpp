#include "coordinator.hpp"
#include "../admission.hpp"

namespace universal::audit {
Coordinator::Coordinator(Registry& registry, const Caller& caller, Journal& journal) noexcept
    : registry_(registry), visit_(*registry.data_, caller), journal_(journal) {
}

std::expected<void, Error> Coordinator::prepare(Binding binding) noexcept {
    if (proof_ || !visit_.entered || !visit_.context)
        return std::unexpected(Error::unavailable);
    auto ready = journal_.prepare_bound(binding, visit_.context, &registry_);
    if (!ready)
        return std::unexpected(ready.error());
    proof_.emplace(std::move(*ready));
    return {};
}

std::expected<void, Error> Coordinator::commit(const Binding& binding) noexcept {
    if (!proof_ || !proof_->owner_)
        return std::unexpected(Error::unavailable);
    std::lock_guard registry(visit_.registry_mutex());
    std::lock_guard security(visit_.security_mutex());
    std::lock_guard admission(journal_.admission_);
    auto& slot = journal_.slots_[proof_->slot_];
    if (!visit_.context->valid || !visit_.context->leases || !visit_.context->owner ||
        slot.association != visit_.context || slot.registry != &registry_ ||
        slot.binding != binding || slot.attempt != proof_->attempt_ || slot.consumed ||
        slot.pending || journal_.state_.health != Health::healthy ||
        proof_->generation_ != journal_.generation_)
        return std::unexpected(Error::unavailable);
    // Runtime admission orders the inert effect against stop. A post-check also
    // rejects expiry while waiting for Runtime, before any effect is possible.
    const auto utc = journal_.time_.utc();
    if (!utc || *utc < journal_.latest_utc_ || *utc > max_utc_us) {
        journal_.lose();
        return std::unexpected(Error::clock);
    }
    if (*utc - journal_.oldest_utc_ >= retention_us) {
        slot.pending = Reason::expired;
        return std::unexpected(Error::expired);
    }
    if (!registry_.commit_action())
        return std::unexpected(Error::unavailable);
    const auto now = journal_.time_.now();
    if (now < slot.start || now - slot.start >= lifetime) {
        slot.pending = Reason::expired;
        return std::unexpected(Error::expired);
    }
    slot.consumed = true;
    return {};
}
std::expected<void, Error> Coordinator::abort(Reason reason) noexcept {
    if (!proof_)
        return std::unexpected(Error::unavailable);
    return proof_->abort(reason);
}
std::expected<void, Error> Coordinator::finish(Outcome outcome,
                                               std::optional<Reason> reason) noexcept {
    if (!proof_)
        return std::unexpected(Error::unavailable);
    return proof_->finish(outcome, reason);
}
} // namespace universal::audit
