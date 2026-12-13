#pragma once

#include "admission.hpp"

namespace enforcement_test {
enum class Phase {
    admission,
    acquire,
    linked,
    wait,
    woken,
    unlink,
    removed,
    activation,
    activated,
    invocation,
    invoked,
    record,
    copy,
    publication,
    drain,
    published
};
inline thread_local std::function<void(Phase)> hook;
inline thread_local bool success{}, projected{};
inline thread_local std::size_t visit_size{};
inline thread_local int damage{};

inline void point(Phase phase) {
    if (hook)
        hook(phase);
}

inline void observe(bool returned, bool transferred, std::size_t bytes) {
    success = returned;
    projected = transferred;
    visit_size = bytes;
}

inline void alter(universal::RegistryOptions& options, universal::detail::Admissions*& domain) {
    if (damage == 1)
        domain = nullptr;
    if (damage == 2)
        options.authority = {};
    if (damage == 4)
        options.authority.target<universal::detail::Adapter>()->state =
            std::make_shared<universal::detail::Admissions>();
    if (damage == 3)
        options.authority.target<universal::detail::Adapter>()->state.reset();
}
} // namespace enforcement_test
