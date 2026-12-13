#pragma once
#include "journal.hpp"
#include <universal/registry.hpp>

namespace universal::audit {
// One inert visit. Retain the same live lease until destruction. No authority is issued here.
class Coordinator {
    Registry& registry_;
    Registry::Visit visit_;
    Journal& journal_;
    std::optional<Proof> proof_;

  public:
    Coordinator(Registry&, const Caller&, Journal&) noexcept;
    [[nodiscard]] std::expected<void, Error> prepare(Binding) noexcept;
    [[nodiscard]] std::expected<void, Error> commit(const Binding&) noexcept;
    [[nodiscard]] std::expected<void, Error> abort(Reason) noexcept;
    [[nodiscard]] std::expected<void, Error> finish(Outcome,
                                                    std::optional<Reason> reason = {}) noexcept;
};
} // namespace universal::audit
