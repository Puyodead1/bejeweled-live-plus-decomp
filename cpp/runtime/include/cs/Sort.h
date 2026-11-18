// Comparers and the sort algorithm.
//
// The particle and keyframe code sorts with comparers that leave equal elements in an order that depends on
// the algorithm, so SortHelper is a line-by-line port of .NET 8's ArraySortHelper<T>.IntrospectiveSort. With a
// comparer that isn't a total order, .NET reads past the partition and throws InvalidOperationException;
// this port does the same instead of running off the array.
#pragma once

#include "Core.h"
#include "Delegate.h"
#include "String.h"

#include <cmath>
#include <functional>
#include <type_traits>

namespace cs {

template <class T>
class IComparer : public virtual Object
{
public:
    virtual int32_t Compare(In<T> x, In<T> y) = 0;
};

template <class T>
class IComparable : public virtual Object
{
public:
    virtual int32_t CompareTo(In<T> other) = 0;
};

template <class T>
class IEqualityComparer : public virtual Object
{
public:
    virtual bool Equals(In<T> x, In<T> y) = 0;
    virtual int32_t GetHashCode(In<T> x) = 0;
    using Object::Equals;
    using Object::GetHashCode;
};

template <class T>
using Comparison = Delegate<int32_t(In<T>, In<T>)>;

namespace detail {

template <class T, class = void>
struct HasCompareTo : std::false_type {};
template <class T>
struct HasCompareTo<T, std::void_t<decltype(std::declval<T&>().CompareTo(std::declval<const T&>()))>> : std::true_type {};

template <class T, class = void>
struct HasEqualsMember : std::false_type {};
template <class T>
struct HasEqualsMember<T, std::void_t<decltype(std::declval<T&>().Equals(std::declval<const T&>()))>> : std::true_type {};

template <class T, class = void>
struct HasHashMember : std::false_type {};
template <class T>
struct HasHashMember<T, std::void_t<decltype(std::declval<T&>().GetHashCode())>> : std::true_type {};

template <class T> struct RefTarget { using type = void; };
template <class T> struct RefTarget<Ref<T>> { using type = T; };

template <class F>
int32_t CompareFloat(F a, F b)
{
    // IComparable<double>.CompareTo: NaN sorts first and equals itself.
    if (a < b) return -1;
    if (a > b) return 1;
    if (a == b) return 0;
    if (std::isnan(a)) return std::isnan(b) ? 0 : -1;
    return 1;
}

}  // namespace detail

// Comparer<T>.Default.Compare
template <class T>
int32_t DefaultCompare(In<T> a, In<T> b)
{
    if constexpr (std::is_floating_point_v<T>)
        return detail::CompareFloat(a, b);
    else if constexpr (std::is_arithmetic_v<T> || std::is_enum_v<T>)
        return a < b ? -1 : (b < a ? 1 : 0);
    else if constexpr (std::is_same_v<T, String>)
        return String::CultureCompare(a, b);
    else if constexpr (detail::IsRefLike<T>::value)
    {
        using Target = typename detail::RefTarget<T>::type;
        if (!a) return b ? -1 : 0;
        if (!b) return 1;
        auto* c = dynamic_cast<IComparable<Ref<Target>>*>(a.get());
        if (c == nullptr) ThrowInvalidOperation("Failed to compare two elements in the array.");
        return c->CompareTo(b);
    }
    else
    {
        static_assert(detail::HasCompareTo<T>::value, "value type needs a CompareTo member to be sorted");
        T copy = a;
        return copy.CompareTo(b);
    }
}

template <class T>
struct DefaultComparison
{
    int32_t operator()(In<T> a, In<T> b) const { return DefaultCompare<T>(a, b); }
};

// EqualityComparer<T>.Default, used by List.Contains/IndexOf/Remove and as the dictionary key comparer.
template <class T>
struct EqualityComparer
{
    static bool Equals(In<T> a, In<T> b)
    {
        if constexpr (std::is_floating_point_v<T>)
            return a == b || (std::isnan(a) && std::isnan(b));
        else if constexpr (std::is_arithmetic_v<T> || std::is_enum_v<T> || std::is_same_v<T, String>)
            return a == b;
        else if constexpr (detail::IsRefLike<T>::value)
        {
            if (!a || !b) return !a && !b;
            if (a == b) return true;
            return static_cast<Object*>(a.get())->Equals(Ref<Object>(b));
        }
        else if constexpr (detail::HasEqualsMember<T>::value)
        {
            T copy = a;
            return copy.Equals(b);
        }
        else
            return a == b;
    }

    static int32_t Hash(In<T> v)
    {
        if constexpr (std::is_same_v<T, String>)
            return v.IsNull() ? 0 : v.GetHashCode();
        else if constexpr (std::is_floating_point_v<T>)
            return v == 0 ? 0 : int32_t(std::hash<T>()(v));
        else if constexpr (std::is_arithmetic_v<T>)
            return int32_t(std::hash<T>()(v));
        else if constexpr (std::is_enum_v<T>)
            return int32_t(std::hash<std::underlying_type_t<T>>()(std::underlying_type_t<T>(v)));
        else if constexpr (detail::IsRefLike<T>::value)
            return v ? static_cast<Object*>(v.get())->GetHashCode() : 0;
        else
        {
            static_assert(detail::HasHashMember<T>::value, "value type key needs a GetHashCode member");
            T copy = v;
            return copy.GetHashCode();
        }
    }
};

// Comparer<T>: base class for user comparers (`class Foo : Comparer<Bar>`).
template <class T>
class Comparer : public IComparer<T>
{
public:
    static Ref<Comparer<T>> Default();
    static Ref<Comparer<T>> Create(const Ref<Comparison<T>>& comparison);
};

namespace detail {
template <class T>
class DefaultComparerImpl final : public Comparer<T>
{
public:
    int32_t Compare(In<T> x, In<T> y) override { return DefaultCompare<T>(x, y); }
};

template <class T>
class ComparisonComparerImpl final : public Comparer<T>
{
public:
    explicit ComparisonComparerImpl(Ref<Comparison<T>> c) : c_(std::move(c)) {}
    int32_t Compare(In<T> x, In<T> y) override { return c_->Invoke(x, y); }

private:
    Ref<Comparison<T>> c_;
};
}  // namespace detail

template <class T>
Ref<Comparer<T>> Comparer<T>::Default()
{
    static const Ref<Comparer<T>> instance = New<detail::DefaultComparerImpl<T>>();
    return instance;
}

template <class T>
Ref<Comparer<T>> Comparer<T>::Create(const Ref<Comparison<T>>& comparison)
{
    if (!comparison) ThrowArgumentNull("comparison");
    return New<detail::ComparisonComparerImpl<T>>(comparison);
}

class SortHelper
{
public:
    // Sorts keys[0..length) with cmp(a, b) -> int.
    template <class T, class Cmp>
    static void Sort(T* keys, int32_t length, Cmp&& cmp)
    {
        if (length > 1) IntroSort(keys, length, 2 * (Log2(uint32_t(length)) + 1), cmp);
    }

    // The default comparer on float/double: .NET's GenericArraySortHelper first swaps NaNs to the front, in
    // order of appearance, and sorts the rest.
    template <class T>
    static void Sort(T* keys, int32_t length, DefaultComparison<T> cmp)
    {
        if constexpr (std::is_floating_point_v<T>)
        {
            int32_t left = 0;
            for (int32_t i = 0; i < length; ++i)
                if (std::isnan(keys[i])) std::swap(keys[left++], keys[i]);
            keys += left;
            length -= left;
        }
        if (length > 1) IntroSort(keys, length, 2 * (Log2(uint32_t(length)) + 1), cmp);
    }

    template <class T>
    static void Sort(T* keys, int32_t length, const Ref<IComparer<T>>& comparer)
    {
        if (!comparer)
        {
            Sort(keys, length, DefaultComparison<T>());
            return;
        }
        IComparer<T>* c = comparer.get();
        Sort(keys, length, [c](In<T> a, In<T> b) { return c->Compare(a, b); });
    }

    template <class T>
    static void Sort(T* keys, int32_t length, const Ref<Comparison<T>>& comparison)
    {
        if (!comparison) ThrowArgumentNull("comparison");
        Comparison<T>* c = comparison.get();
        Sort(keys, length, [c](In<T> a, In<T> b) { return c->Invoke(a, b); });
    }

private:
    static constexpr int32_t kIntrosortSizeThreshold = 16;

    static int32_t Log2(uint32_t v)
    {
        int32_t r = 0;
        while (v >>= 1) ++r;
        return r;
    }

    [[noreturn]] static void BadComparer()
    {
        ThrowInvalidOperation("Failed to compare two elements in the array.");
    }

    template <class T, class Cmp>
    static void SwapIfGreater(T* keys, Cmp& cmp, int32_t i, int32_t j)
    {
        if (cmp(keys[i], keys[j]) > 0) std::swap(keys[i], keys[j]);
    }

    template <class T, class Cmp>
    static void IntroSort(T* keys, int32_t length, int32_t depthLimit, Cmp& cmp)
    {
        int32_t partitionSize = length;
        while (partitionSize > 1)
        {
            if (partitionSize <= kIntrosortSizeThreshold)
            {
                if (partitionSize == 2)
                {
                    SwapIfGreater(keys, cmp, 0, 1);
                    return;
                }
                if (partitionSize == 3)
                {
                    SwapIfGreater(keys, cmp, 0, 1);
                    SwapIfGreater(keys, cmp, 0, 2);
                    SwapIfGreater(keys, cmp, 1, 2);
                    return;
                }
                InsertionSort(keys, partitionSize, cmp);
                return;
            }
            if (depthLimit == 0)
            {
                HeapSort(keys, partitionSize, cmp);
                return;
            }
            --depthLimit;
            int32_t p = PickPivotAndPartition(keys, partitionSize, cmp);
            IntroSort(keys + p + 1, partitionSize - (p + 1), depthLimit, cmp);
            partitionSize = p;
        }
    }

    template <class T, class Cmp>
    static int32_t PickPivotAndPartition(T* keys, int32_t length, Cmp& cmp)
    {
        int32_t hi = length - 1;
        int32_t middle = hi >> 1;
        SwapIfGreater(keys, cmp, 0, middle);
        SwapIfGreater(keys, cmp, 0, hi);
        SwapIfGreater(keys, cmp, middle, hi);

        T pivot = keys[middle];
        std::swap(keys[middle], keys[hi - 1]);
        int32_t left = 0, right = hi - 1;
        while (left < right)
        {
            do
            {
                if (++left >= length) BadComparer();
            } while (cmp(keys[left], pivot) < 0);
            do
            {
                if (--right < 0) BadComparer();
            } while (cmp(pivot, keys[right]) < 0);
            if (left >= right) break;
            std::swap(keys[left], keys[right]);
        }
        if (left != hi - 1) std::swap(keys[left], keys[hi - 1]);
        return left;
    }

    template <class T, class Cmp>
    static void HeapSort(T* keys, int32_t n, Cmp& cmp)
    {
        for (int32_t i = n >> 1; i >= 1; --i) DownHeap(keys, i, n, cmp);
        for (int32_t i = n; i > 1; --i)
        {
            std::swap(keys[0], keys[i - 1]);
            DownHeap(keys, 1, i - 1, cmp);
        }
    }

    template <class T, class Cmp>
    static void DownHeap(T* keys, int32_t i, int32_t n, Cmp& cmp)
    {
        T d = keys[i - 1];
        while (i <= n >> 1)
        {
            int32_t child = 2 * i;
            if (child < n && cmp(keys[child - 1], keys[child]) < 0) ++child;
            if (!(cmp(d, keys[child - 1]) < 0)) break;
            keys[i - 1] = keys[child - 1];
            i = child;
        }
        keys[i - 1] = d;
    }

    template <class T, class Cmp>
    static void InsertionSort(T* keys, int32_t length, Cmp& cmp)
    {
        for (int32_t i = 0; i < length - 1; ++i)
        {
            T t = keys[i + 1];
            int32_t j = i;
            while (j >= 0 && cmp(t, keys[j]) < 0)
            {
                keys[j + 1] = keys[j];
                --j;
            }
            keys[j + 1] = t;
        }
    }
};

}  // namespace cs
