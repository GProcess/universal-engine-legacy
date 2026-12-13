#include "journal.hpp"
#include <algorithm>
#include <ctime>
#include <utility>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>

#include <bcrypt.h>
#elif defined(__linux__)
#include <sys/random.h>
#endif

namespace universal::audit {
namespace {
constexpr auto per_attempt = 3 * record_bytes;
constexpr auto ordinary = segment_bytes - health_bytes;
bool random_run(Token& token) noexcept {
    std::array<unsigned char, 16> bytes{};
#ifdef _WIN32
    if (BCryptGenRandom(nullptr, bytes.data(), static_cast<ULONG>(bytes.size()),
                        BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0)
        return false;
#elif defined(__linux__)
    if (getrandom(bytes.data(), bytes.size(), 0) != static_cast<ssize_t>(bytes.size()))
        return false;
#else
    return false;
#endif
    constexpr char digits[] = "0123456789abcdef";
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        token[2 * i] = digits[bytes[i] >> 4];
        token[2 * i + 1] = digits[bytes[i] & 15];
    }
    return true;
}
std::optional<Id> utc_now() noexcept {
    timespec ts{};
    if (std::timespec_get(&ts, TIME_UTC) != TIME_UTC || ts.tv_sec < 0 ||
        ts.tv_sec > 253402300799LL || ts.tv_nsec < 0 || ts.tv_nsec >= 1000000000)
        return {};
    return static_cast<Id>(ts.tv_sec) * 1000000 + static_cast<Id>(ts.tv_nsec) / 1000;
}
} // namespace

Clock::time_point TimeSource::now() const noexcept {
    return tick ? *tick : Clock::now();
}
std::optional<Id> TimeSource::utc() const noexcept {
    return wall ? *wall : utc_now();
}

Journal::Journal(Store& store, Token instance, TimeSource time, std::size_t capacity) noexcept
    : store_(store), time_(time), instance_(instance), codec_(capacity) {
}

Journal::Call::Call(Journal& owner, bool required) noexcept : journal(owner) {
    std::lock_guard lock(owner.admission_);
    if (owner.state_.health != Health::healthy)
        refusal = Error::unavailable;
    else if (owner.state_.calls == 64) {
        if (required)
            owner.count_loss();
        refusal = Error::saturated;
    } else
        ++owner.state_.calls;
}
Journal::Call::~Call() {
    if (!refusal) {
        std::lock_guard lock(journal.admission_);
        --journal.state_.calls;
        journal.discard_invalidated();
    }
}
// Admission locked. A writer may still be resolving a pending abort.
// Release only volatile reservations after it leaves. Recovery still checks
// the stored intents and refuses unresolved evidence.
void Journal::discard_invalidated() noexcept {
    if (state_.calls || (state_.health != Health::degraded && state_.health != Health::closed))
        return;
    for (auto& slot : slots_)
        if (slot.attempt && !slot.consumed)
            release(slot);
}
// Admission locked. A refused required event is lost even when the writer is healthy.
void Journal::count_loss() noexcept {
    if (state_.losses != UINT64_MAX)
        ++state_.losses;
}
void Journal::lose() noexcept {
    if (state_.health != Health::closed)
        state_.health = Health::degraded;
    count_loss();
    if (generation_ != UINT64_MAX)
        ++generation_;
    discard_invalidated();
}
std::unexpected<Error> Journal::failure(Error error) noexcept {
    std::lock_guard lock(admission_);
    lose();
    return std::unexpected(error);
}
std::expected<void, Error> Journal::start() noexcept {
    return initialize(false);
}
std::expected<void, Error> Journal::restore() noexcept {
    return initialize(true);
}
std::expected<void, Error> Journal::initialize(bool restoring) noexcept {
    Id lost{};
    std::lock_guard writer(writer_);
    {
        std::lock_guard lock(admission_);
        if (restoring) {
            if (!started_ || state_.health != Health::degraded || state_.pins || state_.calls ||
                generation_ == UINT64_MAX)
                return std::unexpected(Error::unavailable);
            lost = state_.losses;
            state_.health = Health::cold;
        } else if (state_.health != Health::cold)
            return std::unexpected(Error::unavailable);
    }
    if (!restoring && !random_run(run_))
        return failure(Error::unavailable);
    if (!restoring)
        origin_ = time_.now();
    if (origin_ < Clock::time_point{})
        return failure(Error::clock);
    if (!codec_.decode(codec_.encode({instance_, run_, 1, 0, 0, Recovered{0}})))
        return failure(Error::codec);
    auto inventory = store_.recover(codec_, instance_);
    if (!inventory)
        return failure(inventory.error());
    if (!inventory->count || inventory->count > segment_count || inventory->used > segment_bytes)
        return failure(Error::corrupt);
    if (restoring &&
        (inventory->latest < inventory_.latest || inventory->first != inventory_.first ||
         inventory->count != inventory_.count || inventory->used < inventory_.used))
        return failure(Error::corrupt);
    inventory_ = *inventory;
    auto result = maintain(0);
    if (!result) {
        if (status().health == Health::cold)
            return failure(result.error());
        return result;
    }
    if (restoring) {
        if (auto probe = write(Recovered{lost}); !probe)
            return probe;
    }
    std::lock_guard lock(admission_);
    if (state_.health != Health::cold)
        return std::unexpected(Error::unavailable);
    state_.used = inventory_.used;
    oldest_utc_ = inventory_.oldest.value_or(0);
    latest_utc_ = inventory_.latest;
    started_ = true;
    state_.health = Health::healthy;
    return {};
}
void Journal::release(Slot& slot) noexcept {
    state_.reserved -= 2 * record_bytes;
    --state_.pins;
    slot = {};
}
void Journal::expire(Clock::time_point now) noexcept {
    for (auto& slot : slots_)
        if (slot.attempt && !slot.consumed && !slot.pending &&
            (now < slot.start || now - slot.start >= lifetime))
            slot.pending = Reason::expired;
}
Status Journal::status() noexcept {
    std::lock_guard lock(admission_);
    return state_;
}
void Journal::close() noexcept {
    std::lock_guard lock(admission_);
    state_.health = Health::closed;
    discard_invalidated();
}

// Writer only. The admission lock never spans encoding, storage or a writer wait.
std::expected<void, Error> Journal::write(Payload payload) noexcept {
    auto utc = time_.utc();
    auto now = time_.now();
    if (!utc || *utc < inventory_.latest || *utc > max_utc_us || now < origin_)
        return failure(Error::clock);
    auto elapsed = static_cast<Id>(
        std::chrono::duration_cast<std::chrono::microseconds>(now - origin_).count());
    if (elapsed < mono_)
        return failure(Error::clock);
    if (sequence_ == UINT64_MAX)
        return failure(Error::unavailable);
    auto line = codec_.encode({instance_, run_, ++sequence_, *utc, elapsed, payload});
    if (line.empty())
        return failure(Error::codec);
    if (line.size() > segment_bytes - inventory_.used || !store_.append_and_sync(line, *utc))
        return failure(Error::io);
    if (!inventory_.oldest)
        inventory_.oldest = *utc;
    inventory_.latest = *utc;
    inventory_.used += line.size();
    mono_ = elapsed;
    std::lock_guard lock(admission_);
    state_.used = inventory_.used;
    oldest_utc_ = *inventory_.oldest;
    latest_utc_ = *utc;
    ++state_.synchronized;
    return {};
}

// Destructors and expiry only flag abandoned attempts. Resolve them on the writer.
std::expected<void, Error> Journal::drain() noexcept {
    for (auto& slot : slots_) {
        Id attempt;
        Reason reason;
        {
            std::lock_guard lock(admission_);
            if (state_.health != Health::healthy)
                return std::unexpected(Error::unavailable);
            if (!slot.pending)
                continue;
            attempt = slot.attempt;
            reason = *slot.pending;
        }
        auto saved = write(Aborted{attempt, reason});
        std::lock_guard lock(admission_);
        release(slot);
        if (!saved)
            return saved;
    }
    return {};
}

std::expected<void, Error> Journal::maintain(std::size_t needed, bool force) noexcept {
    {
        std::lock_guard lock(admission_);
        expire(time_.now());
        if (state_.health != Health::cold && state_.health != Health::healthy)
            return std::unexpected(Error::unavailable);
    }
    if (status().health != Health::cold) {
        if (auto result = drain(); !result)
            return result;
    }
    const auto utc = time_.utc();
    if (!utc || *utc < inventory_.latest || *utc > max_utc_us)
        return failure(Error::clock);
    // Remove complete oldest segments only. An applied receipt follows the directory sync.
    for (std::size_t step = 0; step <= segment_count + 1; ++step) {
        bool aged = inventory_.oldest && *utc >= *inventory_.oldest &&
                    *utc - *inventory_.oldest >= retention_us;
        bool full;
        {
            std::lock_guard lock(admission_);
            full = inventory_.used + state_.reserved + needed > ordinary;
            if (!aged && !force && !full)
                return {};
            if (state_.pins)
                return std::unexpected(Error::saturated);
        }
        bool retire = aged || inventory_.count == segment_count;
        if (retire &&
            (sequence_ == UINT64_MAX || ((!aged || inventory_.count == 1) &&
                                         inventory_.first == UINT64_MAX - (inventory_.count - 1))))
            return failure(Error::unavailable);
        if (retire && inventory_.used > segment_bytes - record_bytes)
            return failure(Error::saturated);
        auto first = inventory_.first;
        auto updated = store_.rotate(retire);
        if (!updated) {
            if (updated.error() == Error::saturated && !aged)
                return std::unexpected(Error::saturated);
            return failure(updated.error());
        }
        inventory_ = *updated;
        if (retire) {
            if (auto result = write(RetentionApplied{first, first, 1}); !result)
                return result;
        } else {
            std::lock_guard lock(admission_);
            state_.used = inventory_.used;
            force = false;
        }
    }
    return failure(Error::corrupt);
}

std::expected<Proof, Error> Journal::prepare(Binding binding) noexcept {
    return prepare_bound(binding, nullptr, nullptr);
}
std::expected<Proof, Error> Journal::prepare_bound(Binding binding, const void* association,
                                                   const void* registry) noexcept {
    Call call(*this);
    if (call.refusal)
        return std::unexpected(*call.refusal);
    std::lock_guard writer(writer_);
    if (!binding.request || !binding.context || !binding.policy ||
        (binding.target && !*binding.target) || binding.operation > Operation::shutdown ||
        static_cast<int>(binding.operation) < 0)
        return std::unexpected(Error::codec);
    if (auto result = maintain(per_attempt); !result)
        return std::unexpected(result.error());
    std::size_t index{};
    Id attempt{};
    Clock::time_point start;
    {
        std::lock_guard lock(admission_);
        start = time_.now();
        if (start < origin_) {
            lose();
            return std::unexpected(Error::clock);
        }
        if (state_.health != Health::healthy || next_ == UINT64_MAX)
            return std::unexpected(Error::unavailable);
        auto count = std::ranges::count_if(slots_, [&](const Slot& s) {
            return s.attempt && (s.binding.context == binding.context ||
                                 (association && s.association == association));
        });
        if (count >= 4 || state_.pins == slots_.size())
            return std::unexpected(Error::saturated);
        while (slots_[index].attempt)
            ++index;
        attempt = ++next_;
        state_.reserved += per_attempt;
        ++state_.pins;
    }
    auto saved = write(Intent{binding.request, attempt, binding.context, binding.policy,
                              binding.operation, binding.target});
    std::lock_guard lock(admission_);
    state_.reserved -= record_bytes;
    auto& slot = slots_[index];
    slot = {attempt, binding, start, association, registry, false, {}};
    if (!saved || state_.health != Health::healthy) {
        release(slot);
        return std::unexpected(saved ? Error::unavailable : saved.error());
    }
    const auto end = time_.now();
    if (end < start || end - start >= lifetime) {
        slot.pending = Reason::expired;
        return std::unexpected(Error::expired);
    }
    return Proof(*this, index, attempt, generation_);
}

std::expected<void, Error> Journal::record(Id source, Payload payload) noexcept {
    // Correlated phases and retention receipts can only originate in the writer.
    if (!source || std::holds_alternative<Intent>(payload) ||
        std::holds_alternative<Committed>(payload) || std::holds_alternative<Completed>(payload) ||
        std::holds_alternative<Aborted>(payload) || std::holds_alternative<Recovered>(payload) ||
        std::holds_alternative<RetentionApplied>(payload))
        return std::unexpected(Error::unavailable);
    const bool required = !std::holds_alternative<Read>(payload);
    Call call(*this, required);
    if (call.refusal)
        return std::unexpected(*call.refusal);
    std::lock_guard writer(writer_);
    if (codec_.encode({instance_, run_, 1, 0, 0, payload}).empty())
        return std::unexpected(Error::codec);
    if (std::holds_alternative<Degraded>(payload)) {
        {
            std::lock_guard lock(admission_);
            if (state_.health != Health::healthy)
                return std::unexpected(Error::unavailable);
            lose();
        }
        // Health traffic may use the protected tail, without recursive reporting.
        return write(payload);
    }
    {
        std::lock_guard lock(admission_);
        if (state_.health != Health::healthy)
            return std::unexpected(Error::unavailable);
        auto end = sources_.begin() + static_cast<std::ptrdiff_t>(state_.sources);
        if (std::find(sources_.begin(), end, source) == end) {
            if (state_.sources == sources_.size()) {
                if (required)
                    count_loss();
                return std::unexpected(Error::saturated);
            }
            sources_[state_.sources++] = source;
        }
    }
    if (auto result = maintain(record_bytes); !result) {
        if (required && result.error() == Error::saturated) {
            std::lock_guard lock(admission_);
            // A failed retention guarantee already went through lose().
            if (state_.health == Health::healthy)
                count_loss();
        }
        return result;
    }
    return write(payload);
}
std::expected<void, Error> Journal::rotate() noexcept {
    Call call(*this);
    if (call.refusal)
        return std::unexpected(*call.refusal);
    std::lock_guard writer(writer_);
    return maintain(0, true);
}
std::expected<void, Error> Journal::reconcile() noexcept {
    Call call(*this);
    if (call.refusal)
        return std::unexpected(*call.refusal);
    std::lock_guard writer(writer_);
    return maintain(0);
}

Proof::Proof(Journal& owner, std::size_t slot, Id attempt, Id generation) noexcept
    : owner_(&owner), slot_(slot), attempt_(attempt), generation_(generation) {
}
Proof::Proof(Proof&& other) noexcept
    : owner_(std::exchange(other.owner_, nullptr)), slot_(other.slot_), attempt_(other.attempt_),
      generation_(other.generation_) {
}
Proof::~Proof() {
    if (!owner_)
        return;
    std::lock_guard lock(owner_->admission_);
    auto& slot = owner_->slots_[slot_];
    if (slot.attempt != attempt_)
        return;
    if (slot.consumed) {
        owner_->lose();
        owner_->release(slot);
    } else if (!slot.pending)
        slot.pending = Reason::cancelled;
}
std::expected<void, Error> Proof::abort(Reason reason) noexcept {
    if (!owner_)
        return std::unexpected(Error::unavailable);
    {
        std::lock_guard lock(owner_->admission_);
        auto& slot = owner_->slots_[slot_];
        if (slot.attempt != attempt_ || slot.consumed)
            return std::unexpected(Error::unavailable);
        if (!slot.pending)
            slot.pending = reason;
    }
    return std::exchange(owner_, nullptr)->reconcile();
}
std::expected<void, Error> Proof::finish(Outcome outcome, std::optional<Reason> reason) noexcept {
    if (!owner_)
        return std::unexpected(Error::unavailable);
    auto& owner = *owner_;
    Journal::Call call(owner);
    if (call.refusal)
        return std::unexpected(*call.refusal);
    std::lock_guard writer(owner.writer_);
    auto& slot = owner.slots_[slot_];
    {
        std::lock_guard lock(owner.admission_);
        if (slot.attempt != attempt_ || !slot.consumed || owner.state_.health != Health::healthy)
            return std::unexpected(Error::unavailable);
    }
    auto saved = owner.write(Committed{attempt_});
    if (saved)
        saved = owner.write(Completed{attempt_, outcome, reason});
    std::lock_guard lock(owner.admission_);
    owner.release(slot);
    owner_ = nullptr;
    return saved;
}
} // namespace universal::audit
