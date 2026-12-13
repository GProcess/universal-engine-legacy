#include "check.hpp"
#include "identifier.hpp"

#include <cstdlib>
#include <limits>
#include <new>

namespace {
constinit thread_local std::size_t allocations{}, bytes{}, fail_size{};
}

void* operator new(std::size_t size) {
    ++allocations;
    bytes += size;
    if (fail_size && size >= fail_size) {
        fail_size = 0;
        throw std::bad_alloc{};
    }
    if (auto* memory = std::malloc(size ? size : 1))
        return memory;
    throw std::bad_alloc{};
}
void operator delete(void* memory) noexcept {
    std::free(memory);
}
void operator delete(void* memory, std::size_t) noexcept {
    std::free(memory);
}

namespace {
using namespace security_test;
using Clock = std::chrono::steady_clock;

struct Synthetic : Sample {
    static inline std::string_view id;
    static inline Requirements data{OperationKind::read, {}, {}};
    static Requirements requirements() {
        return data;
    }
};

std::string name(std::size_t length, int number) {
    auto result = std::string{"x"} + std::to_string(number);
    result.resize(length, 'a');
    for (std::size_t i = 63; i < length; i += 64)
        result[i] = '.';
    return result;
}

// Stable input views. Each row owns 4 * 250 + 2 * (4 + 3) + 14 * 205 + 212 bytes.
struct Stress {
    Probe probe;
    std::array<std::string, 256> ids;
    std::vector<Removal> remove;
    Plan plan;

    explicit Stress(int delta = 0, bool extra = false) {
        std::vector<Binding> rows;
        for (int i = 0; i < 256; ++i) {
            auto& id = ids[static_cast<std::size_t>(i)];
            id = name(250, i);
            Synthetic::id = id;
            auto& r = Synthetic::data;
            r = {OperationKind::read, {}, {id}};
            for (int n = 0; n < 14; ++n)
                r.effects.push_back(name(205, n));
            r.effects.push_back(name(static_cast<std::size_t>(212 + (i ? 0 : delta)), 14));
            if (extra && !i) {
                r.effects.front().resize(100);
                r.effects.emplace_back("extra");
            }
            plan.actual.push_back(Contract::define<Synthetic>());
            rows.push_back(binding<Synthetic>());
            plan.baseline.push_back({Access::invoke, {"test", "one"}, id});
            plan.baseline.push_back({Access::inspect, {"test", "one"}, id});
            remove.push_back(plan.baseline[plan.baseline.size() - 2]);
        }
        Synthetic::id = {};
        plan.expected = plan.actual;
        plan.providers.emplace_back(provider(probe, "test", "one", rows),
                                    provider(probe, "test", "one", rows), accepted);
    }
};

void limits() {
    check(identifier::valid(name(255, 0)) && !identifier::valid(name(256, 0)));
    check(identifier::valid(std::string(63, 'x'), true));
    check(!identifier::valid(std::string(64, 'x'), true));
    std::string segments = "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x";
    check(identifier::valid(segments) && !identifier::valid(segments + ".x"));
    for (auto limit :
         {grants, entries, contracts, bindings, reductions, nested, per_list, text_bytes}) {
        auto used = limit - 1;
        check(charge(used, 1, limit) && used == limit);
        check(!charge(used, 1, limit) &&
              !charge(used, std::numeric_limits<std::size_t>::max(), limit));
    }
    std::size_t used{};
    check(!charge(used, 1, 0));
    for (int delta : {-1, 0, 1}) {
        Stress data{delta};
        auto result = Boundary::compose(Sim::issue(), std::move(data.plan), data.remove);
        if (delta > 0)
            check_error(result, Code::resource_exhausted);
        else
            check(result &&
                  result->state->policy.bytes == static_cast<std::size_t>(1048576 + delta));
        check(!data.probe.made && !data.probe.read);
    }
    Stress cumulative{0, true};
    check_error(Boundary::compose(Sim::issue(), std::move(cumulative.plan)),
                Code::resource_exhausted);
    Counts calls;
    auto excess = [&](Plan plan) {
        check_error(Boundary::compose(Sim::issue(), std::move(plan)), Code::resource_exhausted);
    };
    auto plan = baseline(calls);
    plan.actual.resize(257, plan.actual.front());
    excess(std::move(plan));
    std::vector<Removal> over(257, {Access::discover, {}, {}});
    check_error(Boundary::compose(Sim::issue(), baseline(calls), over), Code::resource_exhausted);
    for (auto category : {Access::invoke, Access::inspect}) {
        plan = baseline(calls);
        plan.baseline.assign(257, {category, exact, os});
        excess(std::move(plan));
    }
    Probe probe;
    plan = baseline(calls);
    plan.providers.emplace_back(
        provider(probe, "test", "one", std::vector<Binding>(251, binding())), provider(probe),
        accepted);
    excess(std::move(plan));
    check(!probe.made && !calls.made && !calls.reads);
}

void lists() {
    Probe probe;
    for (int over : {0, 1, 2, 3}) {
        Plan plan;
        std::vector<Binding> rows;
        Requirements aggregate{OperationKind::read, {}, {}};
        for (int i = 0; i < 16; ++i) {
            auto id = std::string{"a"} + std::to_string(i);
            Synthetic::id = id;
            Synthetic::data = {OperationKind::read, {id}, {id}};
            plan.actual.push_back(Contract::define<Synthetic>());
            rows.push_back(binding<Synthetic>());
            aggregate.effects.push_back(id);
            aggregate.permissions.push_back(id);
            aggregate.members.push_back({id, Sample::version});
        }
        if (over == 1)
            aggregate.effects.emplace_back("extra");
        if (over == 2)
            aggregate.permissions.emplace_back("extra");
        if (over == 3)
            aggregate.members.push_back({"extra", Sample::version});
        Synthetic::id = "all";
        Synthetic::data = aggregate;
        plan.actual.push_back(Contract::define<Synthetic>());
        rows.push_back(binding<Synthetic>());
        plan.expected = plan.actual;
        plan.providers.emplace_back(provider(probe, "test", "one", rows),
                                    provider(probe, "test", "one", rows), accepted);
        auto result = Boundary::compose(Sim::issue(), std::move(plan));
        if (over)
            check_error(result, Code::resource_exhausted);
        else
            check(result.has_value());
    }
    check(!probe.made && !probe.read);
}

void faults() {
    Counts calls;
    auto input = baseline(calls);
    fail_size = sizeof(State);
    check_error(Boundary::compose(Sim::issue(), std::move(input)), Code::resource_exhausted);
    check(!fail_size && !calls.made);
    // Same exact contract type, ID and version. Mutate its declaration between
    // assemblies and exercise both policy and final DD005 graph rejection.
    Probe probe;
    for (int scenario : {0, 1, 2, 3}) {
        Plan plan;
        Synthetic::id = "review";
        Synthetic::data = {OperationKind::read, {"review"}, {"review"}};
        if (scenario == 1)
            Synthetic::data.members.push_back({"missing", Sample::version});
        if (scenario == 2)
            Synthetic::data.effects.emplace_back("review");
        plan.expected.push_back(Contract::define<Synthetic>());
        if (scenario == 0)
            Synthetic::data.permissions.front() = "changed";
        if (scenario == 3)
            Synthetic::data.effects.front().resize(100000, 'x');
        plan.actual.push_back(Contract::define<Synthetic>());
        plan.providers.emplace_back(provider(probe, "test", "one", {binding<Synthetic>()}),
                                    provider(probe, "test", "one", {binding<Synthetic>()}),
                                    accepted);
        if (scenario == 3)
            fail_size = 100000;
        check_error(Boundary::compose(Sim::issue(), std::move(plan)), Code::invalid_argument);
        if (scenario == 3) {
            check(fail_size == 100000);
            fail_size = 0;
        }
        check(!probe.made && !probe.read);
    }
    Synthetic::data = {OperationKind::read, {}, {}};
    auto composition = assemble(baseline(calls));
    auto& state = *composition.state;
    auto proof = Sim::issue();
    const auto before = allocations;
    {
        auto owner = Boundary::admit(composition.state, proof).value();
        auto lease = owner.acquire().value();
        for (const auto& d : state.policy.reviewed)
            check(state.decide({Access::invoke, &lease.caller(), exact, d.id, &d}) ==
                  Decision::allow);
        owner.invalidate();
        check(state.decide(discover(lease.caller())) == Decision::deny);
    }
    check(allocations == before && !state.slots[0] && !calls.made && !calls.reads);
}

std::size_t consumed{};
template <class F> void measure(std::string_view label, F operation) {
    constexpr int n = 10000;
    auto count = allocations, size = bytes;
    const auto start = Clock::now();
    for (int i = 0; i < n; ++i)
        consumed += static_cast<std::size_t>(operation());
    const auto elapsed = std::chrono::duration<double, std::nano>(Clock::now() - start).count();
    count = allocations - count;
    size = bytes - size;
    std::cout << label << " n=" << n << " ns/op=" << elapsed / n << " allocations=" << count
              << " requested=" << size << '\n';
}

void benchmarks() {
    std::cout << "sizeof Entry=" << sizeof(Entry) << " State=" << sizeof(State)
              << " Lease=" << sizeof(Lease) << " Context=" << sizeof(Context) << '\n';
    Counts calls;
    for (bool stress : {false, true}) {
        double elapsed{};
        std::size_t count{}, size{}, text{};
        const int n = stress ? 5 : 50;
        for (int i = 0; i < n; ++i) {
            std::optional<Stress> data;
            if (stress)
                data.emplace();
            auto input = stress ? std::move(data->plan) : baseline(calls);
            const auto before = allocations, initial = bytes;
            const auto start = Clock::now();
            auto made = Boundary::compose(Sim::issue(), std::move(input));
            elapsed += std::chrono::duration<double, std::nano>(Clock::now() - start).count();
            count += allocations - before;
            size += bytes - initial;
            text = made.value().state->policy.bytes;
        }
        std::cout << "construction text=" << text << " n=" << n << " ns/op=" << elapsed / n
                  << " allocations=" << count << " requested=" << size << '\n';
    }
    Running host{assemble(baseline(calls))};
    measure("context cycle", [&] {
        auto current = host.context();
        auto pin = current.acquire().value();
        current.invalidate();
        return true;
    });
    auto owner = host.context(), stranger = host.context(8);
    auto pin = owner.acquire().value(), other_pin = stranger.acquire().value();
    for (auto id : {os, info}) {
        auto d = host.registry.describe(pin.caller(), id)->contract;
        for (auto caller : {&pin.caller(), &other_pin.caller()}) {
            AccessRequest request{Access::invoke, caller, exact, id, &d};
            std::cout << (caller == &pin.caller() ? "allow " : "deny ");
            measure(id, [&] { return host.state->decide(request); });
        }
    }
    RegistryOptions options{system_contracts(), {}, grant};
    options.providers.push_back(system_provider(factory(calls)));
    Host control{std::move(options)};
    check(control.registry->invoke<SystemUptimeRead>(user, exact).has_value());
    check(host.registry.invoke<SystemUptimeRead>(pin.caller(), exact).has_value());
    measure("generic", [&] {
        return control.registry->invoke<SystemUptimeRead>(user, exact).value().count();
    });
    measure("secured", [&] {
        auto lease = owner.acquire().value();
        return host.registry.invoke<SystemUptimeRead>(lease.caller(), exact).value().count();
    });
    std::cout << "checksum=" << consumed << '\n';
}
} // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::string_view{argv[1]} == "--measure")
        benchmarks();
    else {
        limits();
        lists();
        faults();
    }
}
