#include "identifier.hpp"
#include "security_internal.hpp"

#include <algorithm>

#ifdef UNIVERSAL_ENFORCEMENT_TEST
#include "enforcement_points.hpp"
#endif

namespace universal::detail {

/// Compare private DD005 assembly metadata without publishing an introspection API.
struct CompositionReview {
    static auto seal(RegistryOptions options, const std::shared_ptr<security::State>& state) {
        options.authority = Adapter{state, [](Admissions& domain, const AccessRequest& r) noexcept {
                                        return static_cast<security::State&>(domain).decide(r);
                                    }};
        auto* domain = static_cast<Admissions*>(state.get());
#ifdef UNIVERSAL_ENFORCEMENT_TEST
        enforcement_test::alter(options, domain);
#endif
        return Registry::secured(std::move(options), domain);
    }
    static const Descriptor& descriptor(const Contract& item) {
        return item.descriptor_;
    }
    static bool same_type(const Contract& a, const Contract& b) {
        return a.type_ == b.type_;
    }
    static Selector scope(const Provider& p) {
        return {p.id_, p.instance_};
    }
    static std::size_t count(const Provider& p) {
        return p.bindings_.size();
    }
    static bool binds(const Provider& p, std::string_view id) {
        return std::ranges::any_of(p.bindings_, [&](const auto& b) { return b.ref_.id == id; });
    }
    // Separate Registry storage from any aliases into assembly vectors.
    static void detach(Provider& p) {
        p.bindings_ = std::vector<Binding>(p.bindings_);
    }
    static bool matches(const Provider& p, const Provider& expected) {
        if (!p.storage_ || p.id_ != expected.id_ || p.instance_ != expected.instance_ ||
            p.requirement != expected.requirement || p.activation != expected.activation ||
            !count(p) || count(p) != count(expected))
            return false;
        for (const auto& b : p.bindings_) {
            if (std::ranges::count_if(expected.bindings_, [&](const auto& a) {
                    return a.ref_.id == b.ref_.id && a.ref_.version == b.ref_.version &&
                           a.provider_ == b.provider_ && a.contract_ == b.contract_ &&
                           a.dispatch_ == b.dispatch_;
                }) != 1)
                return false;
        }
        return true;
    }
};

} // namespace universal::detail

namespace universal::security {
namespace {
using Review = detail::CompositionReview;
using View = std::string_view;

bool same_set(const auto& left, const auto& right, auto key) {
    if (left.size() != right.size() || left.size() > per_list)
        return false;
    for (const auto& value : left) {
        if (std::ranges::count(left, key(value), key) != 1 ||
            std::ranges::count(right, key(value), key) != 1)
            return false;
    }
    return true;
}

bool matches(const Descriptor& a, const Descriptor& b) {
    const auto& x = a.requirements;
    const auto& y = b.requirements;
    const auto name = [](const auto& s) -> View { return s; };
    if (a.id != b.id || a.version != b.version || a.input != b.input || a.output != b.output ||
        x.kind != y.kind || !same_set(x.effects, y.effects, name) ||
        !same_set(x.permissions, y.permissions, name) ||
        !same_set(x.members, y.members, [](const auto& m) -> View { return m.id; }))
        return false;
    for (const auto& m : x.members)
        if (std::ranges::find(y.members, m.id, &ContractReference::id)->version != m.version)
            return false;
    return true;
}

bool valid(Selector target) {
    return (!target.provider || identifier::valid(*target.provider)) &&
           (!target.instance || (target.provider && identifier::valid(*target.instance, true)));
}

bool runtime_intent(View id) {
    return id == "runtime.logging.level.set" || id == "runtime.shutdown";
}

bool shape(const Removal& key, const std::vector<Provider>& providers) {
    const auto& [access, target, id] = key;
    if (!valid(target) || runtime_intent(id))
        return false;
    if (access == Access::discover)
        return !target.provider && id.empty();
    if (access == Access::resolve_scope)
        return !target.instance && identifier::valid(id);
    if (!target.instance)
        return false;
    if (access == Access::inspect)
        return identifier::valid(id); // Explicit knowledge of absence is possible.
    for (const auto& p : providers) {
        const auto scope = Review::scope(p);
        if (scope.provider != target.provider || scope.instance != target.instance)
            continue;
        switch (access) {
        case Access::startup:
            return id.empty() && p.activation == Activation::eager;
        case Access::activate:
            return id.empty() && p.activation == Activation::lazy;
        case Access::invoke:
        case Access::disclose_codes:
            return identifier::valid(id) && Review::binds(p, id);
        default:
            return false;
        }
    }
    return false;
}

bool bound(const std::vector<Provider>& providers, Selector target, View id) {
    return std::ranges::any_of(providers, [&](const auto& p) {
        const auto scope = Review::scope(p);
        return scope.provider == target.provider && scope.instance == target.instance &&
               Review::binds(p, id);
    });
}

const Descriptor* find(const Policy& policy, View id) {
    const auto it = std::ranges::find(policy.reviewed, id, &Descriptor::id);
    return it == policy.reviewed.end() ? nullptr : &*it;
}

Result<void> build(Policy& policy, const Plan& plan, const std::vector<Provider>& providers,
                   std::span<const Removal> remove) {
    using enum ErrorCode;
    std::size_t references{}, direct{}, access{};
    auto text = [&](View id) { return charge(policy.bytes, id.size(), text_bytes); };
    if (plan.actual.size() != plan.expected.size())
        return fail(invalid_argument);
    for (const auto& item : plan.actual) {
        const auto& d = Review::descriptor(item);
        const auto& r = d.requirements;
        if (r.effects.size() > per_list || r.permissions.size() > per_list ||
            r.members.size() > per_list ||
            !charge(references, r.effects.size() + r.permissions.size() + r.members.size(), nested))
            return fail(resource_exhausted);
        if (runtime_intent(d.id) || !identifier::valid(d.id) || r.kind != OperationKind::read)
            return fail(invalid_argument);
        if (!text(d.id))
            return fail(resource_exhausted);
        for (const auto* names : {&r.effects, &r.permissions})
            for (const auto& name : *names) {
                if (!identifier::valid(name) || runtime_intent(name))
                    return fail(invalid_argument);
                if (!text(name))
                    return fail(resource_exhausted);
            }
        for (const auto& m : r.members) {
            if (!identifier::valid(m.id))
                return fail(invalid_argument);
            if (!text(m.id))
                return fail(resource_exhausted);
        }
        const auto expected = std::ranges::find_if(
            plan.expected, [&](const auto& other) { return Review::descriptor(other).id == d.id; });
        if (expected == plan.expected.end() || !Review::same_type(item, *expected) ||
            !matches(d, Review::descriptor(*expected)))
            return fail(invalid_argument);
    }
    if (!charge(direct, unsigned(plan.controls.set_logging) + unsigned(plan.controls.shutdown),
                grants))
        return fail(resource_exhausted);
    for (const auto& key : plan.baseline) {
        if (!shape(key, providers))
            return fail(invalid_argument);
        if (!(key.access == Access::invoke ? charge(direct, 1, grants)
                                           : charge(access, 1, entries)) ||
            !text(key.capability) || !text(key.target.provider.value_or("")) ||
            !text(key.target.instance.value_or("")))
            return fail(resource_exhausted);
    }

    // Only now copy the bounded logical metadata. Discard input capacity and reduction views.
    policy.reviewed.reserve(plan.actual.size());
    for (const auto& item : plan.actual)
        policy.reviewed.push_back(Review::descriptor(item));
    policy.rights.reserve(plan.baseline.size());
    for (const auto& [category, target, id] : plan.baseline) {
        if (policy.has(category, target, id))
            return fail(invalid_argument);
        policy.rights.push_back({category, std::string{target.provider.value_or("")},
                                 std::string{target.instance.value_or("")}, std::string{id}, true,
                                 category == Access::inspect && bound(providers, target, id)});
    }
    for (const auto& [category, target, id] : remove) {
        if (!valid(target) || id.size() > 255)
            return fail(invalid_argument);
        const auto it = std::ranges::find_if(
            policy.rights, [&](const Right& right) { return right.matches(category, target, id); });
        if (it == policy.rights.end())
            return fail(invalid_argument);
        it->enabled = false;
    }
    // A scope grant is explicit even for zero matches. Every actual sibling must be visible.
    for (auto& right : policy.rights) {
        if (right.access != Access::resolve_scope || !right.enabled)
            continue;
        // Absence is protected too. Check reviewed exact keys even without a binding,
        // and revoked member keys even without an explicit exact aggregate key.
        const auto* contract = find(policy, right.capability);
        for (const auto& key : policy.rights) {
            if (key.access != Access::inspect ||
                (!right.provider.empty() && key.provider != right.provider))
                continue;
            const auto& id = key.capability;
            if ((id == right.capability && !policy.visible({key.provider, key.instance}, id)) ||
                (!key.enabled && contract &&
                 std::ranges::any_of(contract->requirements.members,
                                     [&](const auto& member) { return member.id == id; }))) {
                right.enabled = false;
                break;
            }
        }
        for (const auto& p : providers) {
            const auto scope = Review::scope(p);
            if ((right.provider.empty() || right.provider == scope.provider) &&
                Review::binds(p, right.capability) && !policy.visible(scope, right.capability)) {
                right.enabled = false;
                break;
            }
        }
    }
    return {};
}
} // namespace

Result<Composition> Boundary::compose(const Evidence& owner, Plan&& plan,
                                      std::optional<std::span<const Removal>> selection) try {
    if (!owner.eligible())
        return fail(ErrorCode::permission_denied);
    if (plan.actual.size() > contracts || plan.expected.size() > contracts ||
        plan.providers.size() > bindings || plan.baseline.size() > grants + entries ||
        (selection && selection->size() > reductions))
        return fail(ErrorCode::resource_exhausted);
    if (selection && selection->empty())
        return fail(ErrorCode::invalid_argument);
    std::size_t total{};
    for (const auto& p : plan.providers) {
        if (!charge(total, Review::count(p.actual_), bindings))
            return fail(ErrorCode::resource_exhausted);
        if (p.review_ != FactoryEffects::construction_only ||
            !Review::matches(p.actual_, p.expected_))
            return fail(ErrorCode::invalid_argument);
    }
    RegistryOptions options{};
    options.providers.reserve(plan.providers.size());
    for (auto& p : plan.providers)
        options.providers.push_back(std::move(p.actual_));
    Policy policy{owner.principal(), {}, {}};
    auto built =
        build(policy, plan, options.providers, selection.value_or(std::span<const Removal>{}));
    if (!built)
        return std::unexpected{std::move(built).error()};
    auto state = std::make_shared<State>(std::move(policy), plan.controls);
    state->observer = plan.observer;
    options.contracts = plan.actual;
    for (auto& provider : options.providers)
        Review::detach(provider);
    options.limits = plan.limits;
    // DD005 validates actual graph, versions, typed slots, unique keys and member coverage.
    auto registry = Review::seal(std::move(options), state);
    if (!registry)
        return std::unexpected{std::move(registry).error()};
    return Composition{std::move(state), std::move(*registry)};
} catch (const std::bad_alloc&) {
    return fail(ErrorCode::resource_exhausted);
} catch (...) {
    return fail(ErrorCode::internal_error);
}

bool Right::matches(Access category, Selector target, View id) const {
    return enabled && category == access && capability == id &&
           target.provider.has_value() == !provider.empty() &&
           target.provider.value_or("") == provider &&
           target.instance.has_value() == !instance.empty() &&
           target.instance.value_or("") == instance;
}

bool Policy::has(Access access, Selector target, View id) const {
    return std::ranges::any_of(
        rights, [&](const Right& right) { return right.matches(access, target, id); });
}

bool Policy::visible(Selector target, View id) const {
    if (!has(Access::inspect, target, id))
        return false;
    if (const auto* d = find(*this, id))
        for (const auto& m : d->requirements.members)
            if (!has(Access::inspect, target, m.id))
                return false;
    return true;
}

Reason Policy::evaluate(const AccessRequest& request) const {
    const auto& [access, caller, target, id, d] = request;
    const auto result = [](bool permit) { return permit ? Reason::permitted : Reason::restricted; };
    if (!valid(target) || (access == Access::startup) != (caller == nullptr))
        return Reason::malformed;
    switch (access) {
    case Access::startup:
        return result(target.instance && id.empty() && !d && has(access, target, id));
    case Access::discover:
        return result(!target.provider && id.empty() && !d && has(access, target, id));
    case Access::resolve_scope:
        return result(!target.instance && identifier::valid(id) && !d && has(access, target, id));
    case Access::inspect:
    case Access::activate:
    case Access::invoke:
    case Access::disclose_codes:
        break;
    default:
        return Reason::malformed;
    }
    if (!target.instance || !identifier::valid(id))
        return Reason::malformed;
    if (!visible(target, id))
        return Reason::restricted;
    if (!d)
        return access == Access::inspect ? Reason::permitted : Reason::malformed;
    const auto* reviewed_contract = find(*this, id);
    if (!reviewed_contract || !matches(*reviewed_contract, *d) ||
        !std::ranges::any_of(rights, [&](const Right& r) {
            return r.bound && r.matches(Access::inspect, target, id);
        }))
        return Reason::malformed;
    if (access == Access::inspect)
        return Reason::permitted;
    const auto& req = reviewed_contract->requirements;
    for (const auto& permission : req.permissions)
        if (!has(Access::invoke, target, permission))
            return Reason::restricted;
    for (const auto& member : req.members)
        if (!has(Access::invoke, target, member.id) ||
            (access == Access::disclose_codes && !has(access, target, member.id)))
            return Reason::restricted;
    if (!has(Access::invoke, target, id))
        return Reason::restricted;
    return result(has(access, target, access == Access::activate ? View{} : id));
}

} // namespace universal::security
