#pragma once
#include "journal.hpp"
#include <universal/registry.hpp>

namespace universal::audit {
enum class Level : unsigned { trace, debug, info, warning, error, critical, off };
struct ControlResult {
    bool applied;
    std::expected<void, Error> audit;
};

// One secured visit. The trusted host supplies correlation IDs and retains the lease
// through destruction. Only control() can mutate the owning Runtime.
class Coordinator {
    Registry& registry_;
    Registry::Visit visit_;
    Journal& journal_;
    std::optional<Proof> proof_;

    std::expected<void, Error> consume(const Binding&, bool mutate) noexcept;

  public:
    [[nodiscard]] static bool enabled(Runtime&, Level) noexcept;
    // A missing level selects shutdown. Audit delivery can fail after acceptance.
    [[nodiscard]] ControlResult control(Id request, Id context, Id policy,
                                        std::optional<Level>) noexcept;
    Coordinator(Registry&, const Caller&, Journal&) noexcept;
    [[nodiscard]] std::expected<void, Error> prepare(Binding) noexcept;
    [[nodiscard]] std::expected<void, Error> commit(const Binding&) noexcept;
    [[nodiscard]] std::expected<void, Error> abort(Reason) noexcept;
    [[nodiscard]] std::expected<void, Error> finish(Outcome,
                                                    std::optional<Reason> reason = {}) noexcept;
};
} // namespace universal::audit
