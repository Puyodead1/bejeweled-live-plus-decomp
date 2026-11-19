// C# arrays: T[] is Ref<Array<T>>, T[,] is Ref<Array2D<T>>. Indexing is bounds-checked and throws
// IndexOutOfRangeException.
#pragma once

#include "Core.h"
#include "Sort.h"
#include "Vec.h"

#include <algorithm>
#include <initializer_list>

namespace cs {

template <class T>
class Array final : public virtual Object
{
public:
    using value_type = T;

    explicit Array(int32_t length)
    {
        if (length < 0) ThrowOverflow();
        items_.set_capacity(size_t(length));
        items_.resize(size_t(length));
    }
    Array(std::initializer_list<T> items) : items_(items) {}
    explicit Array(detail::Vec<T> items) : items_(std::move(items)) {}

    int32_t Length() const noexcept { return int32_t(items_.size()); }
    int64_t LongLength() const noexcept { return int64_t(items_.size()); }
    int32_t Rank() const noexcept { return 1; }
    int32_t GetLength(int32_t dimension) const
    {
        if (dimension != 0) ThrowIndexOutOfRange();
        return Length();
    }
    int32_t GetLowerBound(int32_t dimension) const
    {
        if (dimension != 0) ThrowIndexOutOfRange();
        return 0;
    }
    int32_t GetUpperBound(int32_t dimension) const
    {
        if (dimension != 0) ThrowIndexOutOfRange();
        return Length() - 1;
    }

    T& operator[](int32_t i)
    {
        if (uint32_t(i) >= uint32_t(items_.size())) ThrowIndexOutOfRange();
        return items_[size_t(i)];
    }
    T& operator[](int64_t i)
    {
        if (uint64_t(i) >= uint64_t(items_.size())) ThrowIndexOutOfRange();
        return items_[size_t(i)];
    }
    T& operator[](uint32_t i) { return (*this)[int64_t(i)]; }
    T& operator[](uint64_t i)
    {
        if (i >= uint64_t(items_.size())) ThrowIndexOutOfRange();
        return items_[size_t(i)];
    }

    T* data() noexcept { return items_.data(); }
    auto begin() noexcept { return items_.begin(); }
    auto end() noexcept { return items_.end(); }

    // array.CopyTo(dest, index)
    void CopyTo(const Ref<Array<T>>& dest, int32_t index) { Copy(Ref<Array<T>>(this), 0, dest, index, Length()); }

    Ref<Array<T>> Clone() { return New<Array<T>>(items_); }

    static Ref<Array<T>> Empty()
    {
        static const Ref<Array<T>> empty = New<Array<T>>(0);
        return empty;
    }

    // Array.Copy(src, dest, length) / Array.Copy(src, srcIndex, dest, destIndex, length). Overlapping copies
    // within one array behave as if through a temporary, as in .NET.
    static void Copy(const Ref<Array<T>>& src, const Ref<Array<T>>& dest, int32_t length)
    {
        Copy(src, 0, dest, 0, length);
    }
    static void Copy(const Ref<Array<T>>& src, int32_t srcIndex, const Ref<Array<T>>& dest, int32_t destIndex,
                     int32_t length)
    {
        if (!src) ThrowArgumentNull("sourceArray");
        if (!dest) ThrowArgumentNull("destinationArray");
        if (srcIndex < 0 || destIndex < 0 || length < 0) ThrowArgumentOutOfRange("length");
        if (int64_t(srcIndex) + length > src->Length() || int64_t(destIndex) + length > dest->Length())
            ThrowArgument("Destination array was not long enough.");
        T* s = src->data() + srcIndex;
        T* d = dest->data() + destIndex;
        if (s == d || length == 0) return;
        if (d < s || d >= s + length)
            std::copy(s, s + length, d);
        else
            std::copy_backward(s, s + length, d + length);
    }

    // Array.Clear(array, index, length)
    static void Clear(const Ref<Array<T>>& a, int32_t index, int32_t length)
    {
        if (!a) ThrowArgumentNull("array");
        if (index < 0 || length < 0 || int64_t(index) + length > a->Length()) ThrowIndexOutOfRange();
        std::fill(a->data() + index, a->data() + index + length, T());
    }

    // Array.IndexOf(array, value)
    static int32_t IndexOf(const Ref<Array<T>>& a, const T& value)
    {
        if (!a) ThrowArgumentNull("array");
        for (int32_t i = 0; i < a->Length(); ++i)
            if (EqualityComparer<T>::Equals(a->items_[size_t(i)], value)) return i;
        return -1;
    }

    // Array.Reverse(array)
    static void Reverse(const Ref<Array<T>>& a)
    {
        if (!a) ThrowArgumentNull("array");
        std::reverse(a->items_.begin(), a->items_.end());
    }

    // Array.Resize(ref array, newSize)
    static void Resize(Ref<Array<T>>& a, int32_t newSize)
    {
        if (newSize < 0) ThrowArgumentOutOfRange("newSize");
        auto resized = New<Array<T>>(newSize);
        if (a) std::copy_n(a->data(), std::min(a->Length(), newSize), resized->data());
        a = resized;
    }

    // Array.Sort(array) / Array.Sort(array, comparer) / Array.Sort(array, index, length, comparer)
    static void Sort(const Ref<Array<T>>& a)
    {
        if (!a) ThrowArgumentNull("array");
        SortHelper::Sort(a->data(), a->Length(), DefaultComparison<T>());
    }
    static void Sort(const Ref<Array<T>>& a, const Ref<IComparer<T>>& comparer)
    {
        if (!a) ThrowArgumentNull("array");
        SortHelper::Sort(a->data(), a->Length(), comparer);
    }
    static void Sort(const Ref<Array<T>>& a, int32_t index, int32_t length, const Ref<IComparer<T>>& comparer)
    {
        if (!a) ThrowArgumentNull("array");
        if (index < 0 || length < 0 || int64_t(index) + length > a->Length()) ThrowArgument("Invalid offset or length.");
        SortHelper::Sort(a->data() + index, length, comparer);
    }

private:
    detail::Vec<T> items_;
};

// T[,] (row-major, like .NET).
template <class T>
class Array2D final : public virtual Object
{
public:
    Array2D(int32_t rows, int32_t columns) : rows_(rows), columns_(columns)
    {
        if (rows < 0 || columns < 0) ThrowOverflow();
        items_.resize(size_t(rows) * size_t(columns));
    }

    int32_t Length() const noexcept { return int32_t(items_.size()); }
    int32_t Rank() const noexcept { return 2; }
    int32_t GetLength(int32_t dimension) const
    {
        if (dimension == 0) return rows_;
        if (dimension == 1) return columns_;
        ThrowIndexOutOfRange();
    }
    int32_t GetLowerBound(int32_t dimension) const
    {
        if (dimension != 0 && dimension != 1) ThrowIndexOutOfRange();
        return 0;
    }
    int32_t GetUpperBound(int32_t dimension) const { return GetLength(dimension) - 1; }

    T& at(int32_t row, int32_t column)
    {
        if (uint32_t(row) >= uint32_t(rows_) || uint32_t(column) >= uint32_t(columns_)) ThrowIndexOutOfRange();
        return items_[size_t(row) * size_t(columns_) + size_t(column)];
    }

    // foreach over a T[,] visits elements in row-major order.
    auto begin() noexcept { return items_.begin(); }
    auto end() noexcept { return items_.end(); }
    T* data() noexcept { return items_.data(); }

private:
    int32_t rows_, columns_;
    detail::Vec<T> items_;
};

// T[,,]
template <class T>
class Array3D final : public virtual Object
{
public:
    Array3D(int32_t d0, int32_t d1, int32_t d2) : d0_(d0), d1_(d1), d2_(d2)
    {
        if (d0 < 0 || d1 < 0 || d2 < 0) ThrowOverflow();
        items_.resize(size_t(d0) * size_t(d1) * size_t(d2));
    }
    int32_t Length() const noexcept { return int32_t(items_.size()); }
    int32_t GetLength(int32_t dimension) const
    {
        if (dimension == 0) return d0_;
        if (dimension == 1) return d1_;
        if (dimension == 2) return d2_;
        ThrowIndexOutOfRange();
    }
    T& at(int32_t i, int32_t j, int32_t k)
    {
        if (uint32_t(i) >= uint32_t(d0_) || uint32_t(j) >= uint32_t(d1_) || uint32_t(k) >= uint32_t(d2_))
            ThrowIndexOutOfRange();
        return items_[(size_t(i) * size_t(d1_) + size_t(j)) * size_t(d2_) + size_t(k)];
    }
    auto begin() noexcept { return items_.begin(); }
    auto end() noexcept { return items_.end(); }

private:
    int32_t d0_, d1_, d2_;
    detail::Vec<T> items_;
};

// `new T[] { a, b, c }`
template <class T>
Ref<Array<T>> MakeArray(std::initializer_list<T> items)
{
    return New<Array<T>>(items);
}

}  // namespace cs
