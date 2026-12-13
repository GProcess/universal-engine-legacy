#pragma once

#include <universal/registry.hpp>

#include <array>
#include <atomic>

namespace universal::detail {

struct Event {
    std::atomic<bool> ready{};
    Event *context_next{}, *instance_next{};

    void signal() noexcept {
        ready.store(true);
        ready.notify_one();
    }
};

// The live lease pins this base subobject of the actual evidence entry.
struct Association {
    Caller caller;
    bool valid{true};
    bool owner{};
    std::uint32_t leases{};
    std::size_t requests{};
    Event* waiters{};

    void invalidate() noexcept {
        if (!valid)
            return;
        valid = false;
        for (auto* event = waiters; event; event = event->context_next)
            event->signal();
    }
};

struct Admissions {
    static constexpr std::size_t capacity = 64, calls = 256, per_context = 16;
    std::mutex mutex;
    std::array<Association*, capacity> associations{};
};

// Only the composition reviewer can install this adapter in coordinated mode.
struct Adapter {
    std::shared_ptr<Admissions> state;
    Decision (*evaluate)(Admissions&, const AccessRequest&) noexcept;

    Decision operator()(const AccessRequest& request) const noexcept {
        return evaluate(*state, request);
    }
};
} // namespace universal::detail
