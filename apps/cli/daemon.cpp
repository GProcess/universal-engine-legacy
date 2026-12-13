#include "foreground.hpp"
#include "audit/coordinator.hpp"
#include "system_policy.hpp"
#include <universal/native_system_provider.hpp>

#include <atomic>
#include <cstdio>
#include <thread>

#ifndef _WIN32
#include "audit/linux.hpp"
#include <charconv>
#include <unistd.h>
#endif

namespace universal::cli {
namespace {
int refuse(const char* reason) {
    std::fprintf(stderr, "Daemon refused: %s\n", reason);
    return 1;
}

// Start first and drain last. Keep the writer alive for the actual terminal outcome.
struct HostAudit final : RuntimeComponent, detail::QuarantineObserver {
    audit::Journal* journal;
    std::optional<ShutdownContext> shutdown;
    std::atomic<bool> lost{};

    explicit HostAudit(audit::Journal* sink) : journal(sink) {
    }

    Result<void> start(std::stop_token) override {
        if (journal && (!journal->start() || !journal->record(1, audit::Loaded{1})))
            return std::unexpected(Error{ErrorCode::unavailable});
        return {};
    }

    void quarantined(std::size_t provider) noexcept override {
        if (journal && !journal->record(1, audit::Quarantined{provider + 1, audit::Reason::internal}))
            lost = true;
    }

    Result<void> stop(const ShutdownContext& context) override {
        shutdown = context;
        if (journal && !journal->reconcile())
            lost = true;
        return {};
    }

    bool finish(RuntimeSnapshot snapshot) {
        if (journal) {
            const bool failed = snapshot.state == RuntimeState::failed;
            audit::Stopped terminal{failed ? audit::State::failed : audit::State::stopped};
            if (failed)
                terminal.reason = snapshot.failure_code == ErrorCode::timeout
                                      ? audit::Reason::timeout : audit::Reason::internal;
            if (!journal->record(1, terminal))
                lost = true;
            journal->close();
        }
        if (shutdown && audit::Clock::now() >= shutdown->deadline) {
            std::fputs("Shutdown exceeded the shared cooperative deadline.\n", stderr);
            return false;
        }
        return !lost;
    }
};

int run(const security::Evidence& owner, audit::Journal* journal) {
    auto audit_component = std::make_unique<HostAudit>(journal);
    auto& events = *audit_component;
    auto plan = security::system_plan(make_native_system_provider,
                                      security::FactoryEffects::construction_only);
    plan.observer = &events;
    // Neither experimental composition admits clients or enables Runtime grants.
    auto composition = security::Boundary::compose(owner, std::move(plan));
    if (!composition)
        return refuse("security composition rejected");
    std::vector<RuntimeComponentEntry> components;
    components.push_back({std::move(audit_component), ComponentRequirement::essential});
    components.push_back({std::move(composition->registry), ComponentRequirement::essential});
    auto made = make_runtime({}, std::move(components));
    if (!made)
        return refuse("Runtime construction failed");
    auto& runtime = **made;
    std::mutex mutex;
    std::condition_variable changed;
    bool done = false, received = false;
    std::jthread receiver([&](std::stop_token token) {
        std::stop_callback release(token, wake_receiver);
        received = receive_stop(runtime);
        std::lock_guard lock(mutex);
        done = true;
        changed.notify_one();
    });

    auto started = runtime.start();
    if (started == StartOutcome::running) {
        if (journal && !journal->record(1, audit::Started{audit::State::running})) {
            events.lost = true;
            (void)runtime.request_stop();
        }
        if (runtime.snapshot().state == RuntimeState::running) {
            std::fprintf(stderr, "Experimental foreground running. No clients. %s\n",
                         journal ? "Local ext4 audit active." : "Durable audit unavailable.");
            std::unique_lock lock(mutex);
            while (!done) {
                if (!journal) {
                    changed.wait(lock, [&] { return done; });
                    break;
                }
                using namespace std::chrono;
                const auto expiry = system_clock::time_point{
                    microseconds{static_cast<std::int64_t>(journal->next_expiry())}};
                if (changed.wait_until(lock, expiry, [&] { return done; }))
                    break;
                lock.unlock();
                if (!journal->reconcile()) {
                    events.lost = true;
                    (void)runtime.request_stop();
                    break;
                }
                lock.lock();
            }
        }
    }
    receiver.request_stop();
    receiver.join();
    const auto stopped = runtime.finish_stop();
    const bool delivered = events.finish(runtime.snapshot());
    if (!received || !stopped || !delivered) {
        std::fputs("Experimental host failed. Check native controls, Runtime and audit storage.\n",
                   stderr);
        return 1;
    }
    if (audit::Coordinator::enabled(runtime, audit::Level::info))
        std::fputs("Experimental foreground stopped.\n", stderr);
    return 0;
}
} // namespace

int daemon(int argc, char** argv) try {
    if (argc < 4 || std::string_view(argv[3]) != "--experimental")
        return refuse("official operation unavailable. Experimental mode requires --experimental");
    if (!install_controls())
        return refuse("native stop controls unavailable");
    auto owner = security::Process::inspect();
    if (!owner)
        return refuse("privileged, restricted or unverifiable process profile");
#ifdef _WIN32
    if (argc != 4)
        return refuse("unexpected experimental arguments");
    return run(*owner, nullptr);
#else
    if (argc != 6)
        return refuse("expected private ext4 directory descriptor and instance ID");
    const std::string_view descriptor(argv[4]), id(argv[5]);
    int fd{};
    auto parsed = std::from_chars(descriptor.data(), descriptor.data() + descriptor.size(), fd);
    audit::Token instance{};
    if (parsed.ec != std::errc{} || parsed.ptr != descriptor.data() + descriptor.size() ||
        fd < 3 || id.size() != instance.size() ||
        id.find_first_not_of("0123456789abcdef") != id.npos)
        return refuse("invalid audit descriptor or instance ID");
    std::copy(id.begin(), id.end(), instance.begin());
    struct stat directory {};
    if (fstat(fd, &directory) || !S_ISDIR(directory.st_mode))
        return refuse("expected an inherited directory handle");
    audit::LinuxStore store(fd);
    ::close(fd);
    audit::Journal journal(store, instance);
    return run(*owner, &journal);
#endif
} catch (...) {
    return refuse("foreground initialization or execution failed");
}
} // namespace universal::cli
