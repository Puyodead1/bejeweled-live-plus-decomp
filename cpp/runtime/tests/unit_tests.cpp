// Behaviour the golden program can't show: exceptions, object lifetime, delegates, locking, files, the clock.
#include "test.h"

#include "cs/Array.h"
#include "cs/Collections.h"
#include "cs/DateTime.h"
#include "cs/Delegate.h"
#include "cs/Dictionary.h"
#include "cs/IO.h"
#include "cs/Linq.h"
#include "cs/List.h"
#include "cs/Math.h"
#include "cs/Text.h"

#include <atomic>
#include <limits>
#include <thread>
#include <vector>

#ifndef __SWITCH__
#include <filesystem>
#endif

using namespace cs;

namespace {

class Counter : public virtual Object
{
public:
    int32_t value = 0;
    void Add(int32_t n) { value += n; }
    void Twice(int32_t n) { value += 2 * n; }
};

class Node final : public virtual Object
{
public:
    Ref<Node> next;    // owning
    Ptr<Node> parent;  // back reference, not owning
};

String TempRoot()
{
#ifdef __SWITCH__
    return String(u"sdmc:/bj_runtime_tmp");
#else
    return Path::Combine(String(std::filesystem::temp_directory_path().u16string()), u"bj_runtime_tmp");
#endif
}

}  // namespace

// ---- exceptions ------------------------------------------------------------------------------------------

TEST(Exceptions_NullAndBounds)
{
    Ref<List<int32_t>> nothing;
    CHECK_THROWS(NullReferenceException, nothing->Count());
    CHECK_THROWS(NullReferenceException, String().Length());
    auto arr = New<Array<int32_t>>(3);
    CHECK_THROWS(IndexOutOfRangeException, (*arr)[3]);
    CHECK_THROWS(IndexOutOfRangeException, (*arr)[-1]);
    auto list = New<List<int32_t>>();
    list->Add(1);
    CHECK_THROWS(ArgumentOutOfRangeException, (*list)[1]);
    CHECK_THROWS(ArgumentOutOfRangeException, list->RemoveAt(5));
    CHECK_THROWS(ArgumentOutOfRangeException, String(u"abc").Substring(4));
    CHECK_THROWS(OverflowException, New<Array<int32_t>>(-1));
}

TEST(Exceptions_Collections)
{
    auto d = New<Dictionary<String, int32_t>>();
    d->Add(u"a", 1);
    CHECK_THROWS(KeyNotFoundException, (*d)[u"b"]);
    CHECK_THROWS(ArgumentException, d->Add(u"a", 2));
    CHECK_THROWS(ArgumentNullException, d->Add(String(), 2));
    CHECK_EQ(d->Count(), 1);

    auto list = New<List<int32_t>>(std::initializer_list<int32_t>{1, 2, 3});
    CHECK_THROWS(InvalidOperationException, [&] {
        for (int32_t v : list)
            if (v == 2) list->Add(4);
    }());
    // Setting an existing key bumps the version; removing doesn't (.NET Core 3.0+ allows Remove while enumerating).
    d->Add(u"b", 2);
    d->Add(u"c", 3);
    CHECK_THROWS(InvalidOperationException, [&] {
        for (auto p : *d) d->Set(u"zz", p.Value);
    }());
    int32_t seen = 0;
    for (auto p : *d)
    {
        d->Remove(p.Key);
        ++seen;
    }
    CHECK_EQ(seen, 4);
    CHECK_EQ(d->Count(), 0);

    auto st = New<Stack<int32_t>>();
    CHECK_THROWS(InvalidOperationException, st->Pop());
    auto q = New<Queue<int32_t>>();
    CHECK_THROWS(InvalidOperationException, q->Dequeue());
    auto empty = New<List<int32_t>>();
    CHECK_THROWS(InvalidOperationException, Linq::First(empty));
}

TEST(Exceptions_Arithmetic)
{
    CHECK_THROWS(FormatException, Parse<int32_t>(u"abc"));
    CHECK_THROWS(FormatException, Parse<double>(u""));
    CHECK_THROWS(OverflowException, Parse<int32_t>(u"99999999999"));
    CHECK_THROWS(OverflowException, Parse<uint8_t>(u"256"));
    CHECK_THROWS(ArgumentNullException, Parse<int32_t>(String()));
    CHECK_EQ(Parse<int32_t>(u" -12 "), -12);
    CHECK_EQ(Parse<bool>(u"false"), false);
    CHECK_THROWS(DivideByZeroException, Div(1, 0));
    CHECK_THROWS(DivideByZeroException, Rem(int64_t(1), int64_t(0)));
    CHECK_THROWS(OverflowException, Div(std::numeric_limits<int32_t>::min(), -1));
    CHECK_THROWS(OverflowException, Math::Abs(std::numeric_limits<int32_t>::min()));
    CHECK_THROWS(ArithmeticException, Math::Sign(std::numeric_limits<double>::quiet_NaN()));
    CHECK_THROWS(OverflowException, Convert::ToInt32(3e9));
    CHECK_THROWS(ArgumentException, Math::Clamp(1, 5, 3));
}

TEST(Exceptions_MessagesAndCatch)
{
    try
    {
        ThrowArgumentOutOfRange("index");
    }
    catch (const Ref<Exception>& e)
    {
        CHECK(is<ArgumentException>(e));
        CHECK_EQ(e->Message(), String(u"Specified argument was out of the range of valid values. (Parameter 'index')"));
    }
    try
    {
        Throw(New<InvalidOperationException>(u"custom", New<FormatException>()));
    }
    catch (const Ref<Exception>& e)
    {
        CHECK_EQ(e->Message(), String(u"custom"));
        CHECK(is<FormatException>(e->InnerException()));
        CHECK_EQ(e->InnerException()->Message(), String(u"One of the identified items was in an invalid format."));
    }
    CHECK_THROWS(NullReferenceException, Throw(nullptr));
    Ref<Object> boxed = box(5);
    CHECK_THROWS(InvalidCastException, unbox<double>(boxed));
    CHECK_THROWS(InvalidCastException, cast<StringObject>(boxed));
}

// ---- object model ----------------------------------------------------------------------------------------

TEST(Objects_RefCounting)
{
    int64_t before = Object::LiveObjects();
    {
        auto a = New<Counter>();
        CHECK_EQ(a->RefCount(), 1);
        Ref<Counter> b = a;
        CHECK_EQ(a->RefCount(), 2);
        Ref<Object> o = b;
        CHECK_EQ(a->RefCount(), 3);
        Ptr<Counter> weak = a;
        CHECK_EQ(a->RefCount(), 3);
        CHECK(ReferenceEquals(weak, o));
        b = nullptr;
        CHECK_EQ(a->RefCount(), 2);
        CHECK_EQ(Object::LiveObjects(), before + 1);
    }
    CHECK_EQ(Object::LiveObjects(), before);

    // A parent/child pair with a non-owning back reference is freed.
    {
        auto root = New<Node>();
        root->next = New<Node>();
        root->next->parent = root;
        CHECK(root->next->parent == root);
    }
    CHECK_EQ(Object::LiveObjects(), before);
}

TEST(Objects_CastsAndBoxes)
{
    Ref<Object> o = New<Counter>();
    CHECK(is<Counter>(o));
    CHECK(!is<Node>(o));
    CHECK(as<Node>(o) == nullptr);
    CHECK(as<Counter>(o) != nullptr);
    CHECK(cast<Node>(Ref<Object>()) == nullptr);
    Ref<Object> b = box(int32_t(42));
    CHECK_EQ(unbox<int32_t>(b), 42);
    CHECK(is<Box<int32_t>>(b));
    String s = u"text";
    Ref<Object> so = s;
    CHECK_EQ(so->ToString(), s);
    CHECK(so->Equals(String(u"text")));
    CHECK_EQ(so->GetHashCode(), s.GetHashCode());
}

TEST(Strings_NullAndEquality)
{
    String n;
    CHECK(n == nullptr);
    CHECK(String::IsNullOrEmpty(n));
    CHECK_EQ(Concat(u"a", n, u"b"), String(u"ab"));
    CHECK(String(u"abc") == String(std::u16string(u"abc")));
    CHECK(String(u"abc") != String(u"abd"));
    CHECK(n != String::Empty);
    CHECK_EQ(String(u"abc").GetHashCode(), String(std::u16string(u"ab") + u"c").GetHashCode());
    CHECK_EQ(String::Compare(n, u""), -1);
    CHECK_EQ(String::Compare(n, n), 0);
    CHECK_EQ(String::FromUtf8("h\xC3\xA9\xF0\x9F\x98\x80").Length(), 4);
    CHECK_EQ(String(u"hé\U0001F600").ToUtf8(), std::string("h\xC3\xA9\xF0\x9F\x98\x80"));
    CHECK_EQ(String::Format(u"{0}-{1}", u'x', String(u"y")), String(u"x-y"));
    // Boxed numbers keep their format specifiers (the game's timers box their arguments: "{0}:{1:d2}").
    CHECK_EQ(String::Format(u"{0}:{1:d2}", box<int32_t>(1), box<int32_t>(6)), String(u"1:06"));
    CHECK_EQ(String::Format(u"{0:N0}", box<int32_t>(16000)), String(u"16,000"));
    CHECK_EQ(String::Format(u"{0:0.00}", box<float>(2.5f)), String(u"2.50"));
    // A lone object[] is the params array itself (Board's game-over stat line passes seven values that way).
    {
        auto args = New<Array<Ref<Object>>>(2);
        (*args)[0] = box<int32_t>(7);
        (*args)[1] = String(u"z");
        CHECK_EQ(String::Format(u"{0:d2}/{1}", args), String(u"07/z"));
    }
    CHECK_THROWS(FormatException, String::Format(u"{1}", 1));
    CHECK_THROWS(FormatException, String::Format(u"{0", 1));
}

// ---- delegates -------------------------------------------------------------------------------------------

namespace {
int32_t staticCalls = 0;
void StaticHandler(int32_t n) { staticCalls += n; }
}  // namespace

TEST(Delegates_CombineRemoveInvoke)
{
    using Action = Delegate<void(int32_t)>;
    auto c = New<Counter>();
    auto add = Action::Bind(c, &Counter::Add);
    auto twice = Action::Bind(c, &Counter::Twice);
    Ref<Action> handlers = Action::Combine(nullptr, add);
    handlers = Action::Combine(handlers, twice);
    handlers = Action::Combine(handlers, add);
    CHECK_EQ(int32_t(handlers->InvocationCount()), 3);
    handlers->Invoke(1);
    CHECK_EQ(c->value, 4);

    // Remove takes out the last matching entry; an equal but separately created delegate matches.
    handlers = Action::Remove(handlers, Action::Bind(c, &Counter::Add));
    CHECK_EQ(int32_t(handlers->InvocationCount()), 2);
    handlers = Action::Remove(handlers, twice);
    handlers = Action::Remove(handlers, add);
    CHECK(handlers == nullptr);

    // Lambdas are only equal to themselves; statics to the same function.
    auto lambda = Action::FromLambda([](int32_t) {});
    auto both = Action::Combine(lambda, Action::FromStatic(&StaticHandler));
    CHECK_EQ(int32_t(Action::Remove(both, Action::FromLambda([](int32_t) {}))->InvocationCount()), 2);
    CHECK_EQ(int32_t(Action::Remove(both, Action::FromStatic(&StaticHandler))->InvocationCount()), 1);
    staticCalls = 0;
    both->Invoke(5);
    CHECK_EQ(staticCalls, 5);

    // A handler that unsubscribes itself doesn't change the current invocation.
    auto c2 = New<Counter>();
    Ref<Action> event;
    Ref<Action> self = Action::FromLambda([&](int32_t) { event = Action::Remove(event, self); });
    event = Action::Combine(self, Action::Bind(c2, &Counter::Add));
    event->Invoke(3);
    CHECK_EQ(c2->value, 3);
    CHECK_EQ(int32_t(event->InvocationCount()), 1);
    self = nullptr;
    event = nullptr;
}

TEST(Delegates_Comparison)
{
    auto list = New<List<String>>(std::initializer_list<String>{u"ccc", u"a", u"bb"});
    list->Sort(Comparison<String>::FromLambda([](const String& a, const String& b) { return a.Length() - b.Length(); }));
    CHECK_EQ(String::Join(u",", list->ToArray()), String(u"a,bb,ccc"));
    auto lengths = Linq::ToList(Linq::Select(list, [](const String& s) { return s.Length(); }));
    CHECK_EQ(Linq::Count(lengths), 3);
    CHECK(Linq::Any(lengths, [](int32_t n) { return n == 2; }));
    CHECK_EQ(Linq::Last(lengths), 3);
}

// ---- threads ---------------------------------------------------------------------------------------------

TEST(Threads_LockGuard)
{
    auto c = New<Counter>();
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t)
        threads.emplace_back([&] {
            for (int i = 0; i < 20000; ++i)
            {
                LockGuard lock(c.get());
                LockGuard nested(c.get());  // C# lock is re-entrant
                c->value++;
            }
        });
    for (auto& t : threads) t.join();
    CHECK_EQ(c->value, 80000);

    auto q = New<ConcurrentQueue<int32_t>>();
    std::vector<std::thread> producers;
    for (int t = 0; t < 4; ++t)
        producers.emplace_back([&, t] {
            for (int i = 0; i < 1000; ++i) q->Enqueue(t * 1000 + i);
        });
    for (auto& t : producers) t.join();
    CHECK_EQ(q->Count(), 4000);
    int64_t sum = 0;
    int32_t v;
    while (q->TryDequeue(v)) sum += v;
    CHECK_EQ(sum, int64_t(3999) * 4000 / 2);
    CHECK(q->IsEmpty());
}

// ---- files -----------------------------------------------------------------------------------------------

TEST(Files_RoundTrip)
{
    String root = TempRoot();
    if (Directory::Exists(root)) Directory::Delete(root, true);
    Directory::CreateDirectory(Path::Combine(root, u"sub"));
    CHECK(Directory::Exists(root));

    String text = Path::Combine(root, u"text.txt");
    File::WriteAllText(text, u"héllo\nwörld \U0001F600");
    CHECK(File::Exists(text));
    CHECK_EQ(File::ReadAllText(text), String(u"héllo\nwörld \U0001F600"));
    CHECK_EQ(File::ReadAllBytes(text)->Length(), 18);  // no BOM

    String bin = Path::Combine(root, u"data.bin");
    {
        auto fs = New<FileStream>(bin, FileMode::Create, FileAccess::Write);
        auto w = New<BinaryWriter>(fs);
        w->Write(int32_t(7));
        w->Write(String(u"name"));
        w->Write(2.5f);
        w->Write7BitEncodedInt(300);
        w->Close();
    }
    {
        auto fs = New<FileStream>(bin, FileMode::Open, FileAccess::Read);
        CHECK_EQ(fs->Length(), int64_t(4 + 5 + 4 + 2));
        auto r = New<BinaryReader>(fs);
        CHECK_EQ(r->ReadInt32(), 7);
        CHECK_EQ(r->ReadString(), String(u"name"));
        CHECK_EQ(r->ReadSingle(), 2.5f);
        CHECK_EQ(r->Read7BitEncodedInt(), 300);
        CHECK_EQ(r->PeekChar(), -1);
        CHECK_THROWS(EndOfStreamException, r->ReadByte());
        r->Close();
    }
    CHECK_THROWS(FileNotFoundException, New<FileStream>(Path::Combine(root, u"missing.bin"), FileMode::Open));

    File::Move(bin, Path::Combine(root, u"sub/moved.bin"));
    CHECK(!File::Exists(bin));
    auto files = Directory::GetFiles(root);
    CHECK_EQ(files->Length(), 1);
    CHECK_EQ(Path::GetFileName((*files)[0]), String(u"text.txt"));
    CHECK_EQ(Directory::GetDirectories(root)->Length(), 1);
    CHECK_EQ(Path::GetExtension(text), String(u".txt"));
    CHECK_EQ(Path::GetFileNameWithoutExtension(text), String(u"text"));

    File::Delete(text);
    CHECK(!File::Exists(text));
    Directory::Delete(root, true);
    CHECK(!Directory::Exists(root));
}

TEST(Streams_Memory)
{
    auto ms = New<MemoryStream>();
    ms->Write(MakeArray<uint8_t>({1, 2, 3, 4, 5}), 1, 3);
    CHECK_EQ(ms->Length(), int64_t(3));
    CHECK_EQ(ms->Seek(-2, SeekOrigin::End), int64_t(1));
    CHECK_EQ(ms->ReadByte(), 3);
    ms->SetPosition(10);
    ms->WriteByte(9);
    CHECK_EQ(ms->Length(), int64_t(11));
    CHECK_EQ(ms->ToArray()->Length(), 11);
    CHECK_EQ(int32_t((*ms->ToArray())[5]), 0);
    ms->SetLength(2);
    CHECK_EQ(ms->Position(), int64_t(2));
    auto buf = New<Array<uint8_t>>(4);
    ms->SetPosition(0);
    CHECK_EQ(ms->Read(buf, 0, 4), 2);
    CHECK_EQ(ms->Read(buf, 0, 4), 0);
    auto ro = New<MemoryStream>(MakeArray<uint8_t>({1, 2}), false);
    CHECK_THROWS(NotSupportedException, ro->WriteByte(1));
}

// ---- time ------------------------------------------------------------------------------------------------

TEST(Time_ClockOverride)
{
    DateTime fixed(2030, 1, 2, 3, 4, 5);
    DateTime::SetClockOverride([&] { return fixed.Ticks(); });
    CHECK_EQ(DateTime::UtcNow().Ticks(), fixed.Ticks());
    CHECK_EQ(DateTime::Now().Ticks(), fixed.Ticks());
    CHECK_EQ(DateTime::Today().Ticks(), DateTime(2030, 1, 2).Ticks());
    fixed = fixed.AddSeconds(1.5);
    CHECK_EQ(DateTime::UtcNow().Millisecond(), 500);
    DateTime::SetClockOverride(nullptr);
    int64_t now = DateTime::UtcNow().Ticks();
    CHECK(now > DateTime(2024, 1, 1).Ticks() && now < DateTime(2100, 1, 1).Ticks());
    CHECK_THROWS(ArgumentOutOfRangeException, DateTime(2023, 2, 29));
    CHECK_THROWS(ArgumentOutOfRangeException, DateTime::DaysInMonth(2023, 13));
}

TEST(Time_RandomUnseeded)
{
    auto a = New<Random>();
    for (int i = 0; i < 1000; ++i)
    {
        int32_t v = a->Next(3, 9);
        CHECK(v >= 3 && v < 9);
        double d = a->NextDouble();
        CHECK(d >= 0.0 && d < 1.0);
    }
    CHECK_EQ(a->Next(5, 5), 5);
    CHECK_THROWS(ArgumentOutOfRangeException, a->Next(-1));
    CHECK_THROWS(ArgumentOutOfRangeException, a->Next(5, 4));
}
