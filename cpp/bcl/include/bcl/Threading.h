// System.Threading: Thread over std::thread, ManualResetEvent over a condition variable.
#pragma once
#include "cs/Lang.h"
#include "bcl/System.h"

#include <condition_variable>
#include <mutex>
#include <thread>

namespace System::Runtime::ConstrainedExecution {

class CriticalFinalizerObject : public virtual ::cs::Object
{
public:
    CriticalFinalizerObject() {}
};

}  // namespace System::Runtime::ConstrainedExecution

namespace System::Threading {

class WaitHandle : public ::System::MarshalByRefObject, public virtual ::cs::IDisposable
{
public:
    WaitHandle() {}
    void Dispose() override {}
    // Waits up to `millisecondsTimeout` (-1: forever); true when signalled.
    virtual bool WaitOne(int32_t millisecondsTimeout) = 0;
};

class EventWaitHandle : public ::System::Threading::WaitHandle
{
public:
    EventWaitHandle() {}
    explicit EventWaitHandle(bool initialState) : signalled_(initialState) {}
    void Dispose() override {}
    bool Set();
    bool Reset();
    bool WaitOne(int32_t millisecondsTimeout) override;

private:
    std::mutex mutex_;
    std::condition_variable cv_;
    bool signalled_ = false;
};

class ManualResetEvent : public ::System::Threading::EventWaitHandle
{
public:
    ManualResetEvent() {}
    explicit ManualResetEvent(bool initialState) : EventWaitHandle(initialState) {}
    void Dispose() override {}
};

class Thread : public ::System::Runtime::ConstrainedExecution::CriticalFinalizerObject
{
public:
    Thread() {}
    explicit Thread(const ::cs::Ref<::cs::Delegate<void()>>& start) : start_(start) {}
    ~Thread() override;

    ::cs::String Name() { return name_; }
    void SetName(const ::cs::String& v) { name_ = v; }
    void Start();
    static void Sleep(int32_t milliseconds);

private:
    ::cs::Ref<::cs::Delegate<void()>> start_;
    ::cs::String name_;
    std::thread thread_;
};

}  // namespace System::Threading
