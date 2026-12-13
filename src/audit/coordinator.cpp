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
    return consume(binding, false);
}

bool Coordinator::enabled(Runtime& runtime, Level level) noexcept {
    std::lock_guard lock(runtime.mutex_);
    return level < Level::off && static_cast<unsigned>(level) >= runtime.logging_level_;
}

ControlResult Coordinator::control(Id request, Id context, Id policy,
                                   std::optional<Level> level) noexcept {
    const auto op = level ? Operation::logging : Operation::shutdown;
    const auto* entry = visit_.context;
    if (!entry || (level ? !entry->controls.set_logging : !entry->controls.shutdown) ||
        (level && *level > Level::off)) {
        return {false, journal_.record(context, Denied{request, context, op, Reason::denied})};
    }
    const Binding binding{request, context, policy, op, {},
                          level ? static_cast<unsigned>(*level) : 0u, level ? 1u : 2u};
    if (auto result = prepare(binding); !result)
        return {false, result};
    if (auto result = consume(binding, true); !result)
        return {false, abort(reason_for(result.error()))};
    return {true, finish(Outcome::succeeded)};
}

std::expected<void, Error> Coordinator::consume(const Binding& binding, bool mutate) noexcept {
    if (!proof_ || !proof_->owner_)
        return std::unexpected(Error::unavailable);
    std::unique_lock registry(visit_.registry_mutex());
    std::unique_lock security(visit_.security_mutex());
    std::unique_lock admission(journal_.admission_);
    auto& slot = journal_.slots_[proof_->slot_];
    if (!visit_.context->valid || !visit_.context->leases || !visit_.context->owner ||
        slot.association != visit_.context || slot.registry != &registry_ ||
        slot.binding != binding || slot.attempt != proof_->attempt_ || slot.consumed ||
        slot.pending || journal_.state_.health != Health::healthy ||
        proof_->generation_ != journal_.generation_)
        return std::unexpected(Error::unavailable);
    // The visit pins the attached Runtime. Check both clocks after the last lock.
    auto& runtime = *registry_.owner_;
    std::unique_lock lifecycle(runtime.mutex_);
    const auto rights = visit_.context->controls;
    if (runtime.state_ != RuntimeState::running ||
        (mutate && !(binding.operation == Operation::logging ? rights.set_logging
                                                             : rights.shutdown)))
        return std::unexpected(Error::unavailable);
    const auto utc = journal_.time_.utc();
    if (!utc || *utc < journal_.latest_utc_ || *utc > max_utc_us) {
        journal_.lose();
        return std::unexpected(Error::clock);
    }
    if (*utc - journal_.oldest_utc_ >= retention_us) {
        slot.pending = Reason::expired;
        return std::unexpected(Error::expired);
    }
    const auto now = journal_.time_.now();
    if (now < slot.start || now - slot.start >= lifetime) {
        slot.pending = Reason::expired;
        return std::unexpected(Error::expired);
    }
    slot.consumed = true;
    if (mutate && binding.operation == Operation::logging) {
        runtime.logging_level_ = static_cast<unsigned>(binding.parameters);
    } else if (mutate) {
        runtime.accept_stop();
        lifecycle.unlock();
        admission.unlock();
        security.unlock();
        registry.unlock();
        runtime.dispatch_stop(lifecycle);
    }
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
