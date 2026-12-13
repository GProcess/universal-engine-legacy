#include "check.hpp"
#ifdef __linux__
#include "audit/linux.hpp"
#include <fcntl.h>
#include <filesystem>
#include <unistd.h>
#endif

namespace {
using namespace audit_test;
void codec() {
    Codec c;
    check(identify("system.os.read") == Operation::os && !identify("untrusted"));
    check(reason_for(Error::expired) == Reason::expired &&
          reason_for(Error::corrupt) == Reason::integrity);
    const std::array<Payload, 20> cases{Authenticated{1, 2},
                                        Rejected{1, Reason::invalid},
                                        Invalidated{1, Reason::expired},
                                        Denied{1, 2, Operation::info, Reason::denied},
                                        Uncertain{1, {}, {}, Reason::uncertain},
                                        Failure{1, {}, Reason::internal},
                                        Loaded{1},
                                        PolicyRejected{{}, Reason::invalid},
                                        Intent{1, 2, 3, 4, Operation::shutdown, 5},
                                        Committed{2},
                                        Completed{2, Outcome::failed, Reason::timeout},
                                        Aborted{2, Reason::cancelled},
                                        Read{1, 2, Operation::os, {}},
                                        Quarantined{1, Reason::integrity, 2},
                                        Started{State::running},
                                        Stopped{State::stopped, {}},
                                        Degraded{Reason::capacity, 0},
                                        Recovered{UINT64_MAX},
                                        Suppressed{2, Reason::capacity, 1},
                                        RetentionApplied{1, 2, 2}};
    const char* names[] = {
        "identity.authenticated", "identity.rejected",       "identity.invalidated",
        "authorization.denied",   "authorization.uncertain", "authorization.failure",
        "policy.loaded",          "policy.rejected",         "operation.intent",
        "operation.committed",    "operation.completed",     "operation.aborted",
        "operation.read",         "provider.quarantined",    "runtime.started",
        "runtime.stopped",        "audit.degraded",          "audit.recovered",
        "audit.suppressed",       "audit.retention.applied"};
    auto event = [](Payload p) { return Event{instance, instance, UINT64_MAX, 0, 1, p}; };
    for (std::size_t i = 0; i < cases.size(); ++i) {
        auto wire = std::string(c.encode(event(cases[i])));
        check(wire.contains(names[i]));
        auto parsed = c.decode(wire);
        check(parsed && parsed->payload.index() == i && c.encode(*parsed) == wire);
        auto at = wire.find("\"payload\":{") + 11;
        check(!c.decode(std::string(wire).insert(at, "\"unexpected\":1,")));
        check(!c.decode(std::string(wire).replace(at, wire.size() - at - 3, "")));
        check(!c.decode(std::string(wire).insert(1, "\"\\u0076\":1,")));
    }
    for (Payload p : std::array<Payload, 8>{
             Loaded{0}, Completed{1, Outcome::succeeded, Reason::invalid}, Started{State::failed},
             Stopped{State::running, {}}, RetentionApplied{3, 2, 1}, RetentionApplied{1, 2, 1},
             Rejected{1, static_cast<Reason>(99)}, Read{1, 1, static_cast<Operation>(99), {}}})
        check(c.encode(event(p)).empty());
    auto linked = c.decode(c.encode(event(Loaded{1, 2})));
    check(linked && std::get<Loaded>(linked->payload).request == 2);
    auto line = std::string(c.encode(event(Loaded{1})));
    auto replace = [&](std::string_view old, std::string_view value) {
        return std::string(line).replace(line.find(old), old.size(), value);
    };
    for (auto n : {"0", "-1", "18446744073709551616", "1e0", "1.0", "01", "false", "null", "\"1\"",
                   "1e9999999999999"})
        check(!c.decode(replace("18446744073709551615", n)));
    check(!c.decode(replace("18446744073709551615", std::string(3500, '9'))));
    check(!c.decode(replace("policy.loaded", "unknown")));
    check(!c.decode(replace("\"utc_us\":0", "\"utc_us\":253402300800000000")));
    check(!c.decode(replace("\"mono_us\":1", "\"mono_us\":18446744073709551615")));
    check(!c.decode(replace("aaaa", "AAaa")));
    check(!c.decode(replace("\"policy\":1", "\"policy\":1,\"pol\\u0069cy\":2")));
    check(!c.decode(line + line) && !c.decode(replace("\n", "\r\n")) &&
          !c.decode("\xef\xbb\xbf" + line));
    check(!c.decode(replace("\n", "")));
    check(!c.valid_shape("{\"x\":\"\xc0\x80\"}\n"));
    check(!c.valid_shape("{\"x\":\"\\ud800\"}\n"));
    line.insert(0, record_bytes - line.size(), ' ');
    check(c.decode(line) && !c.decode(" " + line));
    line[0] = 0;
    check(!c.decode(line));
    std::string nested = "{}";
    for (int i = 1; i <= 8; ++i) {
        nested = "{\"x\":" + nested + "}";
        check(c.valid_shape(nested + "\n") == (i < 8));
    }
    std::string members = "{";
    for (int i = 0; i < 33; ++i) {
        members += "\"" + std::to_string(i) + "\":1";
        check(c.valid_shape(members + "}\n") == (i < 32));
        members += ",";
    }
    check(!c.valid_shape(std::string(4095, '[') + "\n"));

    Codec tiny(128);
    check(tiny.encode(event(Loaded{1})).empty() && !tiny.decode(c.encode(event(Loaded{1}))));
}
void reservations() {
    Sink sink;
    Journal j(sink, instance, time_source);
    check(j.start().has_value());
    std::vector<Proof> live;
    for (Id i = 0; i < 64; ++i) {
        auto key = binding;
        key.context = i / 4 + 1;
        live.push_back(j.prepare(key).value());
        if (i == 3)
            check(!j.prepare(binding));
    }
    check(!j.prepare({1, 99, 1, Operation::logging, 2, 3, 4}));
    check(j.status().reserved == 64 * 2 * record_bytes && !j.rotate());
    tick += lifetime;
    auto fresh = j.prepare(binding);
    check(!live[0].abort(Reason::invalid));
    live.clear();
    check(fresh && j.status().pins == 1);
    check(fresh->abort(Reason::cancelled).has_value() && !j.status().pins);
    for (Id i = 1; i <= 64; ++i)
        check(j.record(i, Loaded{i}).has_value());
    check(!j.status().losses);
    const auto synced = j.status().synchronized;
    check(j.record(65, Read{1, 2, Operation::os, {}}) == std::unexpected(Error::saturated));
    check(!j.status().losses);
    check(j.record(65, Rejected{1, Reason::invalid}) == std::unexpected(Error::saturated));
    check(j.status().losses == 1);
    check(j.record(65, Loaded{1}) == std::unexpected(Error::saturated));
    check(j.status().losses == 2 && j.status().synchronized == synced && j.status().sources == 64 &&
          j.status().health == Health::healthy);
    check(j.record(1, Loaded{1}).has_value() && j.status().losses == 2);
    check(!j.record(1, Committed{1}));
}
void faults() {
    Sink sink;
    Journal exhausted(sink, instance, time_source, 128);
    check(exhausted.start() == std::unexpected(Error::codec) && !sink.writes);
    for (std::size_t extra : {0, 1}) {
        sink.used = segment_bytes - health_bytes - 3 * record_bytes + extra;
        Journal j(sink, instance, time_source);
        check(j.start().has_value());
        check(j.prepare(binding).has_value() == (extra == 0));
        check(j.reconcile().has_value() && !j.status().pins && !j.status().reserved);
    }
    sink.used = segment_bytes - health_bytes;
    {
        Journal full(sink, instance, time_source);
        check(full.start().has_value());
        check(full.prepare(binding) == std::unexpected(Error::saturated) && !full.status().losses);
        check(full.record(1, Authenticated{1, 2}) == std::unexpected(Error::saturated));
        check(full.status().losses == 1 && full.status().health == Health::healthy);
    }
    sink.used = 0;
    sink.fail_at = sink.writes + 1;
    Journal j(sink, instance, time_source);
    check(j.start().has_value() && !j.prepare(binding));
    check(j.status().health == Health::degraded && !j.status().pins && !j.record(1, Loaded{1}));
    sink.fail_at = sink.writes + 1;
    check(!j.restore() && j.status().health == Health::degraded);
    sink.fail_at = 0;
    check(j.restore().has_value() && j.status().health == Health::healthy &&
          j.status().synchronized == 1);
    Journal clock(sink, instance, time_source);
    check(clock.start().has_value() && clock.record(1, Loaded{2}).has_value());
    --*wall;
    check(clock.record(1, Loaded{3}) == std::unexpected(Error::clock));
    wall.reset();
    Journal missing(sink, instance, time_source);
    check(!missing.start());
    wall = 1000000;
}
void blocked() {
    Sink sink;
    Journal j(sink, instance, time_source);
    check(j.start().has_value());
    sink.block = true;
    std::jthread worker([&] { check(!j.prepare(binding)); });
    sink.entered.acquire();
    check(j.status().reserved == 3 * record_bytes);
    std::vector<std::jthread> queued;
    for (Id i = 1; i < 64; ++i)
        queued.emplace_back([&, i] { check(!j.record(i, Loaded{i})); });
    while (j.status().calls != 64)
        std::this_thread::yield();
    check(j.record(1, Read{1, 2, Operation::os, {}}) == std::unexpected(Error::saturated));
    check(!j.status().losses);
    check(j.record(1, Rejected{1, Reason::invalid}) == std::unexpected(Error::saturated));
    check(j.record(1, Loaded{1}) == std::unexpected(Error::saturated));
    check(j.status().losses == 2 && j.status().calls == 64 &&
          j.status().health == Health::healthy && !j.status().synchronized);
    j.close();
    sink.resume.release();
    worker.join();
    queued.clear();
    check(!j.status().calls && !j.status().pins);
}

#ifdef __linux__
namespace fs = std::filesystem;
struct Directory {
    std::string path = (fs::current_path() / "audit-XXXXXX").string();
    int fd;
    Directory() {
        check(mkdtemp(path.data()) != nullptr);
        fd = open(path.c_str(), O_DIRECTORY | O_RDONLY | O_CLOEXEC);
        check(fd >= 0);
    }
    ~Directory() {
        close(fd);
        fs::remove_all(path);
    }
    void add(const char* name, std::string_view bytes) {
        int f = openat(fd, name, O_WRONLY | O_APPEND | O_CREAT | O_NOFOLLOW, 0600);
        check(f >= 0 && write(f, bytes.data(), bytes.size()) == static_cast<ssize_t>(bytes.size()));
        close(f);
    }
    std::expected<void, Error> recover() {
        LinuxStore store(fd);
        Journal j(store, instance, time_source);
        return j.start();
    }
};
void native() {
    Directory d;
    {
        LinuxStore store(d.fd), other(d.fd);
        Journal j(store, instance, time_source), conflict(other, instance, time_source);
        check(j.start().has_value() && !conflict.start());
        for (Id i = 1; i <= 5; ++i) {
            check(j.record(1, Loaded{i}).has_value());
            if (i < 5)
                check(j.rotate().has_value());
        }
        check(!fs::exists(fs::path(d.path) / "1.jsonl") &&
              fs::exists(fs::path(d.path) / "5.jsonl"));
    }
    check(d.recover().has_value());
    *wall += retention_us - 1;
    check(d.recover().has_value() && fs::exists(fs::path(d.path) / "2.jsonl"));
    ++*wall;
    check(d.recover().has_value());
    check(!fs::exists(fs::path(d.path) / "5.jsonl"));
    check(d.recover().has_value());
    {
        LinuxStore store(d.fd);
        Journal j(store, instance, time_source);
        check(j.start().has_value());
        check(linkat(d.fd, "6.jsonl", d.fd, "alias", 0) == 0);
        check(!j.record(1, Loaded{1}) && j.status().health == Health::degraded);
        check(unlinkat(d.fd, "alias", 0) == 0);
    }
    d.add("6.jsonl", "{\"v\":");
    check(d.recover() == std::unexpected(Error::incomplete));
    auto size = fs::file_size(fs::path(d.path) / "6.jsonl");
    d.add("6.jsonl", "x\n");
    check(d.recover() == std::unexpected(Error::corrupt));
    check(fs::file_size(fs::path(d.path) / "6.jsonl") == size + 2);
    Directory bad;
    check(symlinkat("other", bad.fd, "1.jsonl") == 0 && !bad.recover());
    check(unlinkat(bad.fd, "1.jsonl", 0) == 0);
    check(mkfifoat(bad.fd, "1.jsonl", 0600) == 0 && !bad.recover());
    check(unlinkat(bad.fd, "1.jsonl", 0) == 0);
    check(fchmod(bad.fd, 0755) == 0 && !bad.recover());
    check(fchmod(bad.fd, 0700) == 0);
    bad.add("2.jsonl", "");
    check(bad.recover() == std::unexpected(Error::interrupted));
    bad.add("4.jsonl", "");
    check(bad.recover() == std::unexpected(Error::corrupt));
    Directory restored;
    {
        LinuxStore store(restored.fd);
        Journal journal(store, instance, time_source);
        check(journal.start().has_value());
        check(journal.record(1, Degraded{Reason::unavailable, 1}).has_value());
        check(!journal.prepare(binding) && journal.restore().has_value());
        check(journal.record(1, PolicyRejected{{}, Reason::invalid}).has_value());
    }
    check(restored.recover().has_value());
    Directory invalidated;
    {
        LinuxStore store(invalidated.fd);
        Journal j(store, instance, time_source);
        check(j.start().has_value());
        auto live = j.prepare(binding);
        check(live.has_value() && j.prepare(binding).has_value());
        check(j.status().pins == 2);
        check(j.record(1, Degraded{Reason::unavailable, 1}).has_value());
        check(!j.status().pins && !j.status().reserved && !live->abort(Reason::cancelled));
        check(j.restore() == std::unexpected(Error::unresolved));
        check(j.status().health == Health::degraded);
    }
    check(invalidated.recover() == std::unexpected(Error::unresolved));
    Directory pinned;
    {
        LinuxStore store(pinned.fd);
        Journal j(store, instance, time_source);
        check(j.start().has_value());
        auto proof = j.prepare(binding);
        check(proof.has_value());
        *wall += retention_us;
        check(j.record(1, Loaded{1}) == std::unexpected(Error::saturated));
        check(j.status().losses == 1 && j.status().health == Health::healthy);
        check(fs::exists(fs::path(pinned.path) / "1.jsonl"));
        check(proof->abort(Reason::expired).has_value());
        check(!fs::exists(fs::path(pinned.path) / "1.jsonl"));
    }
    check(pinned.recover().has_value());
    Directory pending;
    {
        LinuxStore store(pending.fd);
        Journal j(store, instance, time_source);
        check(j.start().has_value() && j.prepare(binding).has_value());
    }
    check(pending.recover() == std::unexpected(Error::unresolved));
}
void recovery() {
    Codec codec;
    auto row = [&](Id seq, Payload payload) {
        return std::string(codec.encode({instance, instance, seq, *wall, seq, payload}));
    };
    Directory d;
    d.add("1.jsonl", row(1, Intent{1, 1, 1, 1, Operation::logging, {}}));
    d.add("1.jsonl", row(2, Committed{1}));
    check(d.recover() == std::unexpected(Error::unresolved));
    d.add("1.jsonl", row(3, Completed{1, Outcome::indeterminate, {}}));
    check(d.recover().has_value());
    d.add("1.jsonl", row(4, Aborted{1, Reason::expired}));
    check(d.recover() == std::unexpected(Error::corrupt));
    Directory interior;
    interior.add("1.jsonl", row(1, Loaded{1}) + "bad\n" + row(2, Loaded{2}));
    check(interior.recover() == std::unexpected(Error::corrupt));
    Directory ordered;
    ordered.add("1.jsonl", row(1, Loaded{1}) + row(1, Loaded{2}));
    check(ordered.recover() == std::unexpected(Error::corrupt));
    Directory cap;
    for (int i = 1; i <= 5; ++i)
        cap.add((std::to_string(i) + ".jsonl").c_str(), "");
    check(cap.recover() == std::unexpected(Error::corrupt));
    Directory large;
    large.add("1.jsonl", "");
    check(truncate((fs::path(large.path) / "1.jsonl").c_str(), segment_bytes + 1) == 0);
    check(!large.recover());
}
#endif
} // namespace
int main() {
    codec();
    reservations();
    faults();
    blocked();
#ifdef __linux__
    native();
    recovery();
#endif
}
