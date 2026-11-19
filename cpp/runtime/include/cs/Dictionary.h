// System.Collections.Generic.Dictionary<TKey, TValue>, HashSet<T> and KeyValuePair<TKey, TValue>.
//
// The game iterates dictionaries, so the order matters. .NET enumerates its entries array in index order, and
// removed slots go on a LIFO free list that later insertions reuse. This class keeps the same entries array
// and free list (only the bucket hashing differs, which doesn't affect order), so iteration matches .NET 8
// exactly for any sequence of Add/Remove/Clear.
#pragma once

#include "Array.h"
#include "Core.h"
#include "Sort.h"
#include "Vec.h"

#include <vector>

namespace cs {

template <class K, class V>
struct KeyValuePair
{
    K Key{};
    V Value{};

    KeyValuePair() = default;
    KeyValuePair(K key, V value) : Key(std::move(key)), Value(std::move(value)) {}

    friend bool operator==(const KeyValuePair& a, const KeyValuePair& b)
    {
        return EqualityComparer<K>::Equals(a.Key, b.Key) && EqualityComparer<V>::Equals(a.Value, b.Value);
    }
    friend bool operator!=(const KeyValuePair& a, const KeyValuePair& b) { return !(a == b); }
    int32_t GetHashCode() const { return EqualityComparer<K>::Hash(Key) * 31 + EqualityComparer<V>::Hash(Value); }
};

namespace detail {

// Entries array + free list, shared by Dictionary and HashSet.
template <class K, class Payload>
class HashTable
{
public:
    struct Entry
    {
        uint32_t hash = 0;
        int32_t next = -1;  // >= -1: in use (index of next in chain, -1 = end). < -1: free (encodes free list)
        K key{};
        Payload payload{};
    };

    static constexpr int32_t kStartOfFreeList = -3;

    int32_t Count() const noexcept { return int32_t(entries_.size()) - freeCount_; }
    int32_t Version() const noexcept { return version_; }

    int32_t Find(In<K> key) const
    {
        if (buckets_.empty()) return -1;
        uint32_t h = Hash(key);
        int32_t i = buckets_[h & mask_] - 1;
        while (i >= 0)
        {
            const Entry& e = entries_[size_t(i)];
            if (e.hash == h && EqualityComparer<K>::Equals(e.key, key)) return i;
            i = e.next;
        }
        return -1;
    }

    // Returns the entry index and whether it was newly added.
    std::pair<int32_t, bool> Insert(In<K> key)
    {
        int32_t found = Find(key);
        if (found >= 0) return {found, false};
        uint32_t h = Hash(key);
        int32_t index;
        if (freeCount_ > 0)
        {
            index = freeList_;
            freeList_ = kStartOfFreeList - entries_[size_t(index)].next;
            --freeCount_;
        }
        else
        {
            index = int32_t(entries_.size());
            entries_.push_back(Entry{});
            // Not linked yet: mark it free so Rehash skips it.
            entries_.back().next = kStartOfFreeList;
            if (entries_.size() > buckets_.size()) Rehash(buckets_.empty() ? 4 : buckets_.size() * 2);
        }
        Entry& e = entries_[size_t(index)];
        e.hash = h;
        e.key = key;
        e.payload = Payload{};
        int32_t& bucket = buckets_[h & mask_];
        e.next = bucket - 1;
        bucket = index + 1;
        ++version_;
        return {index, true};
    }

    bool Remove(In<K> key)
    {
        if (buckets_.empty()) return false;
        uint32_t h = Hash(key);
        int32_t* link = &buckets_[h & mask_];
        int32_t i = *link - 1;
        int32_t last = -1;
        while (i >= 0)
        {
            Entry& e = entries_[size_t(i)];
            if (e.hash == h && EqualityComparer<K>::Equals(e.key, key))
            {
                if (last < 0)
                    *link = e.next + 1;
                else
                    entries_[size_t(last)].next = e.next;
                e.next = kStartOfFreeList - freeList_;
                e.key = K{};
                e.payload = Payload{};
                freeList_ = i;
                ++freeCount_;
                return true;  // .NET doesn't bump the version on Remove
            }
            last = i;
            i = e.next;
        }
        return false;
    }

    void Clear()
    {
        if (entries_.empty()) return;
        entries_.clear();
        std::fill(buckets_.begin(), buckets_.end(), 0);
        freeList_ = -1;
        freeCount_ = 0;
    }

    bool InUse(size_t i) const noexcept { return entries_[i].next >= -1; }
    size_t Slots() const noexcept { return entries_.size(); }
    Entry& At(size_t i) noexcept { return entries_[i]; }

private:
    static uint32_t Hash(In<K> key)
    {
        uint32_t h = uint32_t(EqualityComparer<K>::Hash(key));
        h ^= h >> 16;
        h *= 0x7feb352dU;
        h ^= h >> 15;
        return h;
    }

    void Rehash(size_t size)
    {
        buckets_.assign(size, 0);
        mask_ = uint32_t(size - 1);
        for (size_t i = 0; i < entries_.size(); ++i)
        {
            Entry& e = entries_[i];
            if (e.next < -1) continue;
            int32_t& bucket = buckets_[e.hash & mask_];
            e.next = bucket - 1;
            bucket = int32_t(i) + 1;
        }
    }

    std::vector<int32_t> buckets_;  // 1-based entry index, 0 = empty
    std::vector<Entry> entries_;
    uint32_t mask_ = 0;
    int32_t freeList_ = -1;
    int32_t freeCount_ = 0;
    int32_t version_ = 0;
};

[[noreturn]] inline void ThrowModified()
{
    ThrowInvalidOperation("Collection was modified; enumeration operation may not execute.");
}

}  // namespace detail

template <class K, class V>
class Dictionary : public virtual Object
{
    using Table = detail::HashTable<K, V>;

public:
    Dictionary() = default;
    explicit Dictionary(int32_t capacity)
    {
        if (capacity < 0) ThrowArgumentOutOfRange("capacity");
    }

    int32_t Count() const noexcept { return table_.Count(); }

    void Add(In<K> key, V value)
    {
        CheckKey(key);
        auto [i, added] = table_.Insert(key);
        if (!added) ThrowArgument("An item with the same key has already been added.");
        table_.At(size_t(i)).payload = std::move(value);
    }

    bool TryAdd(In<K> key, V value)
    {
        CheckKey(key);
        auto [i, added] = table_.Insert(key);
        if (added) table_.At(size_t(i)).payload = std::move(value);
        return added;
    }

    // dict[key] (get). Missing keys throw KeyNotFoundException.
    V& operator[](In<K> key)
    {
        CheckKey(key);
        int32_t i = table_.Find(key);
        if (i < 0) ThrowKeyNotFound();
        return table_.At(size_t(i)).payload;
    }
    // dict[key] = value
    void Set(In<K> key, V value)
    {
        CheckKey(key);
        auto [i, added] = table_.Insert(key);
        (void)added;
        table_.At(size_t(i)).payload = std::move(value);
    }

    bool TryGetValue(In<K> key, V& value)
    {
        CheckKey(key);
        int32_t i = table_.Find(key);
        if (i < 0)
        {
            value = V{};
            return false;
        }
        value = table_.At(size_t(i)).payload;
        return true;
    }

    bool ContainsKey(In<K> key)
    {
        CheckKey(key);
        return table_.Find(key) >= 0;
    }

    bool ContainsValue(In<V> value)
    {
        for (size_t i = 0; i < table_.Slots(); ++i)
            if (table_.InUse(i) && EqualityComparer<V>::Equals(table_.At(i).payload, value)) return true;
        return false;
    }

    bool Remove(In<K> key)
    {
        CheckKey(key);
        return table_.Remove(key);
    }

    void Clear() { table_.Clear(); }

    // ---- enumeration ----
    template <class Project>
    class Iterator
    {
    public:
        Iterator(Dictionary* d, size_t i) : d_(d), i_(i), version_(d->table_.Version()) { Skip(); }
        decltype(auto) operator*() const { return Project()(d_->table_.At(i_)); }
        Iterator& operator++()
        {
            if (version_ != d_->table_.Version()) detail::ThrowModified();
            ++i_;
            Skip();
            return *this;
        }
        bool operator!=(const Iterator& o) const
        {
            if (version_ != d_->table_.Version()) detail::ThrowModified();
            return i_ != o.i_ && i_ < d_->table_.Slots();
        }

    private:
        void Skip()
        {
            while (i_ < d_->table_.Slots() && !d_->table_.InUse(i_)) ++i_;
        }
        Dictionary* d_;
        size_t i_;
        int32_t version_;
    };

    struct ProjectPair
    {
        KeyValuePair<K, V> operator()(typename Table::Entry& e) const { return {e.key, e.payload}; }
    };
    struct ProjectKey
    {
        K& operator()(typename Table::Entry& e) const { return e.key; }
    };
    struct ProjectValue
    {
        V& operator()(typename Table::Entry& e) const { return e.payload; }
    };

    Iterator<ProjectPair> begin() { return {this, 0}; }
    Iterator<ProjectPair> end() { return {this, size_t(-1)}; }

    // dict.Keys / dict.Values: live views, like .NET's KeyCollection / ValueCollection.
    template <class Project, class T>
    class View final : public virtual Object
    {
    public:
        explicit View(Ref<Dictionary> d) : d_(std::move(d)) {}
        int32_t Count() const { return d_->Count(); }
        Iterator<Project> begin() { return {d_.get(), 0}; }
        Iterator<Project> end() { return {d_.get(), size_t(-1)}; }
        void CopyTo(const Ref<Array<T>>& array, int32_t index)
        {
            if (!array) ThrowArgumentNull("array");
            if (index < 0 || int64_t(index) + Count() > array->Length()) ThrowArgument("Destination array is not long enough.");
            for (auto&& v : *this) (*array)[index++] = v;
        }
        Ref<Array<T>> ToArray()
        {
            auto a = New<Array<T>>(Count());
            CopyTo(a, 0);
            return a;
        }

    private:
        Ref<Dictionary> d_;
    };
    using KeyCollection = View<ProjectKey, K>;
    using ValueCollection = View<ProjectValue, V>;

    Ref<KeyCollection> Keys() { return New<KeyCollection>(Ref<Dictionary>(this)); }
    Ref<ValueCollection> Values() { return New<ValueCollection>(Ref<Dictionary>(this)); }

private:
    static void CheckKey(In<K> key)
    {
        if constexpr (detail::IsRefLike<K>::value)
        {
            if (!key) ThrowArgumentNull("key");
        }
        else if constexpr (std::is_same_v<K, String>)
        {
            if (key.IsNull()) ThrowArgumentNull("key");
        }
    }

    Table table_;
};

template <class T>
class HashSet : public virtual Object
{
    struct Empty {};
    using Table = detail::HashTable<T, Empty>;

public:
    HashSet() = default;

    int32_t Count() const noexcept { return table_.Count(); }
    bool Add(In<T> item) { return table_.Insert(item).second; }
    bool Contains(In<T> item) { return table_.Find(item) >= 0; }
    bool Remove(In<T> item) { return table_.Remove(item); }
    void Clear() { table_.Clear(); }

    class iterator
    {
    public:
        iterator(HashSet* s, size_t i) : s_(s), i_(i), version_(s->table_.Version()) { Skip(); }
        T& operator*() const { return s_->table_.At(i_).key; }
        iterator& operator++()
        {
            if (version_ != s_->table_.Version()) detail::ThrowModified();
            ++i_;
            Skip();
            return *this;
        }
        bool operator!=(const iterator& o) const { return i_ != o.i_ && i_ < s_->table_.Slots(); }

    private:
        void Skip()
        {
            while (i_ < s_->table_.Slots() && !s_->table_.InUse(i_)) ++i_;
        }
        HashSet* s_;
        size_t i_;
        int32_t version_;
    };
    iterator begin() { return {this, 0}; }
    iterator end() { return {this, size_t(-1)}; }

private:
    Table table_;
};

}  // namespace cs
