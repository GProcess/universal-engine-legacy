#include "allocation_probe.hpp"
#include "check.hpp"
#include "enforcement_points.hpp"

#include <algorithm>
#include <barrier>

namespace {
using namespace security_test;
using namespace enforcement_test;
constexpr auto denied = Code::permission_denied;
constexpr Selector one{"probe", "one"}, two{"probe", "two"};
constexpr std::array scopes{one, two, Selector{"probe", "three"}, Selector{"probe", "four"},
                            Selector{"probe", "five"}};

struct Read : Sample {
    static inline thread_local int fault{};
    static Requirements requirements() {
        return {OperationKind::read, {"sample"}, {std::string{id}}};
    }
    static int project(int&& n, bool) {
        if (fault == 1)
            throw std::bad_alloc{};
        if (fault == 2)
            throw 42;
        return n;
    }
};

Plan plan_for(Probe& probe, int count = 1, bool eager = false) {
    Plan plan;
    plan.actual.push_back(Contract::define<Read>());
    plan.expected = plan.actual;
    plan.baseline = {{Access::discover, {}, {}},
                     {Access::resolve_scope, {}, Read::id},
                     {Access::inspect, {"missing", "one"}, Read::id}};
    for (auto scope : std::span{scopes}.first(static_cast<std::size_t>(count))) {
        auto make = [&] {
            auto result = provider(probe, *scope.provider, *scope.instance, {binding<Read>()});
            if (eager)
                result.activation = Activation::eager;
            return result;
        };
        plan.providers.emplace_back(make(), make(), accepted);
        for (auto access : {Access::invoke, Access::inspect, Access::disclose_codes})
            plan.baseline.push_back({access, scope, Read::id});
        plan.baseline.push_back({eager ? Access::startup : Access::activate, scope, {}});
    }
    return plan;
}

struct Fixture : Running {
    Context owner{context()};
    Lease pin{owner.acquire().value()};
    explicit Fixture(Plan plan) : Running(assemble(std::move(plan))) {
    }
    Result<int> call(const Lease& lease, Selector scope = one) {
        return registry.invoke<Read>(lease.caller(), scope, 41);
    }
    void stop() {
        check(runtime->request_stop() == StopRequestOutcome::accepted);
        check(runtime->request_stop() == StopRequestOutcome::already_requested);
    }
    void drained() {
        check(runtime->finish_stop().has_value());
        idle();
    }
    void idle() {
        auto d = registry.diagnostics().value();
        check(!d.waiting && !d.running);
        std::lock_guard lock{state->mutex};
        for (auto* entry : state->associations)
            if (entry)
                check(!entry->requests && !entry->waiters);
    }
};

template <class F> auto paused(Phase at, Gate& gate, F operation) {
    return std::async(std::launch::async, [&, at, operation] {
        hook = [&, at, once = true](Phase p) mutable {
            if (p == at && std::exchange(once, false))
                gate.block();
        };
        auto result = operation();
        hook = {};
        return result;
    });
}

void effect_order() {
    for (bool stop : {false, true}) {
        for (auto phase : {Phase::activation, Phase::activated, Phase::invocation, Phase::invoked,
                           Phase::publication, Phase::published}) {
            Probe probe;
            Fixture host{plan_for(probe)};
            Gate gate;
            auto work = paused(phase, gate, [&] { return host.call(host.pin); });
            gate.wait();
            const bool factory = phase != Phase::activation;
            const bool invoked = phase >= Phase::invoked;
            check(probe.made == (phase >= Phase::invocation));
            check(probe.read == (phase >= Phase::publication));
            if (stop)
                host.stop();
            else
                host.owner.invalidate();
            auto replacement = host.context();
            auto pin = replacement.acquire().value();
            check(&pin.caller() != &host.pin.caller());
            if (stop)
                check_error(host.call(pin), Code::invalid_state);
            check(!probe.closed && !probe.destroyed);
            gate.release();
            auto result = joined(work);
            if (phase == Phase::published || (stop && invoked))
                check(result == 42);
            else
                check_error(result, stop ? Code::cancelled : denied);
            check(probe.made == int(factory) && probe.read == int(invoked));
            host.idle();
            if (!stop) {
                check(host.call(pin) == 42 && probe.made == 1);
                host.stop();
            }
            host.drained();
            check(probe.closed == probe.made && probe.destroyed == probe.made);
        }
    }
}

void aggregate_order() {
    for (auto phase : {Phase::invocation, Phase::invoked, Phase::publication}) {
        Counts counts;
        counts.fault = true;
        Fixture host{baseline(counts)};
        check(host.registry.invoke<SystemCpuRead>(host.pin.caller()).has_value());
        int commits{};
        hook = [&](Phase p) {
            commits += p == Phase::invoked;
            if (p == phase)
                host.owner.invalidate();
        };
        check_error(host.registry.invoke<SystemInfoRead>(host.pin.caller()), denied);
        hook = {};
        check(commits == (phase != Phase::invocation) && counts.reads == 1 + 5 * commits);
        host.idle();
    }
}

void startup_order() {
    for (auto phase : {Phase::activation, Phase::activated}) {
        Probe probe;
        auto built = assemble(plan_for(probe, 2, true));
        Entries components;
        components.push_back({std::move(built.registry), Requirement::essential});
        auto runtime = create(std::move(components));
        Gate gate;
        auto work = paused(phase, gate, [&] { return runtime->start(); });
        gate.wait();
        check(!probe.made && runtime->request_stop() == StopRequestOutcome::accepted);
        gate.release();
        check(joined(work) == StartOutcome::stopped);
        check(probe.made == (phase == Phase::activated) && probe.closed == probe.made &&
              probe.destroyed == probe.made && !probe.read);
    }
}

void metadata_order() {
    for (bool stop : {false, true})
        for (auto phase : {Phase::copy, Phase::publication, Phase::published})
            for (int kind : {0, 1, 2, 3, 4}) {
                if (phase == Phase::copy && kind > 1)
                    continue;
                Probe probe;
                Fixture host{plan_for(probe, 2)};
                bool reached{};
                hook = [&](Phase p) {
                    if (p == phase && !std::exchange(reached, true)) {
                        if (stop)
                            host.stop();
                        else
                            host.owner.invalidate();
                    }
                };
                auto verify = [&](const auto& result) {
                    check(reached);
                    if (phase != Phase::published)
                        check_error(result, stop ? Code::cancelled : denied);
                    else if (kind < 2)
                        check(result.has_value());
                    else
                        check_error(result, kind == 2   ? Code::not_found
                                            : kind == 3 ? Code::ambiguous
                                                        : Code::invalid_argument);
                };
                auto& caller = host.pin.caller();
                if (kind == 0)
                    verify(host.registry.list(caller));
                else
                    verify(host.registry.describe(caller, Read::id,
                                                  kind == 1   ? one
                                                  : kind == 2 ? Selector{"missing", "one"}
                                                  : kind == 3 ? Selector{}
                                                              : Selector{{}, "bad"}));
                hook = {};
                check(!probe.made && !probe.read);
                host.idle();
            }
}

void drain_order() {
    Probe probe;
    Fixture host{plan_for(probe)};
    Gate provider_gate, closing;
    auto first = paused(Phase::invoked, provider_gate, [&] { return host.call(host.pin); });
    provider_gate.wait();
    host.stop();
    auto finish = paused(Phase::drain, closing, [&] { return host.runtime->finish_stop(); });
    closing.wait();
    check(!probe.closed && !probe.destroyed && host.registry.diagnostics()->running == 1);
    closing.release();
    provider_gate.release();
    check(joined(first) == 42 && joined(finish).has_value());
    check(probe.closed == 1 && probe.destroyed == 1);
    host.idle();
}

void outcomes() {
    for (int fault : {0, 1, 2, 3}) {
        Probe probe;
        struct Observer final : universal::detail::QuarantineObserver {
            int calls{};
            void quarantined(std::size_t index) noexcept override {
                check(index == 0);
                ++calls;
            }
        } observer;
        auto plan = plan_for(probe);
        plan.observer = &observer;
        Fixture host{std::move(plan)};
        if (fault == 0)
            probe.run = [](int, std::stop_token) -> Result<int> {
                return failure(Code::unsupported);
            };
        if (fault == 3)
            probe.run = [](int, std::stop_token) -> Result<int> { throw 1; };
        Read::fault = fault;
        const auto code = fault == 0   ? Code::unsupported
                          : fault == 1 ? Code::resource_exhausted
                                       : Code::internal_error;
        if (!fault)
            hook = [&](Phase p) {
                if (p == Phase::publication)
                    host.owner.invalidate();
            };
        check_error(host.call(host.pin), fault ? code : denied);
        hook = {};
        Read::fault = 0;
        check(success == (fault == 1 || fault == 2) && !projected && probe.read == 1);
        auto d = host.registry.diagnostics().value().providers[0];
        check(d.first_failure->code() == code && d.quarantined == (fault >= 2));
        check(observer.calls == (fault >= 2 ? 1 : 0));
        if (fault == 1)
            check(host.call(host.pin) == 42 && projected);
        host.idle();
    }
    for (bool invalidate : {false, true}) {
        Probe probe;
        probe.open = [](std::stop_token) -> Result<void> { return failure(Code::unsupported); };
        Fixture host{plan_for(probe)};
        hook = [&](Phase p) {
            if (p == Phase::publication) {
                host.stop();
                if (invalidate)
                    host.owner.invalidate();
            }
        };
        check_error(host.call(host.pin), invalidate ? denied : Code::unsupported);
        hook = {};
        check(probe.made == 1 && !probe.read);
        host.drained();
    }
}

void shared_factory() {
    for (int scenario : {0, 1, 2}) {
        Probe probe;
        if (scenario)
            probe.open = [](std::stop_token) -> Result<void> { return failure(Code::unsupported); };
        Fixture host{plan_for(probe)};
        auto next = host.context();
        auto pin = next.acquire().value();
        Gate factory_gate, waiter;
        auto first = paused(Phase::activated, factory_gate, [&] { return host.call(host.pin); });
        factory_gate.wait();
        auto second = std::async(std::launch::async, [&] {
            hook = [&](Phase p) {
                if (p == Phase::linked)
                    waiter.block();
                if (p == Phase::publication && scenario == 2)
                    next.invalidate();
            };
            auto result = host.call(pin);
            hook = {};
            return result;
        });
        waiter.wait();
        host.owner.invalidate();
        factory_gate.release();
        check_error(joined(first), denied);
        waiter.release();
        auto result = joined(second);
        if (!scenario)
            check(result == 42);
        else
            check_error(result, scenario == 1 ? Code::unsupported : denied);
        check(probe.made == 1 && probe.read == !scenario);
        host.idle();
    }
}

void wait_orders() {
    for (auto phase : {Phase::acquire, Phase::linked, Phase::wait, Phase::woken, Phase::unlink,
                       Phase::removed}) {
        for (int action : {0, 1, 2}) {
            if (action == 2 && phase > Phase::wait)
                continue;
            Probe probe;
            Fixture host{plan_for(probe)};
            Gate busy, waiter;
            auto current = host.context();
            auto pin = current.acquire().value();
            auto first = paused(Phase::invoked, busy, [&] { return host.call(host.pin); });
            busy.wait();
            Gate registered;
            auto second = std::async(std::launch::async, [&] {
                hook = [&](Phase p) {
                    if (p == Phase::linked && phase >= Phase::woken)
                        registered.block();
                    if (p == phase)
                        waiter.block();
                };
                auto result = host.call(pin);
                hook = {};
                return result;
            });
            if (phase >= Phase::woken) {
                registered.wait();
                busy.release();
                check(joined(first) == 42);
                registered.release();
            }
            waiter.wait();
            if (action == 0) {
                current.invalidate();
                current.invalidate();
            } else if (action == 1) {
                host.stop();
            } else {
                busy.release();
                check(joined(first) == 42);
            }
            waiter.release();
            auto result = joined(second);
            if (action == 2)
                check(result == 42);
            else
                check_error(result, action ? Code::cancelled : denied);
            if (first.valid()) {
                check(!probe.read && !host.registry.diagnostics()->waiting);
                busy.release();
                check(joined(first) == 42);
            }
            check(probe.read == 1 + (action == 2));
            host.idle();
        }
    }
}

void targeted() {
    Probe probe;
    Fixture host{plan_for(probe, 2)};
    Gate a, b, x, y, z;
    std::optional<Context> old{host.context()};
    auto retired = old->acquire().value();
    auto fresh = host.context();
    auto live = fresh.acquire().value();
    auto first = paused(Phase::invoked, a, [&] { return host.call(host.pin); });
    auto second = paused(Phase::invoked, b, [&] { return host.call(host.pin, two); });
    a.wait();
    b.wait();
    auto left = paused(Phase::wait, x, [&] { return host.call(retired); });
    auto right = paused(Phase::wait, y, [&] { return host.call(retired, two); });
    auto third = paused(Phase::wait, z, [&] { return host.call(live); });
    x.wait();
    y.wait();
    z.wait();
    old.reset();
    {
        std::lock_guard lock{host.state->mutex};
        auto* e = host.state->slots[1]->waiters;
        check(e && e->ready && e->context_next && e->context_next->ready);
        check(!host.state->slots[2]->waiters->ready);
    }
    x.release();
    y.release();
    check_error(joined(left), denied);
    check_error(joined(right), denied);
    check(!probe.read && host.registry.diagnostics()->waiting == 1);
    z.release();
    a.release();
    b.release();
    check(joined(first) == 42 && joined(second) == 42 && joined(third) == 42);
    host.idle();
}

void rearm() {
    Probe probe;
    Fixture host{plan_for(probe)};
    Gate busy, removed, again, rival;
    auto first = paused(Phase::invoked, busy, [&] { return host.call(host.pin); });
    busy.wait();
    auto owner = host.context();
    auto pin = owner.acquire().value();
    std::binary_semaphore waiting_now{0};
    auto work = std::async(std::launch::async, [&] {
        int periods{};
        hook = [&](Phase p) {
            if (p == Phase::wait) {
                if (++periods == 1)
                    waiting_now.release();
                else
                    again.block();
            }
            if (p == Phase::removed && periods == 1)
                removed.block();
        };
        auto result = host.call(pin);
        hook = {};
        check(periods == 2);
        return result;
    });
    check(waiting_now.try_acquire_for(10s));
    busy.release();
    check(joined(first) == 42);
    removed.wait();
    auto winner = paused(Phase::invoked, rival, [&] { return host.call(host.pin); });
    rival.wait();
    removed.release();
    again.wait();
    {
        std::lock_guard lock{host.state->mutex};
        check(!host.state->slots[1]->waiters->ready);
    }
    again.release();
    owner.invalidate();
    check_error(joined(work), denied);
    rival.release();
    check(joined(winner) == 42 && probe.read == 2);
    host.idle();
}

void competing_signals() {
    Probe probe;
    Fixture host{plan_for(probe)};
    Gate busy, waiter;
    auto first = paused(Phase::invoked, busy, [&] { return host.call(host.pin); });
    busy.wait();
    auto current = host.context();
    auto pin = current.acquire().value();
    auto work = paused(Phase::wait, waiter, [&] { return host.call(pin); });
    waiter.wait();
    std::barrier start{3};
    std::jthread stop([&] {
        start.arrive_and_wait();
        host.stop();
    });
    std::jthread revoke([&] {
        start.arrive_and_wait();
        current.invalidate();
    });
    start.arrive_and_wait();
    busy.release();
    stop.join();
    revoke.join();
    check(joined(first) == 42);
    waiter.release();
    check_error(joined(work), denied);
    host.drained();
}

void limits_and_links() {
    Probe probe;
    auto plan = plan_for(probe, 5);
    plan.limits.per_instance = 100;
    Fixture host{std::move(plan)};
    std::vector<Context> owners;
    std::vector<Lease> pins;
    for (int i = 0; i < 16; ++i) {
        owners.push_back(host.context());
        pins.push_back(owners.back().acquire().value());
    }
    std::counting_semaphore<256> arrived{0}, resume{0}, release_owners{0};
    std::vector<std::jthread> workers;
    auto launch = [&](int i) {
        workers.emplace_back([&, i] {
            hook = [&](Phase p) {
                if (p == Phase::invoked || p == Phase::wait) {
                    arrived.release();
                    check((p == Phase::invoked && i < 256 ? release_owners : resume)
                              .try_acquire_for(30s));
                }
            };
            auto result =
                host.call(pins[static_cast<std::size_t>(i < 256 ? i / 16 : (i - 256) * 4)],
                          scopes[static_cast<std::size_t>(i / 64)]);
            if (i < 256 && i % 64 == 0)
                check(result == 42);
            else
                check_error(result, denied);
        });
        check(arrived.try_acquire_for(10s));
    };
    for (int i = 0; i < 255; ++i) {
        launch(i);
        if (i == 14 || i == 15) {
            check(host.state->slots[1]->requests == static_cast<std::size_t>(i + 1));
            if (i == 14)
                check(host.registry.list(pins[0].caller())->size() == 5);
            else
                check_error(host.registry.list(pins[0].caller()), Code::resource_exhausted);
        }
        if (i == 63)
            check_error(host.call(host.pin), Code::resource_exhausted);
    }
    check(host.registry.diagnostics()->waiting == 251);
    Gate metadata;
    auto last =
        paused(Phase::copy, metadata, [&] { return host.registry.list(host.pin.caller()); });
    metadata.wait();
    check_error(host.registry.describe(host.pin.caller(), Read::id, one), Code::resource_exhausted);
    metadata.release();
    check(joined(last)->size() == 5);
    launch(255);
    check(host.registry.diagnostics()->waiting == 252);
    // Already signaled waiters stay linked. Reuse the four released calls on a fifth instance.
    release_owners.release(4);
    for (int i = 0; i < 4; ++i) {
        workers[static_cast<std::size_t>(64 * i)].join();
        launch(256 + i);
    }
    check(host.registry.diagnostics()->waiting == 255);
    for (auto& owner : owners)
        owner.invalidate();
    check_error(host.registry.list(user), denied);
    check_error(host.registry.list(host.pin.caller()), Code::resource_exhausted);
    {
        std::lock_guard lock{host.state->mutex};
        int links{};
        for (auto* entry : host.state->associations)
            if (entry)
                for (auto* e = entry->waiters; e; e = e->context_next) {
                    check(e->ready);
                    ++links;
                }
        check(links == 255);
    }
    resume.release(256);
    workers.clear();
    host.idle();
    check(probe.read == 5 && host.call(host.pin) == 42);
}

void faults_and_seal() {
    Probe probe;
    for (damage = 1; damage <= 4; ++damage)
        check_error(Boundary::compose(Sim::issue(), plan_for(probe)), Code::invalid_argument);
    damage = 0;
    check(!probe.made && !probe.read);
    for (int limit : {0, 1}) {
        auto plan = plan_for(probe);
        plan.limits.operations = static_cast<std::size_t>(limit);
        Fixture capped{std::move(plan)};
        if (!limit)
            check_error(capped.call(capped.pin), Code::resource_exhausted);
        else {
            Gate gate;
            auto first = paused(Phase::activation, gate, [&] { return capped.call(capped.pin); });
            gate.wait();
            check_error(capped.call(capped.pin), Code::resource_exhausted);
            gate.release();
            check(joined(first) == 42);
        }
    }
    check(probe.made == 1);
    Fixture host{plan_for(probe)};
    check_error(host.registry.invoke<Sample>(host.pin.caller(), one), Code::invalid_argument);
    for (auto phase : {Phase::admission, Phase::linked, Phase::wait}) {
        Gate gate;
        auto work = paused(Phase::invoked, gate, [&] { return host.call(host.pin); });
        gate.wait();
        hook = [&](Phase p) {
            if (p == phase)
                throw std::system_error(std::make_error_code(std::errc::operation_canceled));
        };
        check_error(host.call(host.pin), Code::internal_error);
        hook = {};
        check(!host.registry.diagnostics()->waiting && !host.state->slots[0]->waiters);
        gate.release();
        check(joined(work) == 42);
        host.idle();
    }
    // Fail owned row storage, leaving smaller debug iterator bookkeeping untouched.
    allocation_probe::fail_size = sizeof(Description);
    check_error(host.registry.list(host.pin.caller()), Code::resource_exhausted);
    check(!allocation_probe::fail_size);
    host.idle();
    check(host.call(host.pin) == 42);
}

void integrity() {
    Probe probe;
    Fixture host{plan_for(probe)};
    std::set_terminate([] { std::_Exit(77); });
    hook = [](Phase p) {
        if (p == Phase::record)
            throw 1;
    };
    (void)host.call(host.pin);
    check(false);
}

using Clock = std::chrono::steady_clock;
struct Samples {
    std::vector<double> values;
    void add(Clock::duration d) {
        values.push_back(std::chrono::duration<double, std::nano>(d).count());
    }
    void report(std::string_view name) {
        std::ranges::sort(values);
        std::cout << name << " n=" << values.size() << " median=" << values[values.size() / 2]
                  << " p95=" << values[values.size() * 95 / 100] << '\n';
    }
};

void costs() {
    using namespace allocation_probe;
    auto before = allocations, size = bytes;
    ::operator delete(::operator new(37));
    check(allocations == before + 1 && bytes == size + 37);
    Probe probe;
    Fixture host{plan_for(probe)};
    check(host.call(host.pin) == 42);
    std::cout << "visit=" << visit_size << " event=" << sizeof(universal::detail::Event) << '\n';
    Samples admission, commit, publish, registration, removal, signal, latency;
    // Keep sample storage growth out of the scalar replacement measurements.
    for (auto* series : {&admission, &commit, &publish})
        series->values.reserve(10000);
    for (auto* series : {&registration, &removal, &signal, &latency})
        series->values.reserve(200);
    std::array<Clock::time_point, static_cast<std::size_t>(Phase::published) + 1> stamps{};
    auto time = [&](Phase p) -> auto& { return stamps[static_cast<std::size_t>(p)]; };
    auto mark = [&](Phase p) { time(p) = Clock::now(); };
    hook = mark;
    std::size_t count{}, requested{};
    for (int i = 0; i < 10000; ++i) {
        before = allocations;
        size = bytes;
        check(host.call(host.pin) == 42);
        count += allocations - before;
        requested += bytes - size;
        admission.add(time(Phase::acquire) - time(Phase::admission));
        commit.add(time(Phase::invoked) - time(Phase::invocation));
        publish.add(time(Phase::published) - time(Phase::publication));
    }
    hook = {};
    std::cout << "warm allocations=" << count << " bytes=" << requested << '\n';
    admission.report("admit through reserve");
    commit.report("commit");
    publish.report("publish");
    Gate busy;
    auto first = paused(Phase::invoked, busy, [&] { return host.call(host.pin); });
    busy.wait();
    for (int i = 0; i < 200; ++i) {
        auto owner = host.context();
        auto pin = owner.acquire().value();
        std::binary_semaphore waiting_now{0};
        std::jthread worker([&] {
            bool seen{};
            hook = [&](Phase p) {
                if (p != Phase::acquire || !seen)
                    mark(p);
                seen |= p == Phase::acquire;
                if (p == Phase::wait)
                    waiting_now.release();
            };
            auto n = allocations, b = bytes;
            auto result = host.call(pin);
            auto end = Clock::now();
            count += allocations - n;
            requested += bytes - b;
            check_error(result, denied);
            latency.add(end - time(Phase::woken));
        });
        check(waiting_now.try_acquire_for(10s));
        before = allocations;
        size = bytes;
        auto start = Clock::now();
        owner.invalidate();
        auto end = Clock::now();
        worker.join();
        check(allocations == before && bytes == size);
        registration.add(time(Phase::linked) - time(Phase::acquire));
        removal.add(time(Phase::removed) - time(Phase::unlink));
        signal.add(end - start);
    }
    busy.release();
    check(joined(first) == 42);
    registration.report("register");
    removal.report("remove");
    signal.report("invalidate");
    latency.report("wake to return");
    std::cout << "combined allocations=" << count << " bytes=" << requested << '\n';
    std::barrier start{5};
    std::vector<std::jthread> workers;
    std::atomic<std::size_t> total{}, memory{};
    for (int i = 0; i < 4; ++i)
        workers.emplace_back([&] {
            start.arrive_and_wait();
            const auto n = allocations, b = bytes;
            for (int j = 0; j < 1000; ++j)
                check(host.call(host.pin) == 42);
            total += allocations - n;
            memory += bytes - b;
        });
    auto begin = Clock::now();
    start.arrive_and_wait();
    workers.clear();
    std::cout << "4x1000 ns/op="
              << std::chrono::duration<double, std::nano>(Clock::now() - begin).count() / 4000
              << " allocations=" << total << " bytes=" << memory << '\n';
}
} // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::string_view{argv[1]} == "--measure") {
        costs();
        return 0;
    }
    if (argc == 2 && std::string_view{argv[1]} == "--integrity")
        integrity();
    effect_order();
    aggregate_order();
    startup_order();
    metadata_order();
    drain_order();
    outcomes();
    shared_factory();
    wait_orders();
    targeted();
    rearm();
    competing_signals();
    limits_and_links();
    faults_and_seal();
}
