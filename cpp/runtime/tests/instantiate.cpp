// Explicitly instantiates the runtime's class templates with representative arguments, so every member
// compiles even when no test calls it.
#include "cs/Array.h"
#include "cs/BitConverter.h"
#include "cs/Collections.h"
#include "cs/DateTime.h"
#include "cs/Delegate.h"
#include "cs/Dictionary.h"
#include "cs/Exceptions.h"
#include "cs/IO.h"
#include "cs/Linq.h"
#include "cs/List.h"
#include "cs/Math.h"
#include "cs/Text.h"

namespace inst {
struct Point
{
    int32_t X = 0, Y = 0;
    bool operator==(const Point& o) const { return X == o.X && Y == o.Y; }
    int32_t GetHashCode() const { return X * 31 + Y; }
    bool Equals(const Point& o) const { return *this == o; }
    int32_t CompareTo(const Point& o) const { return X != o.X ? (X < o.X ? -1 : 1) : (Y < o.Y ? -1 : Y > o.Y ? 1 : 0); }
    cs::String ToString() const { return cs::Concat(X, cs::String(u","), Y); }
};
class Node : public virtual cs::Object
{
};
}  // namespace inst

template class cs::Array<int32_t>;
template class cs::Array<cs::String>;
template class cs::Array<cs::Ref<inst::Node>>;
template class cs::Array<inst::Point>;
template class cs::Array2D<int32_t>;
template class cs::List<int32_t>;
template class cs::List<float>;
template class cs::List<cs::String>;
template class cs::List<cs::Ref<inst::Node>>;
template class cs::List<inst::Point>;
template class cs::Dictionary<int32_t, int32_t>;
template class cs::Dictionary<cs::String, cs::Ref<inst::Node>>;
template class cs::Dictionary<cs::Ref<inst::Node>, cs::String>;
template class cs::Dictionary<inst::Point, int32_t>;
template class cs::HashSet<int32_t>;
template class cs::HashSet<cs::String>;
template class cs::LinkedList<int32_t>;
template class cs::LinkedList<cs::Ref<inst::Node>>;
template class cs::Stack<int32_t>;
template class cs::Queue<cs::String>;
template class cs::ConcurrentQueue<int32_t>;
template class cs::Delegate<void()>;
template class cs::Delegate<int32_t(int32_t, const cs::String&)>;
