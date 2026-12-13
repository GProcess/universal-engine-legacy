#include "check.hpp"

namespace {
using namespace security_test;

void principals() {
    static_assert(!std::is_constructible_v<Evidence, Principal, Facts>);
    static_assert(!std::is_move_constructible_v<Entry> && !std::is_copy_constructible_v<Context> &&
                  !std::is_copy_constructible_v<Lease>);
    std::array<std::uint8_t, 69> sid{1};
    auto parse = [&](std::size_t n) { return Principal::windows({}, std::span{sid}.first(n)); };
    check(!parse(0) && !parse(7) && parse(8) && !parse(9));
    const auto minimum = parse(8).value();
    sid[0] = 2;
    check(!parse(8));
    sid[0] = 1;
    sid[1] = 16;
    check(!parse(68));
    sid[1] = 15;
    check(!parse(67) && !parse(69));
    const auto maximum = parse(68).value();
    check(maximum != minimum && maximum == parse(68).value());
    sid[67] = 1;
    check(maximum != parse(68).value());
    check(Principal::windows({1}, std::span{sid}.first(68)).value() != parse(68).value());
    const auto uid = Principal::linux_uid({}, 0).value();
    check(uid != minimum && uid == Principal::linux_uid({}, 0).value());
    check(uid != Principal::linux_uid({1}, 0).value());
    check(Principal::linux_uid({}, 0xfffffffeu).has_value());
    for (auto number : {0xffffffffull, 0x100000000ull, 0xffffffffffffffffull})
        check_error(Principal::linux_uid({}, number), Code::invalid_argument);
}

void admission() {
    Counts calls;
    Running host{assemble(baseline(calls))};
    const auto reject = [&](Facts facts) {
        auto proof = Sim::issue(7, facts);
        check_error(Boundary::admit(host.state, proof), Code::permission_denied);
        check_error(Boundary::compose(proof, baseline(calls)), Code::permission_denied);
    };
    auto facts = Sim::complete;
    facts.source = Source::unknown;
    reject(facts);
    for (auto property : {&Facts::identity, &Facts::domain, &Facts::restrictions}) {
        for (auto missing : {Fact::unknown, Fact::not_applicable}) {
            facts = Sim::complete;
            facts.*property = missing;
            reject(facts);
        }
    }
    facts = Sim::complete;
    facts.transport = Fact::unknown;
    reject(facts);
    for (auto outcome : {Restrictions::unknown, Restrictions::incompatible}) {
        facts = Sim::complete;
        facts.outcome = outcome;
        reject(facts);
    }
    auto owner = host.context();
    auto lease_one = owner.acquire().value();
    auto lease_two = owner.acquire().value();
    check(&lease_one.caller() == &lease_two.caller());
    owner.invalidate();
    check_error(host.registry.invoke<SystemInfoRead>(lease_two.caller()), Code::permission_denied);
    auto foreign = Boundary::admit(host.state, Sim::issue(7, Sim::complete, {1})).value();
    auto lease = foreign.acquire().value();
    check_error(host.registry.invoke<SystemOsRead>(lease.caller()), Code::permission_denied);
    check_error(host.registry.invoke<SystemOsRead>(user), Code::permission_denied);
    check(!calls.made && !calls.reads);
}

void retention() {
    Counts calls;
    Running host{assemble(baseline(calls))};
    Running foreign{assemble(baseline(calls))};
    std::vector<Context> retained;
    for (int i = 0; i < 63; ++i)
        retained.push_back(host.context());
    std::uintptr_t address{};
    {
        auto lease = [&] {
            auto last = host.context();
            auto& count = host.state->slots.back()->leases;
            count = Entry::max_leases;
            check_error(last.acquire(), Code::resource_exhausted);
            count = 0;
            auto pin = last.acquire().value();
            address = reinterpret_cast<std::uintptr_t>(&pin.caller());
            check_error(foreign.registry.list(pin.caller()), Code::permission_denied);
            check(host.registry.list(pin.caller())->size() == 6);
            last.invalidate();
            last.invalidate();
            check_error(last.acquire(), Code::permission_denied);
            return pin;
        }();
        check_error(Boundary::admit(host.state, Sim::issue()), Code::resource_exhausted);
        check_error(host.registry.invoke<SystemInfoRead>(lease.caller()), Code::permission_denied);
    }
    check(!host.state->slots.back());
    auto replacement = host.context(8);
    auto pin = replacement.acquire().value();
    check(reinterpret_cast<std::uintptr_t>(&pin.caller()) == address);
    check_error(host.registry.invoke<SystemInfoRead>(pin.caller()), Code::permission_denied);
    check(!calls.made && !calls.reads);
    std::weak_ptr<State> weak;
    {
        auto survivor = [&] {
            Running transient{assemble(baseline(calls))};
            weak = transient.state;
            return transient.context().acquire().value();
        }();
        check(weak.lock()->evaluate(discover(survivor.caller())) == Reason::invalidated);
    }
    check(weak.expired());
}

void concurrent_invalidation() {
    Counts calls;
    Running host{assemble(baseline(calls))};
    auto first = host.context();
    auto second = host.context();
    Gate gate;
    calls.gate = &gate;
    auto work = std::async(std::launch::async, [&] {
        auto lease = first.acquire().value();
        check(host.state->decide(discover(lease.caller())) == Decision::allow);
        auto result = host.registry.invoke<SystemOsRead>(lease.caller());
        check(host.state->evaluate(discover(lease.caller())) == Reason::invalidated);
        check_error(first.acquire(), Code::permission_denied);
        return result;
    });
    gate.wait();
    first.invalidate();
    auto lease = second.acquire().value();
    check(host.registry.list(lease.caller())->size() == 6);
    gate.release();
    check_error(joined(work), Code::permission_denied);
    check(calls.reads == 1);
    calls.gate = nullptr;
    check(host.registry.invoke<SystemOsRead>(lease.caller()).has_value());
    check(calls.made == 1 && calls.reads == 2);
}
} // namespace

int main() {
    principals();
    admission();
    retention();
    concurrent_invalidation();
}
