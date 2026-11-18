// The LINQ calls the code uses: Count, First, FirstOrDefault, Last, ElementAt, Select, ToArray, ToList.
// Each takes a reference to any enumerable runtime collection. Select is eager (the results are only ever
// materialised straight away).
#pragma once

#include "Array.h"
#include "List.h"

#include <type_traits>

namespace cs::Linq {

namespace detail {
template <class C>
using Element = std::decay_t<decltype(*std::declval<C&>().begin())>;

template <class C, class = void>
struct HasCount : std::false_type {};
template <class C>
struct HasCount<C, std::void_t<decltype(std::declval<C&>().Count())>> : std::true_type {};

template <class F, class A>
decltype(auto) Call(F& f, A&& a)
{
    if constexpr (cs::detail::IsRefLike<std::decay_t<F>>::value)
        return f->Invoke(std::forward<A>(a));
    else
        return f(std::forward<A>(a));
}

template <class R>
auto& Source(const R& r)
{
    if (!r) ThrowArgumentNull("source");
    return *r;
}
}  // namespace detail

template <class R>
int32_t Count(const R& source)
{
    auto& c = detail::Source(source);
    if constexpr (detail::HasCount<std::decay_t<decltype(c)>>::value)
        return c.Count();
    else
    {
        int32_t n = 0;
        for (auto&& v : c) (void)v, ++n;
        return n;
    }
}

template <class R, class Pred>
int32_t Count(const R& source, Pred pred)
{
    int32_t n = 0;
    for (auto&& v : detail::Source(source))
        if (detail::Call(pred, v)) ++n;
    return n;
}

template <class R>
auto First(const R& source)
{
    for (auto&& v : detail::Source(source)) return detail::Element<std::decay_t<decltype(*source)>>(v);
    ThrowInvalidOperation("Sequence contains no elements");
}

template <class R>
auto FirstOrDefault(const R& source)
{
    using E = detail::Element<std::decay_t<decltype(*source)>>;
    for (auto&& v : detail::Source(source)) return E(v);
    return E{};
}

template <class R, class Pred>
auto FirstOrDefault(const R& source, Pred pred)
{
    using E = detail::Element<std::decay_t<decltype(*source)>>;
    for (auto&& v : detail::Source(source))
        if (detail::Call(pred, v)) return E(v);
    return E{};
}

template <class R>
auto Last(const R& source)
{
    using E = detail::Element<std::decay_t<decltype(*source)>>;
    bool any = false;
    E last{};
    for (auto&& v : detail::Source(source)) last = v, any = true;
    if (!any) ThrowInvalidOperation("Sequence contains no elements");
    return last;
}

template <class R>
auto ElementAt(const R& source, int32_t index)
{
    using E = detail::Element<std::decay_t<decltype(*source)>>;
    if (index >= 0)
        for (auto&& v : detail::Source(source))
            if (index-- == 0) return E(v);
    ThrowArgumentOutOfRange("index");
}

template <class R>
auto ToList(const R& source)
{
    using E = detail::Element<std::decay_t<decltype(*source)>>;
    auto list = New<List<E>>();
    for (auto&& v : detail::Source(source)) list->Add(v);
    return list;
}

template <class R>
auto ToArray(const R& source)
{
    auto list = ToList(source);
    return list->ToArray();
}

template <class R, class F>
auto Select(const R& source, F selector)
{
    using E = detail::Element<std::decay_t<decltype(*source)>>;
    using Out = std::decay_t<decltype(detail::Call(selector, std::declval<E&>()))>;
    auto list = New<List<Out>>();
    for (auto&& v : detail::Source(source)) list->Add(detail::Call(selector, v));
    return list;
}

template <class R, class Pred>
bool Any(const R& source, Pred pred)
{
    for (auto&& v : detail::Source(source))
        if (detail::Call(pred, v)) return true;
    return false;
}

template <class R>
bool Any(const R& source)
{
    for (auto&& v : detail::Source(source)) return (void)v, true;
    return false;
}

}  // namespace cs::Linq
