// LinkedList<T>, Stack<T>, Queue<T>, ConcurrentQueue<T>, Nullable<T>, and an umbrella include for the rest.
#pragma once

#include "Array.h"
#include "Core.h"
#include "Dictionary.h"
#include "List.h"
#include "Sort.h"
#include "Vec.h"

#include <deque>
#include <mutex>

namespace cs {

template <class T>
class LinkedList;

template <class T>
class LinkedListNode final : public virtual Object
{
    friend class LinkedList<T>;

public:
    explicit LinkedListNode(T value) : Value(std::move(value)) {}

    T Value;

    Ref<LinkedListNode> Next() const { return next_; }
    Ref<LinkedListNode> Previous() const { return Ref<LinkedListNode>(prev_); }
    Ref<LinkedList<T>> List() const { return Ref<LinkedList<T>>(list_); }

private:
    Ref<LinkedListNode> next_;     // owning, towards the tail
    LinkedListNode* prev_ = nullptr;
    LinkedList<T>* list_ = nullptr;
};

template <class T>
class LinkedList : public virtual Object
{
public:
    using Node = LinkedListNode<T>;

    LinkedList() = default;
    ~LinkedList() override { Clear(); }

    int32_t Count() const noexcept { return count_; }
    Ref<Node> First() const { return head_; }
    Ref<Node> Last() const { return Ref<Node>(tail_); }

    Ref<Node> AddLast(T value)
    {
        auto n = New<Node>(std::move(value));
        AddLast(n);
        return n;
    }
    void AddLast(const Ref<Node>& n)
    {
        Validate(n);
        n->list_ = this;
        n->prev_ = tail_;
        if (tail_)
            tail_->next_ = n;
        else
            head_ = n;
        tail_ = n.get();
        ++count_;
        ++version_;
    }

    Ref<Node> AddFirst(T value)
    {
        auto n = New<Node>(std::move(value));
        AddFirst(n);
        return n;
    }
    void AddFirst(const Ref<Node>& n)
    {
        Validate(n);
        n->list_ = this;
        n->next_ = head_;
        if (head_)
            head_->prev_ = n.get();
        else
            tail_ = n.get();
        head_ = n;
        ++count_;
        ++version_;
    }

    Ref<Node> AddAfter(const Ref<Node>& node, T value)
    {
        Owned(node);
        auto n = New<Node>(std::move(value));
        InsertAfter(node.get(), n);
        return n;
    }
    Ref<Node> AddBefore(const Ref<Node>& node, T value)
    {
        Owned(node);
        auto n = New<Node>(std::move(value));
        if (node->prev_)
            InsertAfter(node->prev_, n);
        else
            AddFirst(n);
        return n;
    }

    Ref<Node> Find(In<T> value) const
    {
        for (Node* n = head_.get(); n; n = n->next_.get())
            if (EqualityComparer<T>::Equals(n->Value, value)) return Ref<Node>(n);
        return nullptr;
    }
    Ref<Node> FindLast(In<T> value) const
    {
        for (Node* n = tail_; n; n = n->prev_)
            if (EqualityComparer<T>::Equals(n->Value, value)) return Ref<Node>(n);
        return nullptr;
    }
    bool Contains(In<T> value) const { return Find(value) != nullptr; }

    bool Remove(In<T> value)
    {
        Ref<Node> n = Find(value);
        if (!n) return false;
        Unlink(n.get());
        return true;
    }
    void Remove(const Ref<Node>& node)
    {
        Owned(node);
        Unlink(node.get());
    }
    void RemoveFirst()
    {
        if (!head_) ThrowInvalidOperation("The LinkedList is empty.");
        Unlink(head_.get());
    }
    void RemoveLast()
    {
        if (!tail_) ThrowInvalidOperation("The LinkedList is empty.");
        Unlink(tail_);
    }

    void Clear()
    {
        // Iterative, so long lists don't recurse through node destructors.
        Ref<Node> n = std::move(head_);
        while (n)
        {
            Ref<Node> next = std::move(n->next_);
            n->prev_ = nullptr;
            n->list_ = nullptr;
            n = std::move(next);
        }
        tail_ = nullptr;
        count_ = 0;
        ++version_;
    }

    class iterator
    {
    public:
        iterator(LinkedList* l, Node* n) : l_(l), n_(n), version_(l->version_) {}
        T& operator*() const { return n_->Value; }
        iterator& operator++()
        {
            if (version_ != l_->version_) detail::ThrowModified();
            n_ = n_->next_.get();
            return *this;
        }
        bool operator!=(const iterator& o) const
        {
            if (version_ != l_->version_) detail::ThrowModified();
            return n_ != o.n_;
        }

    private:
        LinkedList* l_;
        Node* n_;
        int32_t version_;
    };
    iterator begin() { return {this, head_.get()}; }
    iterator end() { return {this, nullptr}; }

private:
    void Validate(const Ref<Node>& n) const
    {
        if (!n) ThrowArgumentNull("node");
        if (n->list_ != nullptr) ThrowInvalidOperation("The LinkedList node already belongs to a LinkedList.");
    }
    void Owned(const Ref<Node>& n) const
    {
        if (!n) ThrowArgumentNull("node");
        if (n->list_ != this) ThrowInvalidOperation("The LinkedList node does not belong to current LinkedList.");
    }
    void InsertAfter(Node* at, const Ref<Node>& n)
    {
        Validate(n);
        n->list_ = this;
        n->prev_ = at;
        n->next_ = std::move(at->next_);
        if (n->next_)
            n->next_->prev_ = n.get();
        else
            tail_ = n.get();
        at->next_ = n;
        ++count_;
        ++version_;
    }
    void Unlink(Node* n)
    {
        Ref<Node> keep(n);
        if (n->next_)
            n->next_->prev_ = n->prev_;
        else
            tail_ = n->prev_;
        if (n->prev_)
            n->prev_->next_ = std::move(n->next_);
        else
            head_ = std::move(n->next_);
        n->next_ = nullptr;
        n->prev_ = nullptr;
        n->list_ = nullptr;
        --count_;
        ++version_;
    }

    Ref<Node> head_;
    Node* tail_ = nullptr;
    int32_t count_ = 0;
    int32_t version_ = 0;
};

template <class T>
class Stack : public virtual Object
{
public:
    Stack() = default;
    explicit Stack(int32_t capacity) { items_.set_capacity(size_t(capacity < 0 ? 0 : capacity)); }

    int32_t Count() const noexcept { return int32_t(items_.size()); }
    void Push(T item)
    {
        items_.push_back(std::move(item));
        ++version_;
    }
    T Pop()
    {
        if (items_.empty()) ThrowInvalidOperation("Stack empty.");
        T v = items_.back();
        items_.pop_back();
        ++version_;
        return v;
    }
    T& Peek()
    {
        if (items_.empty()) ThrowInvalidOperation("Stack empty.");
        return items_.back();
    }
    bool TryPop(T& result)
    {
        if (items_.empty()) return false;
        result = Pop();
        return true;
    }
    bool Contains(In<T> item)
    {
        for (auto& v : items_)
            if (EqualityComparer<T>::Equals(v, item)) return true;
        return false;
    }
    void Clear()
    {
        items_.clear();
        ++version_;
    }
    // ToArray and foreach go from the top of the stack down.
    Ref<Array<T>> ToArray()
    {
        auto a = New<Array<T>>(Count());
        for (int32_t i = 0; i < Count(); ++i) (*a)[i] = items_[items_.size() - 1 - size_t(i)];
        return a;
    }

    class iterator
    {
    public:
        iterator(Stack* s, size_t remaining) : s_(s), remaining_(remaining), version_(s->version_) {}
        T& operator*() const { return s_->items_[remaining_ - 1]; }
        iterator& operator++()
        {
            if (version_ != s_->version_) detail::ThrowModified();
            --remaining_;
            return *this;
        }
        bool operator!=(const iterator& o) const { return remaining_ != o.remaining_; }

    private:
        Stack* s_;
        size_t remaining_;
        int32_t version_;
    };
    iterator begin() { return {this, items_.size()}; }
    iterator end() { return {this, 0}; }

private:
    detail::Vec<T> items_;
    int32_t version_ = 0;
};

template <class T>
class Queue : public virtual Object
{
public:
    Queue() = default;
    explicit Queue(int32_t) {}

    int32_t Count() const noexcept { return int32_t(items_.size()); }
    void Enqueue(T item)
    {
        items_.push_back(std::move(item));
        ++version_;
    }
    T Dequeue()
    {
        if (items_.empty()) ThrowInvalidOperation("Queue empty.");
        T v = std::move(items_.front());
        items_.pop_front();
        ++version_;
        return v;
    }
    T& Peek()
    {
        if (items_.empty()) ThrowInvalidOperation("Queue empty.");
        return items_.front();
    }
    bool TryDequeue(T& result)
    {
        if (items_.empty()) return false;
        result = Dequeue();
        return true;
    }
    bool Contains(In<T> item)
    {
        for (auto& v : items_)
            if (EqualityComparer<T>::Equals(v, item)) return true;
        return false;
    }
    void Clear()
    {
        items_.clear();
        ++version_;
    }
    Ref<Array<T>> ToArray()
    {
        auto a = New<Array<T>>(Count());
        for (int32_t i = 0; i < Count(); ++i) (*a)[i] = items_[size_t(i)];
        return a;
    }
    auto begin() { return items_.begin(); }
    auto end() { return items_.end(); }

private:
    std::deque<T> items_;
    int32_t version_ = 0;
};

// System.Collections.Concurrent.ConcurrentQueue<T>
template <class T>
class ConcurrentQueue : public virtual Object
{
public:
    void Enqueue(T item)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        items_.push_back(std::move(item));
    }
    bool TryDequeue(T& result)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (items_.empty()) return false;
        result = std::move(items_.front());
        items_.pop_front();
        return true;
    }
    int32_t Count()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return int32_t(items_.size());
    }
    bool IsEmpty() { return Count() == 0; }

private:
    std::mutex mutex_;
    std::deque<T> items_;
};

// T? for value types.
template <class T>
class Nullable
{
public:
    Nullable() = default;
    Nullable(std::nullptr_t) {}
    Nullable(T v) : value_(std::move(v)), has_(true) {}

    bool HasValue() const noexcept { return has_; }
    const T& Value() const
    {
        if (!has_) ThrowInvalidOperation("Nullable object must have a value.");
        return value_;
    }
    T GetValueOrDefault() const { return has_ ? value_ : T(); }
    T GetValueOrDefault(T fallback) const { return has_ ? value_ : fallback; }

    friend bool operator==(const Nullable& a, const Nullable& b)
    {
        return a.has_ == b.has_ && (!a.has_ || a.value_ == b.value_);
    }
    friend bool operator!=(const Nullable& a, const Nullable& b) { return !(a == b); }
    friend bool operator==(const Nullable& a, std::nullptr_t) { return !a.has_; }
    friend bool operator!=(const Nullable& a, std::nullptr_t) { return a.has_; }

private:
    T value_{};
    bool has_ = false;
};

}  // namespace cs
