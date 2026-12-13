#pragma once

// Optional composition adapter. Only hosts of SystemRegistry need its definitions.
#include "security_internal.hpp"
#include <algorithm>
#include <universal/system_registry.hpp>

namespace universal::security {

inline constexpr Selector system_scope{"system.native", "default"};
inline constexpr std::array system_reads{SystemOsRead::id,       SystemCpuRead::id,
                                         SystemMemoryRead::id,   SystemUptimeRead::id,
                                         SystemHostnameRead::id, SystemInfoRead::id};

/// Trusted assembly may allocate. Explicitly review the supplied factory at the call site.
/// The canonical contracts remain the source of DD005 metadata. Pin the reviewed semantics
/// separately so a source revision cannot silently expand rights.
inline Plan system_plan(std::function<Result<std::unique_ptr<SystemProvider>>()> factory,
                        FactoryEffects review) {
    Plan plan{system_contracts(),
              {},
              {},
              {{Access::discover, {}, {}}, {Access::activate, system_scope, {}}}};
    plan.providers.emplace_back(system_provider(std::move(factory)), system_provider({}), review);
    const auto include = [&]<class C, class Output>(std::string_view id) {
        static_assert(C::version == ContractVersion{0, 1, 0});
        static_assert(std::same_as<typename C::Input, NoInput> &&
                      std::same_as<typename C::Output, Output>);
        const auto req = C::requirements();
        constexpr bool aggregate = std::same_as<C, SystemInfoRead>;
        const auto count = aggregate ? system_reads.size() : 1u;
        if (C::id != id || req.kind != OperationKind::read || req.effects.size() != count ||
            req.permissions.size() != count || req.members.size() != count - 1)
            return;
        for (auto read : system_reads) {
            if (!aggregate && read != id)
                continue;
            if (std::ranges::count(req.effects, read) != 1 ||
                std::ranges::count(req.permissions, read) != 1)
                return;
            if (read != id && std::ranges::count_if(req.members, [&](const auto& m) {
                                  return m.id == read && m.version == C::version;
                              }) != 1)
                return;
        }
        plan.expected.push_back(Contract::define<C>());
        for (auto category : {Access::inspect, Access::invoke, Access::disclose_codes})
            plan.baseline.push_back({category, system_scope, id});
        plan.baseline.push_back({Access::resolve_scope, {}, id});
        plan.baseline.push_back({Access::resolve_scope, {"system.native"}, id});
    };
    include.operator()<SystemOsRead, OsInfo>("system.os.read");
    include.operator()<SystemCpuRead, CpuInfo>("system.cpu.read");
    include.operator()<SystemMemoryRead, MemoryInfo>("system.memory.read");
    include.operator()<SystemUptimeRead, std::chrono::milliseconds>("system.uptime.read");
    include.operator()<SystemHostnameRead, std::string>("system.hostname.read");
    include.operator()<SystemInfoRead, SystemInfo>("system.info.read");
    if (plan.expected.size() != system_reads.size())
        plan.expected.clear();
    return plan;
}

} // namespace universal::security
