// Growable contiguous storage used by the collections. Unlike std::vector it has no bool specialisation, so
// T& works for every element type (C# bool[] and List<bool> hand out references).
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <utility>

namespace cs::detail {

template <class T>
class Vec
{
public:
    Vec() noexcept = default;
    explicit Vec(size_t n) { resize(n); }
    Vec(std::initializer_list<T> items) { assign(items.begin(), items.end()); }
    Vec(const Vec& o) { assign(o.begin(), o.end()); }
    Vec(Vec&& o) noexcept
        : data_(std::move(o.data_)), size_(std::exchange(o.size_, 0)), capacity_(std::exchange(o.capacity_, 0))
    {
    }
    Vec& operator=(Vec o) noexcept
    {
        swap(o);
        return *this;
    }

    void swap(Vec& o) noexcept
    {
        std::swap(data_, o.data_);
        std::swap(size_, o.size_);
        std::swap(capacity_, o.capacity_);
    }

    template <class It>
    void assign(It first, It last)
    {
        size_t n = size_t(std::distance(first, last));
        Vec tmp;
        tmp.reserve(n);
        for (; first != last; ++first) tmp.data_[tmp.size_++] = *first;
        swap(tmp);
    }

    size_t size() const noexcept { return size_; }
    size_t capacity() const noexcept { return capacity_; }
    bool empty() const noexcept { return size_ == 0; }
    T* data() noexcept { return data_.get(); }
    const T* data() const noexcept { return data_.get(); }
    T& operator[](size_t i) noexcept { return data_[i]; }
    const T& operator[](size_t i) const noexcept { return data_[i]; }
    T* begin() noexcept { return data_.get(); }
    T* end() noexcept { return data_.get() + size_; }
    const T* begin() const noexcept { return data_.get(); }
    const T* end() const noexcept { return data_.get() + size_; }
    T& back() noexcept { return data_[size_ - 1]; }

    // Capacity exactly as requested (List<T>.Capacity is observable).
    void set_capacity(size_t n)
    {
        if (n < size_) n = size_;
        if (n == capacity_) return;
        std::unique_ptr<T[]> fresh(n ? new T[n]() : nullptr);
        for (size_t i = 0; i < size_; ++i) fresh[i] = std::move(data_[i]);
        data_ = std::move(fresh);
        capacity_ = n;
    }
    void reserve(size_t n)
    {
        if (n > capacity_) set_capacity(n);
    }

    // .NET List growth: 4, then doubling.
    void grow_for(size_t needed)
    {
        if (needed <= capacity_) return;
        size_t next = capacity_ == 0 ? 4 : capacity_ * 2;
        if (next < needed) next = needed;
        set_capacity(next);
    }

    void push_back(T v)
    {
        grow_for(size_ + 1);
        data_[size_++] = std::move(v);
    }
    void pop_back()
    {
        data_[--size_] = T();
    }
    void resize(size_t n)
    {
        if (n > capacity_) set_capacity(n);
        for (size_t i = n; i < size_; ++i) data_[i] = T();  // release what's dropped
        size_ = n;
    }
    void clear() { resize(0); }

    void insert(size_t index, T v)
    {
        grow_for(size_ + 1);
        for (size_t i = size_; i > index; --i) data_[i] = std::move(data_[i - 1]);
        data_[index] = std::move(v);
        ++size_;
    }
    void erase(size_t index, size_t count = 1)
    {
        for (size_t i = index; i + count < size_; ++i) data_[i] = std::move(data_[i + count]);
        for (size_t i = size_ - count; i < size_; ++i) data_[i] = T();
        size_ -= count;
    }

private:
    std::unique_ptr<T[]> data_;
    size_t size_ = 0;
    size_t capacity_ = 0;
};

}  // namespace cs::detail
