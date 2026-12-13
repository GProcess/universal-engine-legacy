#include "../security/check.hpp"
#include "audit/coordinator.hpp"
#include "check.hpp"

#ifdef UNIVERSAL_TEST_FOREGROUND
#include "foreground.hpp"
#include <csignal>
#endif

#ifdef __linux__
#include "audit/linux.hpp"
#include <fcntl.h>
#include <filesystem>
#include <unistd.h>
#endif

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
    auto plan = security_test::baseline(calls);
    plan.controls.set_logging = true;
    security_test::Running host(security_test::assemble(std::move(plan)));
    auto context = host.context();
    auto lease = context.acquire().value();
    Sink sink;
    Journal journal(sink, instance, time_source);
    check(journal.start().has_value());
    sink.block = true;
    std::jthread worker([&] {
        Coordinator attempt(host.registry, lease.caller(), journal);
        check(!attempt.control(1, 1, 1, Level::off).applied);
    });
    sink.entered.acquire();
    if (stop)
        check(host.runtime->request_stop() == StopRequestOutcome::accepted);
    else
        context.invalidate();
    sink.block = false;
    sink.resume.release();
    worker.join();
    check(Coordinator::enabled(*host.runtime, Level::info));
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

#ifdef __linux__
// Real synchronized evidence and real mutations, with a simulated owner only.
void durable_controls() {
    char directory[] = "controls-XXXXXX";
    check(mkdtemp(directory) != nullptr);
    const int fd = open(directory, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    check(fd >= 0);
    {
        LinuxStore store(fd);
        Journal journal(store, instance);
        check(journal.start().has_value());
        security_test::Counts calls;
        auto plan = security_test::baseline(calls);
        plan.controls = {true, true};
        security_test::Running host(security_test::assemble(std::move(plan)));
        auto context = host.context();
        auto lease = context.acquire().value();
        {
            Coordinator logging(host.registry, lease.caller(), journal);
            auto result = logging.control(1, 1, 1, Level::off);
            check(result.applied && result.audit);
        }
        check(!Coordinator::enabled(*host.runtime, Level::critical));
        {
            Coordinator stop(host.registry, lease.caller(), journal);
            auto result = stop.control(2, 1, 1, {});
            check(result.applied && result.audit);
        }
        check(host.runtime->snapshot().stop_requested);
        check(host.runtime->finish_stop().has_value());
        check(journal.status().synchronized == 6);
        journal.close();
    }
    {
        LinuxStore reopened(fd);
        Journal recovered(reopened, instance);
        check(recovered.start().has_value() && recovered.status().used > 0);
        recovered.close();
    }
    close(fd);
    std::filesystem::remove_all(directory);
}
#endif

void controls(bool shutdown, std::size_t fail) {
    security_test::Counts calls;
    auto plan = security_test::baseline(calls);
    plan.controls = {!shutdown, shutdown};
    security_test::Running host(security_test::assemble(std::move(plan)));
    auto context = host.context();
    auto lease = context.acquire().value();
    Sink sink;
    Journal journal(sink, instance, time_source);
    check(journal.start().has_value());
    auto apply = [&](Id request, bool stop) {
        Coordinator visit(host.registry, lease.caller(), journal);
        return visit.control(request, 1, 1, stop ? std::nullopt : std::optional{Level::off});
    };
    check(Coordinator::enabled(*host.runtime, Level::info));
    check(!Coordinator::enabled(*host.runtime, Level::debug));
    check(!apply(1, !shutdown).applied);
    check(sink.writes == 1);
    sink.fail_at = fail;
    const auto result = apply(2, shutdown);
    check(result.applied == (fail != 2));
    check(result.audit.has_value() == !fail);
    check(host.runtime->snapshot().stop_requested == (shutdown && result.applied));
    check(Coordinator::enabled(*host.runtime, Level::critical) == (shutdown || !result.applied));
    if (!fail && !shutdown) {
        check(apply(3, false).applied);
        check(sink.writes == 7);
    }
    if (fail || shutdown)
        check(!apply(4, shutdown).applied);
    check(host.runtime->request_stop() == (shutdown && result.applied
                                              ? StopRequestOutcome::already_requested
                                              : StopRequestOutcome::accepted));
    check(host.runtime->finish_stop().has_value());
}
} // namespace
int main(int argc, char** argv) {
#ifdef UNIVERSAL_TEST_FOREGROUND
    if (argc == 2) {
        check(universal::cli::install_controls());
        security_test::Counts calls;
        security_test::Running host(security_test::assemble(security_test::baseline(calls)));
        Sink sink;
        Journal journal(sink, instance, time_source);
        check(journal.start().has_value());
        sink.block = true;
        std::jthread writer([&] { check(journal.record(1, Loaded{1}).has_value()); });
        sink.entered.acquire();
        std::jthread receiver([&] { check(universal::cli::receive_stop(*host.runtime)); });
#ifdef _WIN32
        (void)argv;
        universal::cli::wake_receiver();
#else
        check(std::raise(std::string_view(argv[1]) == "INT" ? SIGINT : SIGTERM) == 0);
#endif
        auto accepted = host.runtime->wait_for_stop_request();
        check(accepted && accepted->stop_requested);
        receiver.join();
        sink.resume.release();
        writer.join();
        check(host.runtime->finish_stop().has_value());
        return 0;
    }
#else
    (void)argc;
    (void)argv;
#endif
#ifdef __linux__
    durable_controls();
#endif
    for (bool shutdown : {false, true})
        for (auto fail : {0u, 2u, 3u, 4u})
            controls(shutdown, fail);
    for (bool stop : {false, true}) {
        ordering(stop, false);
        ordering(stop, true);
        pending(stop);
        revoked(stop);
    }
    ordering(false, false, 2);
    ordering(false, false, 3);
}
