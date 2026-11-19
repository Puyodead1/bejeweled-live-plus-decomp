#include "stubs/stubs.h"

#include <chrono>
#include <cstdio>

namespace System::Threading {

bool EventWaitHandle::Set()
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        signalled_ = true;
    }
    cv_.notify_all();
    return true;
}

bool EventWaitHandle::Reset()
{
    std::lock_guard<std::mutex> lock(mutex_);
    signalled_ = false;
    return true;
}

bool EventWaitHandle::WaitOne(int32_t millisecondsTimeout)
{
    std::unique_lock<std::mutex> lock(mutex_);
    if (millisecondsTimeout < 0)
    {
        cv_.wait(lock, [this] { return signalled_; });
        return true;
    }
    return cv_.wait_for(lock, std::chrono::milliseconds(millisecondsTimeout), [this] { return signalled_; });
}

Thread::~Thread()
{
    if (thread_.joinable()) thread_.detach();
}

void Thread::Start()
{
    if (thread_.joinable()) ::cs::ThrowInvalidOperation("thread already started");
    if (!start_) ::cs::ThrowArgumentNull("start");
    // The thread keeps the delegate (and through it the target object) alive until it finishes.
    ::cs::Ref<::cs::Delegate<void()>> start = start_;
    thread_ = std::thread([start] {
        try
        {
            start->Invoke();
        }
        catch (const ::cs::Ref<::cs::Exception>& e)
        {
            std::fprintf(stderr, "unhandled exception in thread: %s\n", e->Message().ToUtf8().c_str());
        }
    });
}

void Thread::Sleep(int32_t milliseconds)
{
    if (milliseconds > 0) std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
    else std::this_thread::yield();
}

}  // namespace System::Threading
