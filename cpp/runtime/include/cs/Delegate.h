// C# delegates: immutable, multicast, compared by (target, method).
//
//   Comparison<T> f = this.Compare;   ->  Delegate<int32_t(In<T>, In<T>)>::Bind(Ref<Self>(this), &Self::Compare)
//   Action a = () => ...;             ->  Delegate<void()>::FromLambda([=] { ... })
//   ev += h; ev -= h;                 ->  ev = Delegate<...>::Combine(ev, h); ev = Delegate<...>::Remove(ev, h);
//
// Bind holds its target strongly, like the GC would keep it alive. BindWeak doesn't, for handlers whose
// target owns the delegate's holder (the transpiler's ownership table decides).
#pragma once

#include "Core.h"

#include <array>
#include <cstring>
#include <functional>
#include <memory>
#include <vector>

namespace cs {

namespace detail {

struct MethodKey
{
    std::array<unsigned char, 32> bytes{};
    uint8_t size = 0;
    const void* unique = nullptr;  // lambdas: each creation is distinct unless copied

    template <class M>
    static MethodKey Of(M method)
    {
        static_assert(sizeof(M) <= 32, "method pointer too large");
        MethodKey k;
        std::memcpy(k.bytes.data(), &method, sizeof(M));
        k.size = uint8_t(sizeof(M));
        return k;
    }
    bool operator==(const MethodKey& o) const noexcept
    {
        return size == o.size && unique == o.unique && std::memcmp(bytes.data(), o.bytes.data(), size) == 0;
    }
};

}  // namespace detail

template <class Sig>
class Delegate;

template <class R, class... A>
class Delegate<R(A...)> final : public virtual Object
{
public:
    using Function = std::function<R(A...)>;

    struct Entry
    {
        Function fn;
        const void* target = nullptr;
        detail::MethodKey method;
        bool operator==(const Entry& o) const noexcept { return target == o.target && method == o.method; }
    };

    explicit Delegate(std::vector<Entry> entries) : entries_(std::move(entries)) {}

    // Instance method, target kept alive.
    template <class T, class M>
    static Ref<Delegate> Bind(const Ref<T>& target, M method)
    {
        if (!target) ThrowArgumentNull("target");
        Ref<T> keep = target;
        Entry e{[keep, method](A... args) -> R { return ((*keep.get()).*method)(std::forward<A>(args)...); },
                static_cast<const Object*>(target.get()), detail::MethodKey::Of(method)};
        return New<Delegate>(std::vector<Entry>{std::move(e)});
    }

    // Instance method, target not kept alive.
    template <class T, class M>
    static Ref<Delegate> BindWeak(T* target, M method)
    {
        if (target == nullptr) ThrowArgumentNull("target");
        Entry e{[target, method](A... args) -> R { return (target->*method)(std::forward<A>(args)...); },
                static_cast<const Object*>(target), detail::MethodKey::Of(method)};
        return New<Delegate>(std::vector<Entry>{std::move(e)});
    }

    // Static method: equal to other delegates for the same function.
    static Ref<Delegate> FromStatic(R (*fn)(A...))
    {
        Entry e{fn, nullptr, detail::MethodKey::Of(fn)};
        return New<Delegate>(std::vector<Entry>{std::move(e)});
    }

    // Lambda or anonymous method: only equal to itself.
    template <class F>
    static Ref<Delegate> FromLambda(F&& f)
    {
        auto d = New<Delegate>(std::vector<Entry>{});
        Entry e{Function(std::forward<F>(f)), nullptr, {}};
        e.method.unique = d.get();
        d->entries_.push_back(std::move(e));
        return d;
    }

    R Invoke(A... args)
    {
        // Snapshot: handlers may change the event they're called from.
        if (entries_.size() == 1) return entries_[0].fn(std::forward<A>(args)...);
        std::vector<Entry> snapshot = entries_;
        for (size_t i = 0; i + 1 < snapshot.size(); ++i) snapshot[i].fn(args...);
        return snapshot.back().fn(std::forward<A>(args)...);
    }
    R operator()(A... args) { return Invoke(std::forward<A>(args)...); }

    static Ref<Delegate> Combine(const Ref<Delegate>& a, const Ref<Delegate>& b)
    {
        if (!a) return b;
        if (!b) return a;
        std::vector<Entry> all = a->entries_;
        all.insert(all.end(), b->entries_.begin(), b->entries_.end());
        return New<Delegate>(std::move(all));
    }

    // Removes the last occurrence of `value`'s invocation list from `source`.
    static Ref<Delegate> Remove(const Ref<Delegate>& source, const Ref<Delegate>& value)
    {
        if (!source) return nullptr;
        if (!value) return source;
        const auto& s = source->entries_;
        const auto& v = value->entries_;
        if (v.size() > s.size()) return source;
        for (size_t start = s.size() - v.size() + 1; start-- > 0;)
        {
            bool match = true;
            for (size_t j = 0; j < v.size() && match; ++j) match = s[start + j] == v[j];
            if (!match) continue;
            std::vector<Entry> rest(s.begin(), s.begin() + std::ptrdiff_t(start));
            rest.insert(rest.end(), s.begin() + std::ptrdiff_t(start + v.size()), s.end());
            if (rest.empty()) return nullptr;
            return New<Delegate>(std::move(rest));
        }
        return source;
    }

    bool Equals(const Ref<Object>& other) override
    {
        auto d = as<Delegate>(other);
        return d && d->entries_ == entries_;
    }
    int32_t GetHashCode() override
    {
        return entries_.empty() ? 0 : int32_t(reinterpret_cast<uintptr_t>(entries_[0].target) >> 4);
    }

    size_t InvocationCount() const noexcept { return entries_.size(); }

private:
    std::vector<Entry> entries_;
};

template <class R, class... A>
bool DelegateEquals(const Ref<Delegate<R(A...)>>& a, const Ref<Delegate<R(A...)>>& b)
{
    if (!a || !b) return !a && !b;
    return a->Equals(b);
}

}  // namespace cs
