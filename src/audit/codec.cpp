#include "codec.hpp"

#include <yyjson.h>

#include <charconv>
#include <cstring>
#include <memory>

namespace universal::audit {
namespace {
static_assert(YYJSON_VERSION_HEX == 0x000c00);

bool shape(yyjson_val* value, unsigned depth) noexcept {
    if (yyjson_is_arr(value)) {
        return false;
    }
    if (!yyjson_is_obj(value)) {
        return true;
    }
    if (depth > 8 || yyjson_obj_size(value) > 32) {
        return false;
    }
    std::size_t index, size;
    yyjson_val *key, *child;
    yyjson_obj_foreach(value, index, size, key, child) {
        // Lookup returns the first decoded key, including any embedded NUL.
        if (yyjson_obj_getn(value, yyjson_get_str(key), yyjson_get_len(key)) != child ||
            !shape(child, depth + 1)) {
            return false;
        }
    }
    return true;
}

using namespace std::literals;
constexpr std::array kinds{
    "identity.authenticated"sv, "identity.rejected"sv,       "identity.invalidated"sv,
    "authorization.denied"sv,   "authorization.uncertain"sv, "authorization.failure"sv,
    "policy.loaded"sv,          "policy.rejected"sv,         "operation.intent"sv,
    "operation.committed"sv,    "operation.completed"sv,     "operation.aborted"sv,
    "operation.read"sv,         "provider.quarantined"sv,    "runtime.started"sv,
    "runtime.stopped"sv,        "audit.degraded"sv,          "audit.recovered"sv,
    "audit.suppressed"sv,       "audit.retention.applied"sv};
static_assert(kinds.size() == std::variant_size_v<Payload>);
constexpr std::array operations{"system.os.read"sv,
                                "system.cpu.read"sv,
                                "system.memory.read"sv,
                                "system.uptime.read"sv,
                                "system.hostname.read"sv,
                                "system.info.read"sv,
                                "runtime.logging.level.set"sv,
                                "runtime.shutdown"sv};
constexpr std::array reasons{"invalid"sv,   "expired"sv,     "revoked"sv,  "denied"sv,
                             "uncertain"sv, "unavailable"sv, "capacity"sv, "timeout"sv,
                             "cancelled"sv, "integrity"sv,   "internal"sv};
constexpr std::array outcomes{"succeeded"sv, "failed"sv, "cancelled"sv, "indeterminate"sv};
constexpr std::array states{"running"sv, "stopped"sv, "failed"sv};

std::string_view text(yyjson_val* v) noexcept {
    if (!yyjson_is_str(v))
        return {};
    return {yyjson_get_str(v), yyjson_get_len(v)};
}

// One field list drives both directions. Count consumed keys to reject unknowns.
struct Fields {
    yyjson_val* input{};
    yyjson_mut_doc* doc{};
    yyjson_mut_val* output{};
    std::size_t count{};

    bool complete() const {
        return !input || yyjson_obj_size(input) == count;
    }
    yyjson_val* take(const char* key) {
        ++count;
        return yyjson_obj_get(input, key);
    }
    bool put(const char* key, std::string_view s) {
        return yyjson_mut_obj_add_strn(doc, output, key, s.data(), s.size());
    }
    bool field(const char* key, Token& t) {
        if (input) {
            auto value = text(take(key));
            if (value.size() != t.size())
                return false;
            std::memcpy(t.data(), value.data(), t.size());
        }
        std::string_view value(t.data(), t.size());
        return value.find_first_not_of("0123456789abcdef") == value.npos &&
               (input || put(key, value));
    }
    bool field(const char* key, Id& n, bool nonzero = true) {
        if (input) {
            auto* v = take(key);
            if (!yyjson_is_raw(v))
                return false;
            const auto* first = yyjson_get_raw(v);
            const auto* last = first + yyjson_get_len(v);
            auto result = std::from_chars(first, last, n);
            if (result.ec != std::errc{} || result.ptr != last ||
                (last - first > 1 && *first == '0'))
                return false;
        }
        return (!nonzero || n) && (input || yyjson_mut_obj_add_uint(doc, output, key, n));
    }
    template <class T> bool symbol(const char* key, T& value, const auto& names) {
        if (input) {
            auto s = text(take(key));
            for (std::size_t i = 0; i < names.size(); ++i)
                if (names[i] == s) {
                    value = static_cast<T>(i);
                    return true;
                }
            return false;
        }
        auto index = static_cast<std::size_t>(value);
        return index < names.size() && put(key, names[index]);
    }
    bool field(const char* key, Operation& v) {
        return symbol(key, v, operations);
    }
    bool field(const char* key, Reason& v) {
        return symbol(key, v, reasons);
    }
    bool field(const char* key, Outcome& v) {
        return symbol(key, v, outcomes);
    }
    bool field(const char* key, State& v) {
        return symbol(key, v, states);
    }
    template <class T> bool field(const char* key, std::optional<T>& v) {
        if (input && yyjson_obj_get(input, key))
            v.emplace();
        return !v || field(key, *v);
    }
};

bool fields(Fields& f, Authenticated& p) {
    return f.field("request", p.request) && f.field("context", p.context);
}
bool fields(Fields& f, Rejected& p) {
    return f.field("request", p.request) && f.field("reason", p.reason);
}
bool fields(Fields& f, Invalidated& p) {
    return f.field("context", p.context) && f.field("reason", p.reason);
}
bool fields(Fields& f, Denied& p) {
    return f.field("request", p.request) && f.field("context", p.context) && f.field("op", p.op) &&
           f.field("reason", p.reason);
}
bool fields(Fields& f, Uncertain& p) {
    return f.field("request", p.request) && f.field("context", p.context) && f.field("op", p.op) &&
           f.field("reason", p.reason);
}
bool fields(Fields& f, Failure& p) {
    return f.field("request", p.request) && f.field("op", p.op) && f.field("reason", p.reason);
}
bool fields(Fields& f, Loaded& p) {
    return f.field("policy", p.policy) && f.field("request", p.request);
}
bool fields(Fields& f, PolicyRejected& p) {
    return f.field("request", p.request) && f.field("reason", p.reason);
}
bool fields(Fields& f, Intent& p) {
    return f.field("request", p.request) && f.field("attempt", p.attempt) &&
           f.field("context", p.context) && f.field("policy", p.policy) && f.field("op", p.op) &&
           f.field("target", p.target);
}
bool fields(Fields& f, Committed& p) {
    return f.field("attempt", p.attempt);
}
bool fields(Fields& f, Completed& p) {
    return f.field("attempt", p.attempt) && f.field("outcome", p.outcome) &&
           f.field("reason", p.reason) && (p.outcome != Outcome::succeeded || !p.reason);
}
bool fields(Fields& f, Aborted& p) {
    return f.field("attempt", p.attempt) && f.field("reason", p.reason);
}
bool fields(Fields& f, Read& p) {
    return f.field("request", p.request) && f.field("context", p.context) && f.field("op", p.op) &&
           f.field("target", p.target);
}
bool fields(Fields& f, Quarantined& p) {
    return f.field("provider", p.provider) && f.field("reason", p.reason) &&
           f.field("attempt", p.attempt);
}
bool fields(Fields& f, Started& p) {
    return f.field("state", p.state) && p.state == State::running;
}
bool fields(Fields& f, Stopped& p) {
    return f.field("state", p.state) && f.field("reason", p.reason) && p.state != State::running;
}
bool fields(Fields& f, Degraded& p) {
    return f.field("reason", p.reason) && f.field("lost", p.lost, false);
}
bool fields(Fields& f, Recovered& p) {
    return f.field("lost", p.lost, false);
}
bool fields(Fields& f, Suppressed& p) {
    return f.field("count", p.count) && f.field("reason", p.reason) && f.field("source", p.source);
}
bool fields(Fields& f, RetentionApplied& p) {
    return f.field("first", p.first) && f.field("last", p.last) && f.field("count", p.count) &&
           p.first <= p.last && p.count == p.last - p.first + 1 && p.count <= 4;
}

bool envelope(Fields& f, Event& e) {
    Id version = 1;
    auto index = e.payload.index();
    if (!f.field("v", version) || version != 1 || !f.symbol("kind", index, kinds) ||
        !f.field("instance", e.instance) || !f.field("run", e.run) || !f.field("seq", e.seq) ||
        !f.field("utc_us", e.utc_us, false) || e.utc_us > max_utc_us ||
        !f.field("mono_us", e.mono_us, false) || e.mono_us > INT64_MAX)
        return false;
    Fields payload;
    if (f.input) {
        payload.input = f.take("payload");
        if (!yyjson_is_obj(payload.input))
            return false;
        constexpr auto factories = []<std::size_t... I>(std::index_sequence<I...>) {
            return std::array{
                +[]() -> Payload { return std::variant_alternative_t<I, Payload>{}; }...};
        }(std::make_index_sequence<kinds.size()>{});
        e.payload = factories[index]();
    } else {
        payload.doc = f.doc;
        payload.output = yyjson_mut_obj_add_obj(f.doc, f.output, "payload");
        if (!payload.output)
            return false;
    }
    return std::visit([&](auto& p) { return fields(payload, p); }, e.payload) &&
           payload.complete() && f.complete();
}
} // namespace

std::optional<Operation> identify(std::string_view name) noexcept {
    for (std::size_t i = 0; i < operations.size(); ++i)
        if (operations[i] == name)
            return static_cast<Operation>(i);
    return std::nullopt;
}

Codec::Codec(std::size_t capacity) noexcept
    : capacity_(capacity <= pool_bytes && yyjson_version() == YYJSON_VERSION_HEX ? capacity : 0) {
}

std::string_view Codec::encode(Event event) noexcept {
    yyjson_alc allocator{};
    if (!yyjson_alc_pool_init(&allocator, pool_.data(), capacity_))
        return {};
    std::unique_ptr<yyjson_mut_doc, decltype(&yyjson_mut_doc_free)> doc(
        yyjson_mut_doc_new(&allocator), yyjson_mut_doc_free);
    if (!doc)
        return {};
    auto* root = yyjson_mut_obj(doc.get());
    Fields f{nullptr, doc.get(), root};
    if (!root || !envelope(f, event))
        return {};
    yyjson_mut_doc_set_root(doc.get(), root);
    std::size_t length{};
    auto* bytes = yyjson_mut_write_opts(doc.get(), 0, &allocator, &length, nullptr);
    if (!bytes || length >= record_bytes)
        return {};
    std::memcpy(output_.data(), bytes, length);
    output_[length] = '\n';
    return {output_.data(), length + 1};
}

bool Codec::read(std::string_view line, Event* event) noexcept {
    if (line.empty() || line.size() > record_bytes || line.back() != '\n' ||
        line.find_first_of("\r\n\0", 0, 3) != line.size() - 1 || line.starts_with("\xef\xbb\xbf"))
        return false;
    yyjson_alc allocator{};
    if (!yyjson_alc_pool_init(&allocator, pool_.data(), capacity_))
        return false;
    // Non-insitu input is copied. Bypass yyjson's numeric conversions.
    std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> doc(
        yyjson_read_opts(const_cast<char*>(line.data()), line.size() - 1, YYJSON_READ_NUMBER_AS_RAW,
                         &allocator, nullptr),
        yyjson_doc_free);
    if (!doc)
        return false;
    auto* root = yyjson_doc_get_root(doc.get());
    Fields f{root};
    return yyjson_is_obj(root) && shape(root, 1) && (!event || envelope(f, *event));
}

bool Codec::valid_shape(std::string_view line) noexcept {
    return read(line, nullptr);
}
std::optional<Event> Codec::decode(std::string_view line) noexcept {
    Event event;
    if (!read(line, &event))
        return std::nullopt;
    return event;
}
} // namespace universal::audit
