// System.Collections.Generic.IEnumerable<T> (as a base interface only; the translated code iterates with
// begin()/end()) and System.Collections.ObjectModel.Collection<T> / ReadOnlyCollection<T> over a std::vector.
#pragma once
#include "cs/Lang.h"

#include <vector>

namespace System::Collections::Generic {

template <class T>
class IEnumerable : public virtual ::cs::Object
{
public:
};

}  // namespace System::Collections::Generic

namespace System::Collections::ObjectModel {

template <class T>
class Collection : public virtual ::cs::Object, public virtual ::System::Collections::Generic::IEnumerable<T>
{
public:
    Collection() {}
    T* begin() { return items_.data(); }
    T* end() { return items_.data() + items_.size(); }
    int32_t Count() { return int32_t(items_.size()); }
    void Add(T item) { items_.push_back(std::move(item)); }
    T get_Item(int32_t index)
    {
        if (uint32_t(index) >= items_.size()) ::cs::ThrowArgumentOutOfRange("index");
        return items_[size_t(index)];
    }

protected:
    std::vector<T> items_;
};

template <class T>
class ReadOnlyCollection : public virtual ::cs::Object, public virtual ::System::Collections::Generic::IEnumerable<T>
{
public:
    ReadOnlyCollection() {}
    explicit ReadOnlyCollection(std::vector<T> items) : items_(std::move(items)) {}
    T* begin() { return items_.data(); }
    T* end() { return items_.data() + items_.size(); }
    int32_t Count() { return int32_t(items_.size()); }
    T get_Item(int32_t index)
    {
        if (uint32_t(index) >= items_.size()) ::cs::ThrowArgumentOutOfRange("index");
        return items_[size_t(index)];
    }

protected:
    std::vector<T> items_;
};

}  // namespace System::Collections::ObjectModel
