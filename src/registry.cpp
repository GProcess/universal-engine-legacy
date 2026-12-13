#include "admission.hpp"
#include "identifier.hpp"

#ifdef UNIVERSAL_ENFORCEMENT_TEST
#include "enforcement_points.hpp"
#define UNIVERSAL_POINT(name) enforcement_test::point(enforcement_test::Phase::name)
#else
#define UNIVERSAL_POINT(name) ((void)0)
#endif
#include <universal/registry.hpp>

#include <algorithm>
#include <atomic>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <tuple>

namespace universal {
namespace {
using Code = ErrorCode;
using State = ProviderState;
using View = std::string_view;

auto fail(Code code) {
    return std::unexpected{Error{code}};
}

using identifier::valid;

bool valid(const std::vector<std::string>& names) {
    if (names.empty())
        return false;
    for (const auto& name : names)
        if (!valid(name) || std::ranges::count(names, name) != 1)
            return false;
    return true;
}

bool covers(const auto& whole, const auto& part) {
    return std::ranges::all_of(
        part, [&](const auto& name) { return std::ranges::find(whole, name) != whole.end(); });
}

template <class F>
Result<void> protect(F&& operation, bool& unexpected, bool* exception = nullptr) noexcept {
    try {
        return operation();
    } catch (const std::bad_alloc&) {
        if (exception)
            *exception = true;
        return fail(Code::resource_exhausted);
    } catch (...) {
        if (exception)
            *exception = true;
        unexpected = true;
        return fail(Code::internal_error);
    }
}

// Retain bounded trusted evidence. Do not copy arbitrary producer text into long-lived state.
void remember(std::optional<Error>& slot, Error&& error) {
    if (slot)
        return;
    if (error.operation().size() > 255 || error.message().size() > 1024)
        slot.emplace(error.code(), error.native_error());
    else
        slot.emplace(std::move(error));
}

} // namespace

std::string Contract::checked_id(View id) {
    return valid(id) ? std::string{id} : std::string{};
}

Provider::Provider(View id, View instance, std::unique_ptr<Storage> storage,
                   std::vector<Binding> bindings)
    : id_(valid(id) ? id : View{}), instance_(valid(instance, true) ? instance : View{}),
      storage_(std::move(storage)), bindings_(std::move(bindings)) {
}

struct Registry::Instance {
    detail::Event* waiters{};
    // A release between unlocking and waiting changes the observed value. The same
    // notification handles late stop-callback registration without taking either lock.
    std::atomic<std::uint64_t> generation{};
    void signal() noexcept {
        generation.fetch_add(1);
        generation.notify_all();
    }
    State state{State::inactive};
    bool busy{};
    std::optional<Code> quarantine_code{};
    std::size_t admitted{}, waiting{};
    std::optional<Error> first{}, cleanup{};
};

struct Registry::Data {
    struct Row {
        std::size_t contract, provider, binding;
    };
    // Non-null only after private review. The immutable adapter in options owns this state.
    detail::Admissions* secured{};
    Registry& owner;
    RegistryOptions options;
    std::vector<std::size_t> contract_index;
    std::vector<Row> rows;
    std::size_t types{};
    bool essential{};

    // Fixed topology above. Only the execution owner uses a provider's typed slot.
    std::mutex mutex;
    std::condition_variable drained;
    std::vector<Instance> instances;
    std::vector<Availability> availability;
    std::vector<std::size_t> published;
    std::stop_token token;
    bool started{};
    std::size_t visits{}, admitted{};

    Data(Registry& registry, RegistryOptions config) : owner(registry), options(std::move(config)) {
    }

    const Descriptor& descriptor(const Row& row) const {
        return options.contracts[row.contract].descriptor_;
    }

    Selector target(std::size_t i) const {
        const auto& p = options.providers[i];
        return {p.id_, p.instance_};
    }

    const Contract* lookup(View id) const {
        const auto& contracts = options.contracts;
        const auto it =
            std::ranges::lower_bound(contract_index, id, {}, [&](std::size_t i) -> View {
                return contracts[i].descriptor_.id;
            });
        if (it == contract_index.end() || contracts[*it].descriptor_.id != id)
            return nullptr;
        return &contracts[*it];
    }

    bool validate_contract(const Descriptor& d) const {
        const auto& req = d.requirements;
        if (!valid(d.id) || !valid(req.effects) || !valid(req.permissions) ||
            (req.kind != OperationKind::read && req.kind != OperationKind::write))
            return false;
        for (const auto& member : req.members) {
            if (!valid(member.id) ||
                std::ranges::count(req.members, member.id, &ContractReference::id) != 1)
                return false;
            const auto* c = lookup(member.id);
            if (!c || member.version != c->descriptor_.version)
                return false;
            const auto& child = c->descriptor_.requirements;
            // Direct leaves only. This also excludes every cycle, including self-reference.
            if (!child.members.empty() ||
                (req.kind == OperationKind::read && child.kind != req.kind) ||
                !covers(req.effects, child.effects) || !covers(req.permissions, child.permissions))
                return false;
        }
        return true;
    }

    Result<void> validate() {
        auto& contracts = options.contracts;
        auto& providers = options.providers;
        const auto& l = options.limits;
        constexpr auto max = static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max());
        if (l.bindings > std::vector<Description>{}.max_size() ||
            l.instances > std::vector<ProviderDiagnostics>{}.max_size() ||
            l.contracts > contracts.max_size() || l.instances > instances.max_size() ||
            l.instances > providers.max_size() || l.provider_types > providers.max_size() ||
            l.bindings > rows.max_size() || l.operations > max || l.per_instance > max)
            return fail(Code::invalid_argument);
        if (contracts.size() > l.contracts || providers.size() > l.instances)
            return fail(Code::resource_exhausted);
        std::size_t count = 0;
        for (const auto& p : providers) {
            if (p.bindings_.size() > l.bindings - count)
                return fail(Code::resource_exhausted);
            count += p.bindings_.size();
        }
        contract_index.resize(contracts.size());
        std::iota(contract_index.begin(), contract_index.end(), std::size_t{});
        std::ranges::sort(contract_index, {},
                          [&](std::size_t i) -> View { return contracts[i].descriptor_.id; });
        View previous;
        for (auto index : contract_index) {
            const auto& c = contracts[index];
            if (previous == c.descriptor_.id || !validate_contract(c.descriptor_))
                return fail(Code::invalid_argument);
            previous = c.descriptor_.id;
        }
        instances = std::vector<Instance>(providers.size());
        published.reserve(providers.size());
        rows.reserve(count);
        availability.resize(count, Availability::unknown);
        for (std::size_t i = 0; i < providers.size(); ++i) {
            auto& p = providers[i];
            if (p.id_.empty() || p.instance_.empty() || !p.storage_ || p.bindings_.empty() ||
                (p.activation != Activation::lazy && p.activation != Activation::eager &&
                 p.activation != Activation::disabled) ||
                (p.requirement != ComponentRequirement::optional &&
                 (p.requirement != ComponentRequirement::essential ||
                  p.activation != Activation::eager)))
                return fail(Code::invalid_argument);
            essential |= p.requirement == ComponentRequirement::essential;
            if (p.activation == Activation::disabled)
                instances[i].state = State::disabled;
            bool new_type = true;
            for (std::size_t j = 0; j < i; ++j) {
                if (providers[j].id_ != p.id_)
                    continue;
                new_type = false;
                if (providers[j].instance_ == p.instance_)
                    return fail(Code::invalid_argument);
            }
            if (new_type && ++types > l.provider_types)
                return fail(Code::resource_exhausted);
            for (std::size_t j = 0; j < p.bindings_.size(); ++j) {
                const auto& b = p.bindings_[j];
                const auto* c = lookup(b.ref_.id);
                if (!c || c->type_ != b.contract_ || c->descriptor_.version != b.ref_.version ||
                    p.storage_->type() != b.provider_)
                    return fail(Code::invalid_argument);
                for (const auto& member : c->descriptor_.requirements.members)
                    if (std::ranges::none_of(p.bindings_, [&](const Binding& other) {
                            return other.ref_.id == member.id;
                        }))
                        return fail(Code::invalid_argument);
                rows.push_back({static_cast<std::size_t>(c - contracts.data()), i, j});
            }
        }
        const auto key = [&](const Row& row) {
            const auto& p = providers[row.provider];
            return std::tuple<View, View, View>{descriptor(row).id, p.id_, p.instance_};
        };
        std::ranges::sort(rows, {}, key);
        if (std::ranges::adjacent_find(rows, {}, key) != rows.end())
            return fail(Code::invalid_argument);
        return {};
    }

    bool allow(Access access, const Caller* caller, Selector scope, View id = {},
               const Descriptor* contract = nullptr) const noexcept {
        try {
            return options.authority &&
                   options.authority({access, caller, scope, id, contract}) == Decision::allow;
        } catch (...) {
            return false;
        }
    }

    bool authorize(Access access, const Caller& caller, const Row& row) const {
        const auto& d = descriptor(row);
        const auto scope = target(row.provider);
        const auto check = [&](const Descriptor& item) {
            return (access != Access::inspect || allow(access, &caller, scope, item.id)) &&
                   allow(access, &caller, scope, item.id, &item);
        };
        if (!check(d))
            return false;
        for (const auto& member : d.requirements.members)
            if (!check(lookup(member.id)->descriptor_))
                return false;
        return true;
    }

    Result<const Row*> resolve(const Caller& caller, View id, Selector selector) const {
        if (!valid(id) || (selector.provider && !valid(*selector.provider)) ||
            (selector.instance && (!selector.provider || !valid(*selector.instance, true))))
            return fail(Code::invalid_argument);
        // Decide entitlement even for empty scopes, before touching the binding index.
        if (!allow(selector.instance ? Access::inspect : Access::resolve_scope, &caller, selector,
                   id))
            return fail(Code::permission_denied);
        const auto key = [&](const Row& row) {
            auto scope = target(row.provider);
            return std::tuple<View, View, View>{descriptor(row).id,
                                                selector.provider ? *scope.provider : View{},
                                                selector.instance ? *scope.instance : View{}};
        };
        const auto wanted =
            std::tuple{id, selector.provider.value_or(""), selector.instance.value_or("")};
        auto it = std::ranges::lower_bound(rows, wanted, {}, key);
        if (it == rows.end() || key(*it) != wanted)
            return fail(Code::not_found);
        if (it + 1 != rows.end() && key(*(it + 1)) == wanted)
            return fail(Code::ambiguous);
        if (!authorize(Access::inspect, caller, *it))
            return fail(Code::permission_denied);
        return &*it;
    }

    Availability status_of(const Row& row) const {
        const auto state = instances[row.provider].state;
        auto status = availability[static_cast<std::size_t>(&row - rows.data())];
        if (state == State::active && status == Availability::unknown)
            status = Availability::available;
        if (state == State::disabled)
            status = Availability::disabled;
        if (state == State::failed || state == State::stopped || state == State::stopping)
            status = Availability::unavailable;
        return status;
    }

    Description describe(const Row& row, Availability status) const {
        const auto& p = options.providers[row.provider];
        return {descriptor(row), p.id_, p.instance_, status};
    }

    Description snapshot(const Row& row) {
        Availability status;
        {
            std::lock_guard lock{mutex};
            status = status_of(row);
        }
        UNIVERSAL_POINT(copy);
        return describe(row, status);
    }

    Result<void> activate(std::size_t index, Visit* visit = nullptr) {
        const bool startup = !visit;
        auto& instance = instances[index];
        auto& p = options.providers[index];
        UNIVERSAL_POINT(activation);
        if (secured && visit) {
            if (auto result = visit->commit(instance, true); !result)
                return result;
        } else {
            std::lock_guard lock{mutex};
            if (!owner.commit_action(startup))
                return fail(Code::cancelled);
            instance.state = State::activating;
        }
        UNIVERSAL_POINT(activated);
        return construct(index, visit, p, instance);
    }

    // Loss of the bookkeeping lock after execution would leave ownership uncertain.
    Result<void> record(Visit& visit, const Row& row, Instance& instance, Result<void>& result,
                        bool threw, bool disclose) noexcept {
        UNIVERSAL_POINT(record);
        std::unique_lock lock{mutex};
        auto& observed = this->availability[static_cast<std::size_t>(&row - rows.data())];
        if (result || (visit.context && visit.execution.provider == Outcome::success))
            observed = Availability::available;
        if (result)
            return {};
        const auto code = result.error().code();
        if (code == Code::unsupported || code == Code::unavailable)
            observed = Availability::unavailable;
        const bool notify = threw && !instance.quarantine_code && secured && secured->observer;
        if (threw) {
            instance.state = State::failed;
            instance.quarantine_code = code;
        }
        remember(instance.first, std::move(result).error());
        if (notify) {
            lock.unlock();
            secured->observer->quarantined(row.provider);
        }
        return fail(disclose && !error_code_name(code).empty() ? code : Code::unavailable);
    }

    Result<void> construct(std::size_t index, Visit* visit, Provider& p,
                           Instance& instance) noexcept {
        bool threw = false, exception = false;
        auto result = protect([&] { return p.storage_->create(token); }, threw, &exception);
        if (visit)
            visit->activation = exception ? Outcome::exception
                                : result  ? Outcome::success
                                          : Outcome::returned_error;
        std::lock_guard lock{mutex};
        if (result) {
            published.push_back(index); // Capacity reserved before startup.
            instance.state = State::active;
            return {};
        }
        instance.state = State::failed;
        const auto code = result.error().code();
        remember(instance.first, std::move(result).error());
        return fail(code);
    }
};

Registry::Visit::Visit(Data& d, const Caller& user) noexcept : data(d), caller(user) {
    try {
        UNIVERSAL_POINT(admission);
        std::lock_guard lock{data.mutex};
        if (!data.started)
            return;
        if (auto* state = data.secured) {
            std::lock_guard guard{state->mutex};
            if (!data.owner.commit_action())
                return;
            refusal = Code::permission_denied;
            for (auto* entry : state->associations) {
                if (!entry || &entry->caller != &caller)
                    continue;
                if (!entry->valid || !entry->leases || !entry->owner)
                    return;
                if (data.visits >= detail::Admissions::calls ||
                    entry->requests >= detail::Admissions::per_context) {
                    refusal = Code::resource_exhausted;
                    return;
                }
                context = entry;
                ++entry->requests;
                break;
            }
            if (!context)
                return;
        } else if (!data.owner.commit_action()) {
            return;
        }
        ++data.visits;
        entered = true;
    } catch (const std::bad_alloc&) {
        refusal = Code::resource_exhausted;
    } catch (const std::system_error&) {
        refusal = Code::internal_error;
    }
}

Registry::Visit::~Visit() {
    if (!entered)
        return;
    std::lock_guard lock{data.mutex};
    if (reserved) {
        --data.admitted;
        --reserved->admitted;
        if (exclusive) {
            reserved->busy = false;
            if (context) {
                for (auto* event = reserved->waiters; event; event = event->instance_next)
                    event->signal();
            } else {
                reserved->signal();
            }
        }
    }
    if (context) {
        std::lock_guard guard{data.secured->mutex};
        --context->requests;
    }
    if (!--data.visits)
        data.drained.notify_all();
}

Result<void> Registry::Visit::acquire_secured() {
    auto& instance = *reserved;
    auto& state = *data.secured;
    // Both links are installed together, with no fallible step between them.
    struct Registration {
        Data& data;
        Instance& instance;
        detail::Association& context;
        detail::Event event{};
        bool linked{};

        void link() noexcept {
            event.context_next = std::exchange(context.waiters, &event);
            event.instance_next = std::exchange(instance.waiters, &event);
            ++instance.waiting;
            linked = true;
        }

        ~Registration() {
            if (!linked)
                return;
            std::lock_guard lock{data.mutex};
            std::lock_guard guard{data.secured->mutex};
            auto** a = &context.waiters;
            while (*a != &event)
                a = &(*a)->context_next;
            *a = event.context_next;
            auto** b = &instance.waiters;
            while (*b != &event)
                b = &(*b)->instance_next;
            *b = event.instance_next;
            --instance.waiting;
        }
    };

    for (;;) {
        UNIVERSAL_POINT(acquire);
        {
            Registration registration{data, instance, *context};
            {
                std::lock_guard lock{data.mutex};
                std::lock_guard guard{state.mutex};
                if (!context->valid)
                    return fail(Code::permission_denied);
                if (!data.owner.commit_action())
                    return fail(Code::cancelled);
                if (!instance.busy) {
                    instance.busy = exclusive = true;
                    return {};
                }
                joined_activation |=
                    instance.state == State::inactive || instance.state == State::activating;
                registration.link();
            }
            UNIVERSAL_POINT(linked);
            auto& event = registration.event;
            {
                std::stop_callback wake{data.token, [&event]() noexcept { event.signal(); }};
                UNIVERSAL_POINT(wait);
                // Closure can precede token dispatch. A late callback alone is no authority.
                if (data.owner.commit_action())
                    event.ready.wait(false);
                UNIVERSAL_POINT(woken);
            }
            UNIVERSAL_POINT(unlink);
        }
        UNIVERSAL_POINT(removed);
    }
}

std::mutex& Registry::Visit::registry_mutex() const noexcept {
    return data.mutex;
}

std::mutex& Registry::Visit::security_mutex() const noexcept {
    return data.secured->mutex;
}

Result<void> Registry::Visit::commit(Instance& instance, bool factory) {
    std::lock_guard lock{data.mutex};
    std::lock_guard guard{data.secured->mutex};
    if (!context->valid)
        return fail(Code::permission_denied);
    auto& stage = factory ? activation : execution.provider;
    if (!entered || reserved != &instance || !exclusive || !instance.busy ||
        stage != Outcome::none || instance.state != (factory ? State::inactive : State::active))
        return fail(Code::internal_error);
    // This dispatch admits reviewed reads only. Audited inert attempts use a separate visit.
    if (!data.owner.commit_action())
        return fail(Code::cancelled);
    stage = Outcome::committed;
    if (factory)
        instance.state = State::activating;
    return {};
}

Result<void> Registry::Visit::publish() noexcept try {
    UNIVERSAL_POINT(publication);
    {
        std::lock_guard lock{data.mutex};
        std::lock_guard guard{data.secured->mutex};
        if (!context->valid)
            return fail(Code::permission_denied);
        // Only a completed invocation or this call's failed factory represents an effect.
        const bool outcome = execution.provider == Outcome::success ||
                             execution.provider == Outcome::returned_error ||
                             execution.provider == Outcome::exception ||
                             activation == Outcome::returned_error ||
                             activation == Outcome::exception;
        if (!outcome && !data.owner.commit_action())
            return fail(Code::cancelled);
        published = true;
    }
    UNIVERSAL_POINT(published);
    return {};
} catch (const std::system_error&) {
    return fail(Code::internal_error);
}

Result<void> Registry::Visit::reserve(Instance& instance) {
    std::lock_guard lock{data.mutex};
    if (!data.owner.commit_action())
        return fail(Code::cancelled);
    if (data.admitted >= data.options.limits.operations ||
        instance.admitted >= data.options.limits.per_instance)
        return fail(Code::resource_exhausted);
    ++data.admitted;
    ++instance.admitted;
    reserved = &instance;
    return {};
}

Result<void> Registry::Visit::acquire() {
    if (context)
        return acquire_secured();
    auto& instance = *reserved;
    std::unique_lock lock{data.mutex};
    // Lazy activation is single-shot. Join the pending attempt only while queuing
    // before its outcome is published, even if the initiator still owns the slot later.
    joined_activation =
        instance.busy && (instance.state == State::inactive || instance.state == State::activating);
    while (instance.busy) {
        const auto observed = instance.generation.load();
        if (!data.owner.commit_action())
            return fail(Code::cancelled);
        ++instance.waiting;
        lock.unlock();
        {
            std::stop_callback wake{data.token, [&instance]() noexcept { instance.signal(); }};
            instance.generation.wait(observed);
        }
        lock.lock();
        --instance.waiting;
    }
    if (!data.owner.commit_action())
        return fail(Code::cancelled);
    instance.busy = exclusive = true;
    return {};
}

Result<std::unique_ptr<Registry>> Registry::secured(RegistryOptions options,
                                                    detail::Admissions* state) {
    const auto* adapter = options.authority.target<detail::Adapter>();
    if (!state || !adapter || !adapter->evaluate || adapter->state.get() != state)
        return fail(Code::invalid_argument);
    options.limits.operations = std::min(options.limits.operations, RegistryLimits{}.operations);
    options.limits.per_instance =
        std::min(options.limits.per_instance, RegistryLimits{}.per_instance);
    auto result = make_registry(std::move(options));
    if (result)
        (*result)->data_->secured = state;
    return result;
}

Registry::Registry(RegistryOptions options)
    : data_(std::make_unique<Data>(*this, std::move(options))) {
}
Registry::~Registry() = default;

Result<std::unique_ptr<Registry>> make_registry(RegistryOptions options) {
    try {
        std::unique_ptr<Registry> registry{new Registry{std::move(options)}};
        auto status = registry->data_->validate();
        if (!status)
            return std::unexpected{std::move(status).error()};
        return registry;
    } catch (const std::bad_alloc&) {
        return fail(Code::resource_exhausted);
    } catch (const std::length_error&) {
        return fail(Code::resource_exhausted);
    } catch (const std::system_error&) {
        return fail(Code::internal_error);
    }
}

bool Registry::requires_essential() const noexcept {
    return data_->essential;
}

Result<void> Registry::start(std::stop_token token) {
    auto& d = *data_;
    if (!commit_action(true))
        return {};
    d.token = token;
    for (std::size_t i = 0; i < d.instances.size(); ++i) {
        const auto& p = d.options.providers[i];
        if (p.activation != Activation::eager)
            continue;
        if (!commit_action(true))
            break;
        Result<void> result;
        if (d.allow(Access::startup, nullptr, d.target(i))) {
            result = d.activate(i);
            if (result)
                continue;
            if (result.error().code() == Code::cancelled && !commit_action(true))
                break;
        } else {
            if (!commit_action(true))
                break;
            std::lock_guard lock{d.mutex};
            d.instances[i].state = State::failed;
            d.instances[i].first.emplace(Code::permission_denied);
            result = fail(Code::permission_denied);
        }
        if (p.requirement == ComponentRequirement::essential) {
            (void)stop(begin_rollback());
            return result;
        }
    }
    std::lock_guard lock{d.mutex};
    d.started = true;
    return {};
}

Result<void> Registry::stop(const ShutdownContext& context) {
    UNIVERSAL_POINT(drain);
    auto& d = *data_;
    std::unique_lock lock{d.mutex};
    d.started = false;
    d.drained.wait(lock, [&] { return !d.visits; });
    Result<void> outcome;
    const auto check_time = [&] {
        if (outcome && std::chrono::steady_clock::now() >= context.deadline)
            outcome = fail(Code::timeout);
    };
    check_time();
    while (!d.published.empty()) {
        const auto index = d.published.back();
        d.published.pop_back();
        auto& instance = d.instances[index];
        instance.state = State::stopping;
        lock.unlock();
        bool threw = false;
        auto closed =
            protect([&] { return d.options.providers[index].storage_->close(context); }, threw);
        lock.lock();
        instance.state = State::stopped;
        if (!closed) {
            if (outcome)
                outcome = fail(closed.error().code());
            remember(instance.cleanup, std::move(closed).error());
        }
        check_time();
    }
    return outcome;
}

Result<void> Registry::dispatch(Visit& visit, View id, Selector selector, std::type_index type,
                                ContractVersion version, void* frame) {
    auto& d = *data_;
    const auto& caller = visit.caller;
    auto found = d.resolve(caller, id, selector);
    if (!found)
        return std::unexpected{std::move(found).error()};
    const auto& row = **found;
    const auto& contract = d.options.contracts[row.contract];
    if (contract.type_ != type || contract.descriptor_.version != version)
        return fail(Code::invalid_argument);

    auto& p = d.options.providers[row.provider];
    auto& instance = d.instances[row.provider];
    const auto permitted = [&](Access action) { return d.authorize(action, caller, row); };
    if (auto slot = visit.reserve(instance); !slot)
        return slot;
    if (!permitted(Access::invoke))
        return fail(Code::permission_denied);
    if (auto slot = visit.acquire(); !slot)
        return slot;

    // Exclusive until Visit is destroyed. Stop drains visits before touching the slot.
    const auto visible = [&] {
        return (selector.instance || d.allow(Access::resolve_scope, &caller, selector, id)) &&
               permitted(Access::inspect);
    };
    if (!visible() || !permitted(Access::invoke))
        return fail(Code::permission_denied);
    const auto activation_failure = [&](Code code) {
        return fail(permitted(Access::disclose_codes) && !error_code_name(code).empty()
                        ? code
                        : Code::unavailable);
    };
    // A failed state alone cannot distinguish a participant from a fresh caller.
    // Recheck this caller before releasing even the portable cause of a shared failure.
    if (visit.joined_activation && instance.state == State::failed && !instance.quarantine_code)
        return activation_failure(instance.first->code());
    if (instance.state == State::inactive) {
        if (!permitted(Access::activate))
            return fail(Code::permission_denied);
        if (auto result = d.activate(row.provider, &visit); !result) {
            if (visit.context && visit.activation == Outcome::none)
                return result;
            if (!visit.context && result.error().code() == Code::cancelled && !commit_action())
                return result;
            if (!visible() || !permitted(Access::invoke))
                return fail(Code::permission_denied);
            return activation_failure(result.error().code());
        }
        if (!commit_action())
            return fail(Code::cancelled);
        if (!visible())
            return fail(Code::permission_denied);
    }
    if (instance.state != State::active)
        return fail(Code::unavailable);
    const bool disclose = permitted(Access::disclose_codes);
    if (!permitted(Access::invoke))
        return fail(Code::permission_denied);
    UNIVERSAL_POINT(invocation);
    if (visit.context) {
        if (auto admitted = visit.commit(instance, false); !admitted)
            return admitted;
    } else if (!commit_action()) {
        return fail(Code::cancelled);
    }
    UNIVERSAL_POINT(invoked);

    bool threw = false;
    auto result = protect(
        [&] {
            return p.bindings_[row.binding].dispatch_(p, frame, d.token, disclose, visit.execution);
        },
        threw);
    if (visit.execution.provider == Outcome::committed)
        visit.execution.provider = Outcome::exception;
#ifdef UNIVERSAL_ENFORCEMENT_TEST
    enforcement_test::observe(visit.execution.provider == Outcome::success,
                              visit.execution.projected, sizeof(Visit));
#endif
    return d.record(visit, row, instance, result, threw, disclose);
}

Result<std::vector<Description>> Registry::list(const Caller& caller) const {
    auto& d = *data_;
    Visit visit{d, caller};
    if (!visit.entered)
        return fail(visit.refusal);
    return visit.finish([&]() -> Result<std::vector<Description>> {
        if (!d.allow(Access::discover, &caller, {}))
            return fail(Code::permission_denied);
        std::vector<Description> visible;
        for (const auto& row : d.rows) {
            if (d.authorize(Access::inspect, caller, row))
                visible.push_back(d.snapshot(row));
        }
        return visible;
    });
}

Result<Description> Registry::describe(const Caller& caller, View id, Selector selector) const {
    auto& d = *data_;
    Visit visit{d, caller};
    if (!visit.entered)
        return fail(visit.refusal);
    return visit.finish([&]() -> Result<Description> {
        auto found = d.resolve(caller, id, selector);
        if (!found)
            return std::unexpected{std::move(found).error()};
        return d.snapshot(**found);
    });
}

Result<RegistryDiagnostics> Registry::diagnostics() const try {
    auto& d = *data_;
    RegistryDiagnostics result;
    result.contracts = d.options.contracts.size();
    result.provider_types = d.types;
    result.providers.reserve(d.instances.size());
    result.bindings.reserve(d.rows.size());
    std::lock_guard lock{d.mutex};
    for (std::size_t i = 0; i < d.instances.size(); ++i) {
        const auto& p = d.options.providers[i];
        const auto& s = d.instances[i];
        const auto running = s.admitted - s.waiting;
        result.running += running;
        result.waiting += s.waiting;
        result.providers.push_back({p.id_, p.instance_, p.activation, p.requirement, s.state,
                                    running, s.waiting, s.first, s.cleanup,
                                    s.quarantine_code.has_value(), s.quarantine_code});
    }
    for (const auto& row : d.rows)
        result.bindings.push_back(d.describe(row, d.status_of(row)));
    return result;
} catch (const std::bad_alloc&) {
    return fail(Code::resource_exhausted);
}

} // namespace universal
