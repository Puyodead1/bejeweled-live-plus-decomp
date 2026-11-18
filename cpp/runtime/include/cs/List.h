// System.Collections.Generic.List<T>. Iteration checks the version like .NET and throws
// InvalidOperationException when the list changes during a foreach.
#pragma once

#include "Array.h"
#include "Core.h"
#include "Sort.h"
#include "Vec.h"

#include <algorithm>
#include <initializer_list>

namespace cs {

template <class T>
class List : public virtual Object
{
public:
    using value_type = T;

    List() = default;
    explicit List(int32_t capacity)
    {
        if (capacity < 0) ThrowArgumentOutOfRange("capacity");
        items_.set_capacity(size_t(capacity));
    }
    List(std::initializer_list<T> items) : items_(items) {}
    // new List<T>(collection)
    template <class C, std::enable_if_t<detail::IsRefLike<C>::value, int> = 0>
    explicit List(const C& collection)
    {
        if (!collection) ThrowArgumentNull("collection");
        for (auto&& v : *collection) items_.push_back(v);
    }

    int32_t Count() const noexcept { return int32_t(items_.size()); }
    int32_t Capacity() const noexcept { return int32_t(items_.capacity()); }
    void SetCapacity(int32_t value)
    {
        if (value < Count()) ThrowArgumentOutOfRange("value");
        items_.set_capacity(size_t(value));
    }

    T& operator[](int32_t index)
    {
        if (uint32_t(index) >= uint32_t(items_.size())) ThrowArgumentOutOfRange("index");
        return items_[size_t(index)];
    }

    void Add(T item)
    {
        ++version_;
        items_.push_back(std::move(item));
    }

    template <class C>
    void AddRange(const C& collection)
    {
        if (!collection) ThrowArgumentNull("collection");
        if (static_cast<const void*>(collection.get()) == this)
        {
            detail::Vec<T> copy = items_;
            for (auto& v : copy) items_.push_back(v);
        }
        else
            for (auto&& v : *collection) items_.push_back(v);
        ++version_;
    }

    void Insert(int32_t index, T item)
    {
        if (uint32_t(index) > uint32_t(items_.size())) ThrowArgumentOutOfRange("index");
        items_.insert(size_t(index), std::move(item));
        ++version_;
    }

    template <class C>
    void InsertRange(int32_t index, const C& collection)
    {
        if (!collection) ThrowArgumentNull("collection");
        if (uint32_t(index) > uint32_t(items_.size())) ThrowArgumentOutOfRange("index");
        detail::Vec<T> incoming;
        for (auto&& v : *collection) incoming.push_back(v);
        for (size_t i = 0; i < incoming.size(); ++i) items_.insert(size_t(index) + i, incoming[i]);
        ++version_;
    }

    bool Remove(In<T> item)
    {
        int32_t i = IndexOf(item);
        if (i < 0) return false;
        RemoveAt(i);
        return true;
    }

    void RemoveAt(int32_t index)
    {
        if (uint32_t(index) >= uint32_t(items_.size())) ThrowArgumentOutOfRange("index");
        items_.erase(size_t(index));
        ++version_;
    }

    void RemoveRange(int32_t index, int32_t count)
    {
        if (index < 0 || count < 0) ThrowArgumentOutOfRange(index < 0 ? "index" : "count");
        if (Count() - index < count) ThrowArgument("Offset and length were out of bounds.");
        if (count > 0)
        {
            items_.erase(size_t(index), size_t(count));
            ++version_;
        }
    }

    template <class Pred>
    int32_t RemoveAll(Pred&& match)
    {
        int32_t removed = 0;
        for (int32_t i = Count() - 1; i >= 0; --i)
            if (Invoke(match, items_[size_t(i)]))
            {
                items_.erase(size_t(i));
                ++removed;
            }
        if (removed) ++version_;
        return removed;
    }

    void Clear()
    {
        ++version_;
        items_.clear();
    }

    bool Contains(In<T> item) { return IndexOf(item) >= 0; }

    int32_t IndexOf(In<T> item)
    {
        for (size_t i = 0; i < items_.size(); ++i)
            if (EqualityComparer<T>::Equals(items_[i], item)) return int32_t(i);
        return -1;
    }
    int32_t IndexOf(In<T> item, int32_t start)
    {
        if (uint32_t(start) > uint32_t(items_.size())) ThrowArgumentOutOfRange("index");
        for (size_t i = size_t(start); i < items_.size(); ++i)
            if (EqualityComparer<T>::Equals(items_[i], item)) return int32_t(i);
        return -1;
    }
    int32_t LastIndexOf(In<T> item)
    {
        for (size_t i = items_.size(); i-- > 0;)
            if (EqualityComparer<T>::Equals(items_[i], item)) return int32_t(i);
        return -1;
    }

    template <class Pred>
    int32_t FindIndex(Pred&& match)
    {
        for (size_t i = 0; i < items_.size(); ++i)
            if (Invoke(match, items_[i])) return int32_t(i);
        return -1;
    }
    template <class Pred>
    T Find(Pred&& match)
    {
        for (size_t i = 0; i < items_.size(); ++i)
            if (Invoke(match, items_[i])) return items_[i];
        return T();
    }
    template <class Pred>
    bool Exists(Pred&& match) { return FindIndex(std::forward<Pred>(match)) >= 0; }
    template <class Fn>
    void ForEach(Fn&& action)
    {
        int32_t v = version_;
        for (size_t i = 0; i < items_.size(); ++i)
        {
            if (v != version_) break;
            Invoke(action, items_[i]);
        }
        if (v != version_) ThrowInvalidOperation("Collection was modified; enumeration operation may not execute.");
    }

    void Reverse()
    {
        std::reverse(items_.begin(), items_.end());
        ++version_;
    }
    void Reverse(int32_t index, int32_t count)
    {
        if (index < 0 || count < 0 || Count() - index < count) ThrowArgument("Offset and length were out of bounds.");
        std::reverse(items_.begin() + index, items_.begin() + index + count);
        ++version_;
    }

    void Sort()
    {
        SortHelper::Sort(items_.data(), Count(), DefaultComparison<T>());
        ++version_;
    }
    void Sort(const Ref<IComparer<T>>& comparer)
    {
        SortHelper::Sort(items_.data(), Count(), comparer);
        ++version_;
    }
    void Sort(const Ref<Comparison<T>>& comparison)
    {
        SortHelper::Sort(items_.data(), Count(), comparison);
        ++version_;
    }
    void Sort(int32_t index, int32_t count, const Ref<IComparer<T>>& comparer)
    {
        if (index < 0 || count < 0 || Count() - index < count) ThrowArgument("Offset and length were out of bounds.");
        SortHelper::Sort(items_.data() + index, count, comparer);
        ++version_;
    }

    // Array.BinarySearch semantics: the index, or the complement of the insertion point.
    int32_t BinarySearch(In<T> item) { return BinarySearch(0, Count(), item, nullptr); }
    int32_t BinarySearch(In<T> item, const Ref<IComparer<T>>& comparer) { return BinarySearch(0, Count(), item, comparer); }
    int32_t BinarySearch(int32_t index, int32_t count, In<T> item, const Ref<IComparer<T>>& comparer)
    {
        if (index < 0 || count < 0 || Count() - index < count) ThrowArgument("Offset and length were out of bounds.");
        int32_t lo = index, hi = index + count - 1;
        while (lo <= hi)
        {
            int32_t i = lo + ((hi - lo) >> 1);
            int32_t order = comparer ? comparer->Compare(items_[size_t(i)], item) : DefaultCompare<T>(items_[size_t(i)], item);
            if (order == 0) return i;
            if (order < 0)
                lo = i + 1;
            else
                hi = i - 1;
        }
        return ~lo;
    }

    Ref<Array<T>> ToArray()
    {
        auto a = New<Array<T>>(Count());
        std::copy(items_.begin(), items_.end(), a->data());
        return a;
    }
    void CopyTo(const Ref<Array<T>>& array) { CopyTo(array, 0); }
    void CopyTo(const Ref<Array<T>>& array, int32_t arrayIndex)
    {
        if (!array) ThrowArgumentNull("array");
        if (arrayIndex < 0 || int64_t(arrayIndex) + Count() > array->Length())
            ThrowArgument("Destination array was not long enough.");
        std::copy(items_.begin(), items_.end(), array->data() + arrayIndex);
    }
    Ref<List<T>> GetRange(int32_t index, int32_t count)
    {
        if (index < 0 || count < 0 || Count() - index < count) ThrowArgument("Offset and length were out of bounds.");
        auto r = New<List<T>>(count);
        for (int32_t i = 0; i < count; ++i) r->items_.push_back(items_[size_t(index + i)]);
        return r;
    }
    void TrimExcess()
    {
        if (items_.size() < size_t(double(items_.capacity()) * 0.9)) items_.set_capacity(items_.size());
    }

    // foreach: yields copies (like List<T>.Enumerator.Current) and checks for modification.
    class iterator
    {
    public:
        iterator(List* list, size_t index) : list_(list), index_(index), version_(list->version_) {}
        T& operator*() const { return list_->items_[index_]; }
        iterator& operator++()
        {
            if (version_ != list_->version_) ThrowInvalidOperation("Collection was modified; enumeration operation may not execute.");
            ++index_;
            return *this;
        }
        bool operator!=(const iterator& o) const
        {
            if (version_ != list_->version_) ThrowInvalidOperation("Collection was modified; enumeration operation may not execute.");
            return index_ < list_->items_.size() && index_ != o.index_;
        }

    private:
        List* list_;
        size_t index_;
        int32_t version_;
    };
    iterator begin() { return iterator(this, 0); }
    iterator end() { return iterator(this, size_t(-1)); }

    T* data() noexcept { return items_.data(); }

private:
    template <class F, class... A>
    static decltype(auto) Invoke(F& f, A&&... a)
    {
        if constexpr (detail::IsRefLike<std::decay_t<F>>::value)
            return f->Invoke(std::forward<A>(a)...);
        else
            return f(std::forward<A>(a)...);
    }

    detail::Vec<T> items_;
    int32_t version_ = 0;
};

}  // namespace cs
