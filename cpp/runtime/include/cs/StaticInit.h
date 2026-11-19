// C# static constructors run on first use of their type. Every translated type with static initialisation gets
//     static inline std::atomic<int> cctorState_;   // 0 = not run, 1 = running, 2 = done
//     static void EnsureCctor_() { if (cctorState_.load(std::memory_order_acquire) != 2) ::cs::RunCctor(cctorState_, &cctor_); }
// and every access to its static fields goes through EnsureCctor_(). As in .NET, another thread waits for a running
// initialiser to finish, while re-entry on the initialising thread sees the type as it is (partially initialised).
#pragma once
#include <atomic>

namespace cs {

void RunCctor(std::atomic<int>& state, void (*cctor)());

}  // namespace cs
