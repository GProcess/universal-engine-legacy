#include "foreground.hpp"
#include "system_policy.hpp"
#include <universal/native_system_provider.hpp>

#ifdef UNIVERSAL_IPC
#include <universal/ipc.hpp>
#endif

#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <thread>

#ifdef UNIVERSAL_HOST_AUDIT
#include "audit/coordinator.hpp"
#include "audit/linux.hpp"
#include <atomic>
#include <charconv>
#include <unistd.h>
#endif

namespace universal::cli {
namespace {
int refuse(const char* reason) {
    std::fprintf(stderr, "Daemon refused: %s\n", reason);
    return 1;
}

#ifdef UNIVERSAL_HOST_AUDIT
// Start first and drain last. Keep the writer alive for the actual terminal outcome.
struct HostAudit final : RuntimeComponent, detail::QuarantineObserver {
    audit::Journal& journal;
    std::optional<ShutdownContext> shutdown;
    std::atomic<bool> lost{};

    explicit HostAudit(audit::Journal& sink) : journal(sink) {
    }

    Result<void> start(std::stop_token) override {
        if (!journal.start() || !journal.record(1, audit::Loaded{1}))
            return std::unexpected(Error{ErrorCode::unavailable});
        return {};
    }

    void quarantined(std::size_t provider) noexcept override {
        if (!journal.record(1, audit::Quarantined{provider + 1, audit::Reason::internal}))
            lost = true;
    }

    Result<void> stop(const ShutdownContext& context) override {
        shutdown = context;
        if (!journal.reconcile())
            lost = true;
        return {};
    }

    bool finish(RuntimeSnapshot snapshot) {
        const bool failed = snapshot.state == RuntimeState::failed;
        audit::Stopped terminal{failed ? audit::State::failed : audit::State::stopped};
        if (failed)
            terminal.reason = snapshot.failure_code == ErrorCode::timeout
                                  ? audit::Reason::timeout : audit::Reason::internal;
        if (!journal.record(1, terminal))
            lost = true;
        journal.close();
        if (shutdown && audit::Clock::now() >= shutdown->deadline) {
            std::fputs("Shutdown exceeded the shared cooperative deadline.\n", stderr);
            return false;
        }
        return !lost;
    }
};

int run(const security::Evidence& owner, std::string_view instance, audit::Journal& journal) {
    constexpr auto status = "Local ext4 audit active.";
#else
int run(const security::Evidence& owner, std::string_view instance = {}) {
    constexpr auto status = "Durable audit unavailable.";
#endif
    std::vector<RuntimeComponentEntry> components;
    auto plan = security::system_plan(make_native_system_provider,
                                      security::FactoryEffects::construction_only);
#ifdef UNIVERSAL_HOST_AUDIT
    auto audit_component = std::make_unique<HostAudit>(journal);
    auto& events = *audit_component;
    plan.observer = &events;
    components.push_back({std::move(audit_component), ComponentRequirement::essential});
#endif
    // Protocol compatibility never enters Registry or enables Runtime grants.
    auto composition = security::Boundary::compose(owner, std::move(plan));
    if (!composition)
        return refuse("security composition rejected");
    components.push_back({std::move(composition->registry), ComponentRequirement::essential});
    auto made = make_runtime({}, std::move(components));
    if (!made)
        return refuse("Runtime construction failed");
    auto& runtime = **made;
    std::mutex mutex;
    std::condition_variable changed;
    bool done = false, received = false;
    std::stop_source shutdown;
    std::jthread receiver([&](std::stop_token token) {
        std::stop_callback release(token, wake_receiver);
        received = receive_stop(runtime);
        shutdown.request_stop();
        std::lock_guard lock(mutex);
        done = true;
        changed.notify_one();
    });

    bool listener_failed = false;
    std::jthread listener;
    auto started = runtime.start();
    if (started == StartOutcome::running) {
#ifdef UNIVERSAL_HOST_AUDIT
        if (!journal.record(1, audit::Started{audit::State::running})) {
            events.lost = true;
            (void)runtime.request_stop();
        }
#endif
        if (runtime.snapshot().state == RuntimeState::running) {
            std::fprintf(stderr, "Experimental foreground running. %s\n", status);
#ifdef UNIVERSAL_IPC
            if (!instance.empty()) {
                listener = std::jthread([&](std::stop_token token) {
                    // Also cancel on stack unwinding before the receiver is joined.
                    std::stop_callback cancel(token, [&] { shutdown.request_stop(); });
                    auto result = ipc::serve_until_stopped(instance, shutdown.get_token(),
                        []() noexcept { std::fputs("Experimental hello listening.\n", stderr); });
                    if (result != std::unexpected(ipc::Error::cancelled)) {
                        listener_failed = true;
                        wake_receiver();
                    }
                });
            }
#else
            (void)instance;
#endif
            std::unique_lock lock(mutex);
#ifdef UNIVERSAL_HOST_AUDIT
            while (!done) {
                using namespace std::chrono;
                const auto expiry = system_clock::time_point{
                    microseconds{static_cast<std::int64_t>(journal.next_expiry())}};
                if (changed.wait_until(lock, expiry, [&] { return done; }))
                    break;
                lock.unlock();
                if (!journal.reconcile()) {
                    events.lost = true;
                    (void)runtime.request_stop();
                    break;
                }
                lock.lock();
            }
#else
            changed.wait(lock, [&] { return done; });
#endif
        }
    }
    shutdown.request_stop();
    receiver.request_stop();
    receiver.join();
    if (listener.joinable())
        listener.join();
    if (listener_failed)
        std::fputs("Experimental hello listener failed. Check instance ownership.\n", stderr);
    const auto stopped = runtime.finish_stop();
    bool failed = listener_failed || !received || !stopped;
#ifdef UNIVERSAL_HOST_AUDIT
    if (!events.finish(runtime.snapshot()))
        failed = true;
#endif
    if (failed) {
        std::fputs("Experimental host failed. Check native controls, Runtime and configured storage.\n",
                   stderr);
        return 1;
    }
#ifdef UNIVERSAL_HOST_AUDIT
    if (!audit::Coordinator::enabled(runtime, audit::Level::info))
        return 0;
#endif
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
#ifndef UNIVERSAL_HOST_AUDIT
#ifdef UNIVERSAL_IPC
    if (argc == 6 && std::string_view(argv[4]) == "--instance" && argv[5][0])
        return run(*owner, argv[5]);
#endif
    if (argc != 4)
        return refuse("unexpected experimental arguments");
    return run(*owner);
#else
    bool listen = false;
#ifdef UNIVERSAL_IPC
    listen = argc == 7 && std::string_view(argv[5]) == "--instance";
#endif
    if (argc != 6 && !listen)
        return refuse("expected private ext4 directory descriptor and instance ID");
    const std::string_view descriptor(argv[4]), id(argv[argc - 1]);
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
    return run(*owner, listen ? id : std::string_view{}, journal);
#endif
} catch (...) {
    return refuse("foreground initialization or execution failed");
}
} // namespace universal::cli
