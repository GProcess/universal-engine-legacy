#pragma once

#include "../registry/check.hpp"
#include "system_policy.hpp"

namespace universal::security {

// Simulated in-process evidence only. No issuer definition is linked into the library.
struct Simulation {
    static constexpr Facts complete{Source::simulated,    Fact::established,
                                    Fact::established,    Fact::established,
                                    Fact::not_applicable, Restrictions::preserved};
    static Evidence issue(std::uint32_t uid = 7, Facts facts = complete, Domain domain = {}) {
        return Evidence{Principal::linux_uid(domain, uid).value(), facts};
    }
};

} // namespace universal::security

namespace security_test {
using namespace registry_test;
using namespace universal::security;
using Sim = Simulation;
constexpr auto exact = system_scope;
constexpr auto os = SystemOsRead::id;
constexpr auto info = SystemInfoRead::id;
constexpr auto accepted = FactoryEffects::construction_only;

struct Counts {
    int made{}, reads{};
    bool fault{};
    Gate* gate{};
};

struct Model final : SystemProvider {
    Counts& calls;
    explicit Model(Counts& counts) : calls(counts) {
    }
    Result<OsInfo> read_os() override {
        ++calls.reads;
        if (calls.gate)
            calls.gate->block();
        if (calls.fault)
            return std::unexpected{
                Error{Code::unsupported, NativeError{NativeErrorDomain::posix_errno, 7}}};
        return OsInfo{"family", "name", "arch", {}};
    }
    Result<CpuInfo> read_cpu() override {
        ++calls.reads;
        return CpuInfo{4, {}, 2};
    }
    Result<MemoryInfo> read_memory() override {
        ++calls.reads;
        return MemoryInfo{100, 30, MemoryAvailabilityMethod::estimated_without_swapping};
    }
    Result<std::chrono::milliseconds> read_uptime() override {
        ++calls.reads;
        return 20ms;
    }
    Result<std::string> read_hostname() override {
        ++calls.reads;
        return std::string{"local"};
    }
};

inline auto factory(Counts& calls) {
    return [&calls]() -> Result<std::unique_ptr<SystemProvider>> {
        ++calls.made;
        return std::make_unique<Model>(calls);
    };
}
inline Plan baseline(Counts& calls) {
    return system_plan(factory(calls), accepted);
}

inline Composition assemble(Plan plan, std::initializer_list<Removal> remove = {}) {
    auto made = remove.size() ? Boundary::compose(Sim::issue(), std::move(plan), std::span{remove})
                              : Boundary::compose(Sim::issue(), std::move(plan));
    check(made.has_value());
    return std::move(*made);
}

struct Running {
    std::shared_ptr<State> state;
    Registry& registry;
    std::unique_ptr<Runtime> runtime;
    explicit Running(Composition c) : state(std::move(c.state)), registry(*c.registry) {
        Entries components;
        components.push_back({std::move(c.registry), Requirement::essential});
        runtime = create(std::move(components), {});
        check(runtime->start() == StartOutcome::running);
    }
    Context context(std::uint32_t uid = 7) {
        return Boundary::admit(state, Sim::issue(uid)).value();
    }
};

inline AccessRequest discover(const Caller& caller) {
    return {Access::discover, &caller, {}, {}, nullptr};
}
} // namespace security_test
