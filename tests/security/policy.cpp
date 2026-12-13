#include "check.hpp"

namespace {
using namespace security_test;
constexpr auto denied = Code::permission_denied;

void owner_matrix() {
    Counts calls;
    Running host{assemble(baseline(calls))};
    auto owner = host.context();
    auto other_client = host.context(8);
    auto pin = owner.acquire().value();
    auto refused = other_client.acquire().value();
    auto& registry = host.registry;
    const auto& caller = pin.caller();
    check(registry.list(caller)->size() == 6);
    check_error(registry.list(refused.caller()), denied);
    for (auto id : system_reads) {
        auto row = registry.describe(caller, id, {"system.native"}).value();
        for (auto category :
             {Access::activate, Access::inspect, Access::invoke, Access::disclose_codes}) {
            check(host.state->decide({category, &refused.caller(), exact, id, &row.contract}) ==
                  Decision::deny);
            check(host.state->decide({category, &caller, exact, id, &row.contract}) ==
                  Decision::allow);
        }
        check_error(registry.describe(refused.caller(), id, exact), denied);
    }
    const auto reads = [&]<class C>() {
        const auto before = calls;
        check_error(registry.invoke<C>(refused.caller(), exact), denied);
        check_error(registry.invoke<C>(user), denied);
        check(calls.reads == before.reads && calls.made == before.made);
        check(registry.invoke<C>(caller).has_value());
    };
    check(!calls.made && !calls.reads);
    reads.operator()<SystemOsRead>();
    reads.operator()<SystemCpuRead>();
    reads.operator()<SystemMemoryRead>();
    reads.operator()<SystemUptimeRead>();
    reads.operator()<SystemHostnameRead>();
    check(calls.made == 1 && calls.reads == 5);
    reads.operator()<SystemInfoRead>();
    check(calls.reads == 10 && calls.made == 1);
}

void reductions_and_effects() {
    for (auto id : system_reads) {
        Counts calls;
        Running host{assemble(baseline(calls), {{Access::invoke, exact, id}})};
        auto context = host.context();
        auto pin = context.acquire().value();
        check(host.registry.list(pin.caller())->size() == 6);
        check_error(host.registry.invoke<SystemInfoRead>(pin.caller()), denied);
        check(!calls.reads && !calls.made);
    }
    Counts calls;
    Running inactive{assemble(baseline(calls), {{Access::activate, exact, {}}})};
    auto context = inactive.context();
    auto pin = context.acquire().value();
    check_error(inactive.registry.invoke<SystemOsRead>(pin.caller()), denied);
    check(!calls.made && !calls.reads);
    auto plan = baseline(calls);
    plan.baseline.push_back({Access::inspect, {"system.native", "missing"}, os});
    Running host{assemble(std::move(plan), {{Access::inspect, exact, os},
                                            {Access::resolve_scope, {}, SystemCpuRead::id}})};
    auto live = host.context();
    auto lease = live.acquire().value();
    auto& reg = host.registry;
    auto& caller = lease.caller();
    check_error(reg.describe(caller, os, {"system.native", "missing"}), Code::not_found);
    check_error(reg.describe(caller, os, {"system.native", "unknown"}), denied);
    check_error(reg.describe(caller, os, exact), denied);
    check_error(reg.describe(caller, info), denied);
    check_error(reg.invoke<SystemInfoRead>(caller, exact), denied);
    check_error(reg.invoke<SystemOsRead>(caller, {"system.native"}), denied);
    check_error(reg.invoke<SystemCpuRead>(caller), denied);
    check(reg.list(caller)->size() == 4 && !calls.reads && !calls.made);
    check(reg.invoke<SystemCpuRead>(caller, {"system.native"}).has_value());
    check(calls.reads == 1 && calls.made == 1);
}

void discovery() {
    Counts calls;
    auto hidden = baseline(calls);
    std::erase_if(hidden.baseline, [](const Removal& r) { return r.access == Access::inspect; });
    Running empty{assemble(std::move(hidden))};
    auto client = empty.context();
    auto lease = client.acquire().value();
    check(empty.registry.list(lease.caller())->empty());
    Running no_list{assemble(baseline(calls), {{Access::discover, {}, {}}})};
    auto owner = no_list.context();
    auto pin = owner.acquire().value();
    check_error(no_list.registry.list(pin.caller()), denied);
    check(no_list.registry.describe(pin.caller(), os).has_value());
    for (bool reduce : {true, false}) {
        auto plan = baseline(calls);
        Removal absent{Access::inspect, {"empty", "one"}, os};
        plan.baseline.push_back(absent);
        plan.baseline.push_back({Access::resolve_scope, {"empty"}, os});
        Running host{reduce ? assemble(std::move(plan), {absent}) : assemble(std::move(plan))};
        auto context = host.context();
        auto ref = context.acquire().value();
        check_error(host.registry.describe(ref.caller(), os, {"empty"}),
                    reduce ? denied : Code::not_found);
        check_error(host.registry.describe(ref.caller(), os, {"unreviewed"}), denied);
    }
    for (auto mode : {Activation::disabled, Activation::lazy}) {
        auto plan = baseline(calls);
        auto actual = system_provider(factory(calls), "system.native", "other");
        auto model = system_provider({}, "system.native", "other");
        actual.activation = model.activation = mode;
        plan.providers.emplace_back(std::move(actual), std::move(model), accepted);
        Running host{assemble(std::move(plan))};
        auto context = host.context();
        auto ref = context.acquire().value();
        check_error(host.registry.describe(ref.caller(), os), denied);
        check_error(host.registry.invoke<SystemInfoRead>(ref.caller(), {"system.native"}), denied);
        check(host.registry.describe(ref.caller(), os, exact).has_value());
        check(host.registry.list(ref.caller())->size() == 6);
    }
    check(!calls.made && !calls.reads);
}

void empty_aggregate_scope() {
    Counts calls;
    constexpr Selector provider_only{"system.native"};
    enum class Visibility { complete, removed, missing, member_only };
    for (auto mode : {Visibility::complete, Visibility::removed, Visibility::missing,
                      Visibility::member_only}) {
        auto plan = baseline(calls);
        // Keep reviewed contracts and visibility, with no bindings anywhere.
        plan.providers.clear();
        std::erase_if(plan.baseline, [mode](const Removal& key) {
            if (key.access == Access::inspect)
                return (mode == Visibility::missing && key.capability == os) ||
                       (mode == Visibility::member_only && key.capability == info);
            return key.access == Access::invoke || key.access == Access::activate ||
                   key.access == Access::disclose_codes;
        });
        plan.baseline.push_back({Access::resolve_scope, {"other"}, info});
        const bool reduce = mode == Visibility::removed || mode == Visibility::member_only;
        Running host{reduce ? assemble(std::move(plan), {{Access::inspect, exact, os}})
                            : assemble(std::move(plan))};
        auto owner = host.context();
        auto lease = owner.acquire().value();
        const auto& caller = lease.caller();
        const auto expected = mode == Visibility::complete ? Code::not_found : denied;
        check_error(host.registry.describe(caller, os, exact), expected);
        check_error(host.registry.describe(caller, info, exact), expected);
        check_error(host.registry.describe(caller, info, {"other"}), Code::not_found);
        for (auto scope : {Selector{}, provider_only}) {
            check_error(host.registry.describe(caller, info, scope), expected);
            check_error(host.registry.invoke<SystemInfoRead>(caller, scope), expected);
        }
        check(!calls.made && !calls.reads);
    }

    // A hidden absence on a third instance must also prevent revealing ambiguity.
    auto plan = baseline(calls);
    plan.providers.emplace_back(system_provider(factory(calls), "system.native", "second"),
                                system_provider({}, "system.native", "second"), accepted);
    constexpr Selector absent{"system.native", "absent"};
    for (auto id : system_reads) {
        plan.baseline.push_back({Access::inspect, {"system.native", "second"}, id});
        plan.baseline.push_back({Access::inspect, absent, id});
    }
    Running host{assemble(std::move(plan), {{Access::inspect, absent, SystemCpuRead::id}})};
    auto owner = host.context();
    auto lease = owner.acquire().value();
    const auto& caller = lease.caller();
    check(host.registry.describe(caller, info, exact).has_value());
    for (auto scope : {Selector{}, provider_only}) {
        check_error(host.registry.describe(caller, os, scope), Code::ambiguous);
        check_error(host.registry.describe(caller, info, scope), denied);
        check_error(host.registry.invoke<SystemInfoRead>(caller, scope), denied);
    }
    check(!calls.made && !calls.reads);
}

void disclosure() {
    for (bool allowed : {false, true}) {
        Counts calls;
        calls.fault = true;
        Running host{allowed ? assemble(baseline(calls))
                             : assemble(baseline(calls), {{Access::disclose_codes, exact, os}})};
        auto context = host.context();
        auto pin = context.acquire().value();
        const auto code = allowed ? Code::unsupported : Code::unavailable;
        auto result = host.registry.invoke<SystemOsRead>(pin.caller());
        check_error(result, code);
        check(!result.error().native_error());
        auto report = host.registry.invoke<SystemInfoRead>(pin.caller());
        check(report && report->hostname() == "local");
        check_error(report->os(), code);
        check(!report->os().error().native_error() && calls.reads == 6);
    }
}

void startup() {
    Counts calls;
    auto eager = [&] {
        auto plan = baseline(calls);
        plan.providers.clear();
        auto actual = system_provider(factory(calls)), expected = system_provider({});
        actual.activation = expected.activation = Activation::eager;
        plan.providers.emplace_back(std::move(actual), std::move(expected), accepted);
        plan.baseline[1].access = Access::startup;
        return plan;
    };
    Running removed{assemble(eager(), {{Access::startup, exact, {}}})};
    check(removed.registry.diagnostics()->providers[0].state == ProviderState::failed);
    auto built = assemble(eager());
    check(!calls.made);
    auto& state = *built.state;
    auto request = AccessRequest{Access::startup, nullptr, exact, {}, nullptr};
    check(state.decide(request) == Decision::allow);
    request.capability = os;
    check(state.decide(request) == Decision::deny);
    request.capability = {};
    request.contract = &state.policy.reviewed.front();
    check(state.decide(request) == Decision::deny);
    request.contract = nullptr;
    request.caller = &user;
    check(state.decide(request) == Decision::deny);
    request.caller = nullptr;
    request.target = {"system.native", "other"};
    check(state.decide(request) == Decision::deny);
    Running host{std::move(built)};
    check(calls.made == 1 && !calls.reads);
    auto context = host.context();
    auto lease = context.acquire().value();
    check(host.registry.invoke<SystemOsRead>(lease.caller()).has_value());
    check(calls.made == 1 && calls.reads == 1);
}

void malformed() {
    Counts calls;
    Running host{assemble(baseline(calls))};
    auto context = host.context();
    auto pin = context.acquire().value();
    const auto* key = &pin.caller();
    auto d = host.registry.describe(*key, info)->contract;
    auto deny = [&](AccessRequest r) { check(host.state->decide(r) == Decision::deny); };
    for (auto category :
         {Access::inspect, Access::invoke, Access::disclose_codes, Access::activate}) {
        deny({category, nullptr, exact, info, &d});
        deny({category, key, {}, info, &d});
        deny({category, key, exact, os, &d});
        deny({category, key, {"other", "default"}, info, &d});
        deny({category, key, {"system.native", "other"}, info, &d});
        deny({category, key, {{}, "default"}, info, &d});
        deny({category, key, exact, "*", &d});
        if (category != Access::inspect)
            deny({category, key, exact, info, nullptr});
    }
    deny({Access::startup, nullptr, exact, {}, nullptr});
    deny({Access::discover, key, exact, {}, nullptr});
    deny({Access::discover, key, {}, info, &d});
    deny({Access::discover, nullptr, {}, {}, nullptr});
    deny({Access::resolve_scope, key, exact, info, nullptr});
    deny({Access::resolve_scope, key, {}, info, &d});
    deny({Access::resolve_scope, key, {}, "unknown", nullptr});
    deny({static_cast<Access>(99), key, exact, info, &d});
    for (auto id : {"runtime.logging.level.set", "runtime.shutdown"}) {
        auto forged = d;
        forged.id = id;
        deny({Access::invoke, key, exact, id, &forged});
        deny({Access::resolve_scope, key, {}, id, nullptr});
    }
    auto mismatch = [&](auto mutate) {
        auto changed = d;
        mutate(changed);
        deny({Access::invoke, key, exact, info, &changed});
    };
    mismatch([](Descriptor& x) { ++x.version.patch; });
    mismatch([](Descriptor& x) { x.input = typeid(int); });
    mismatch([](Descriptor& x) { x.output = typeid(int); });
    mismatch([](Descriptor& x) { x.requirements.kind = OperationKind::write; });
    mismatch([](Descriptor& x) { x.requirements.effects.pop_back(); });
    mismatch([](Descriptor& x) { x.requirements.permissions.emplace_back("extra"); });
    mismatch([](Descriptor& x) { x.requirements.permissions[1] = x.requirements.permissions[0]; });
    mismatch([](Descriptor& x) { x.requirements.effects[1] = "changed"; });
    mismatch([](Descriptor& x) { ++x.requirements.members[0].version.minor; });
    mismatch([](Descriptor& x) { x.requirements.members[0].id = "extra"; });
    std::ranges::reverse(d.requirements.members);
    std::ranges::reverse(d.requirements.effects);
    check(host.state->decide({Access::invoke, key, exact, info, &d}) == Decision::allow);
    check(!calls.made && !calls.reads);
}

void composition() {
    Counts calls;
    auto reject = [&](Plan plan) {
        check_error(Boundary::compose(Sim::issue(), std::move(plan)), Code::invalid_argument);
        check(!calls.made && !calls.reads);
    };
    auto plan = baseline(calls);
    auto detached = baseline(calls);
    auto live = Boundary::compose(Sim::issue(), std::move(detached)).value();
    detached.actual.front() = Contract::define<Sample>();
    Running fixed{std::move(live)};
    auto context = fixed.context();
    auto pin = context.acquire().value();
    check(fixed.registry.describe(pin.caller(), os)->contract.id == os);
    plan.actual.pop_back();
    reject(std::move(plan));
    plan = baseline(calls);
    plan.actual[0] = Contract::define<Sample>();
    reject(std::move(plan));
    reject(system_plan(factory(calls), FactoryEffects::unknown));
    for (int i = 0; i < 4; ++i) {
        plan = baseline(calls);
        plan.providers.clear();
        auto actual =
            system_provider(factory(calls), "system.native", i == 0 ? "other" : "default");
        if (i == 1)
            actual.activation = Activation::eager;
        if (i == 2)
            actual = Provider::define<SystemProvider>("system.native", "default", {}, {});
        if (i == 3)
            actual = Provider::define<SystemProvider>(
                "system.native", "default", [&](std::stop_token) { return factory(calls)(); },
                {Binding::bind<SystemOsRead, SystemProvider, &SystemProvider::read_os>()});
        plan.providers.emplace_back(std::move(actual), system_provider({}), accepted);
        reject(std::move(plan));
    }
    const auto bad = [&](std::initializer_list<Removal> keys) {
        check_error(Boundary::compose(Sim::issue(), baseline(calls), std::span{keys}),
                    Code::invalid_argument);
    };
    bad({});
    bad({{Access::inspect, exact, os}, {Access::inspect, exact, os}});
    bad({{Access::invoke, exact, "*"}});
    bad({{Access::invoke, exact, "system..read"}});
    bad({{Access::invoke, exact, "runtime.shutdown"}});
    bad({{Access::activate, exact, os}});
    bad({{Access::inspect, {"system.native"}, os}});
    bad({{static_cast<Access>(90), exact, os}});
    check(!calls.made && !calls.reads);
}
} // namespace

int main() {
    owner_matrix();
    reductions_and_effects();
    discovery();
    empty_aggregate_scope();
    disclosure();
    startup();
    malformed();
    composition();
}
