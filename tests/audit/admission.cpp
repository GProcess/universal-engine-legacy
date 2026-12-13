#include "../security/check.hpp"
#include "audit/coordinator.hpp"
#include "check.hpp"

namespace {
using namespace audit_test;
using universal::StopRequestOutcome;

void ordering(bool stop, bool first, std::size_t fail = 0) {
    security_test::Counts calls;
    security_test::Running host(security_test::assemble(security_test::baseline(calls)));
    auto context = host.context();
    auto lease = context.acquire().value();
    Sink sink;
    sink.fail_at = fail;
    Journal journal(sink, instance, time_source);
    check(journal.start().has_value());
    int effects = 0;
    {
        Coordinator attempt(host.registry, lease.caller(), journal);
        check(attempt.prepare(binding).has_value());
        auto changed = binding;
        ++changed.parameters;
        check(!attempt.commit(changed));
        changed = binding;
        ++changed.context;
        check(!attempt.commit(changed));
        changed = binding;
        ++changed.effects;
        check(!attempt.commit(changed));
        auto interrupt = [&] {
            if (stop)
                check(host.runtime->request_stop() == StopRequestOutcome::accepted);
            else
                context.invalidate();
        };
        if (first)
            interrupt();
        bool committed = attempt.commit(binding).has_value();
        check(committed != first);
        if (!first)
            interrupt();
        check(!attempt.commit(binding));
        if (committed) {
            ++effects;
            auto delivered = attempt.finish(Outcome::succeeded);
            check(delivered.has_value() == !fail);
            check(!attempt.finish(Outcome::succeeded));
        } else {
            check(attempt.abort(stop ? Reason::cancelled : Reason::revoked).has_value());
        }
    }
    check(effects == (first ? 0 : 1) && journal.status().pins == 0);
    check(journal.status().synchronized == (fail ? fail - 1 : first ? 2u : 3u));
    check((journal.status().health == Health::degraded) == (fail != 0));
    Codec codec;
    auto line = [&](std::size_t i) { return codec.decode(sink.saved[i].data()).value(); };
    check(std::holds_alternative<Intent>(line(0).payload));
    if (first)
        check(std::holds_alternative<Aborted>(line(1).payload));
    else if (fail != 2) {
        check(std::holds_alternative<Committed>(line(1).payload));
        if (!fail)
            check(std::get<Completed>(line(2).payload).outcome == Outcome::succeeded);
    }
    if (!stop)
        check(host.runtime->request_stop() == StopRequestOutcome::accepted);
    check(host.runtime->finish_stop().has_value());
}

void pending(bool stop) {
    security_test::Counts calls;
    security_test::Running host(security_test::assemble(security_test::baseline(calls)));
    auto context = host.context();
    auto lease = context.acquire().value();
    Sink sink;
    Journal journal(sink, instance, time_source);
    check(journal.start().has_value());
    sink.block = true;
    std::jthread worker([&] {
        Coordinator attempt(host.registry, lease.caller(), journal);
        check(attempt.prepare(binding).has_value());
        check(!attempt.commit(binding));
    });
    sink.entered.acquire();
    if (stop)
        check(host.runtime->request_stop() == StopRequestOutcome::accepted);
    else
        context.invalidate();
    sink.block = false;
    sink.resume.release();
    worker.join();
    check(journal.reconcile().has_value() && !journal.status().pins);
    if (!stop)
        check(host.runtime->request_stop() == StopRequestOutcome::accepted);
    check(host.runtime->finish_stop().has_value());
}

void revoked(bool loss) {
    security_test::Counts calls;
    security_test::Running host(security_test::assemble(security_test::baseline(calls)));
    auto context = host.context();
    auto lease = context.acquire().value();
    Sink sink;
    Journal journal(sink, instance, time_source);
    check(journal.start().has_value());
    {
        Coordinator attempt(host.registry, lease.caller(), journal);
        check(attempt.prepare(binding).has_value());
        if (loss) {
            sink.fail_at = 2;
            check(!journal.record(1, Loaded{1}));
        } else
            tick += lifetime;
        check(!attempt.commit(binding));
    }
    check(host.runtime->request_stop() == StopRequestOutcome::accepted);
    check(host.runtime->finish_stop().has_value());
}
} // namespace
int main() {
    for (bool stop : {false, true}) {
        ordering(stop, false);
        ordering(stop, true);
        pending(stop);
        revoked(stop);
    }
    ordering(false, false, 2);
    ordering(false, false, 3);
}
