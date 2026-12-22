#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>

#if defined(_WIN32) && !defined(OTHERM_UWP)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include "ppc_runtime.h"

struct CpuContext;

namespace Fiber {

enum class ThreadState : uint32_t {
    READY = 1,
    RUNNING = 2,
    WAITING = 4,
    MORIBUND = 8,
};

struct GuestFiber {
    void* fiber = nullptr;
    uint32_t entryPoint = 0;
    uint32_t entryArg = 0;
    CpuContext cpuContext{};
    ThreadState state = ThreadState::READY;
    bool isSchedulerFiber = false;
    bool terminated = false;
    bool started = false;
};

struct FiberRecord {
    uint32_t thread = 0, entryPoint = 0, entryArg = 0;
    CpuContext cpuContext{};
    ThreadState state = ThreadState::READY;
    bool isSchedulerFiber = false, terminated = false, started = false;
};

class GuestFiberManager {
public:
    static void Initialize();
    static void Shutdown();
    static bool IsInitialized();
    static bool CreateGuestFiber(uint32_t guestThreadAddr, uint32_t entryPoint,
                                 uint32_t entryArg, uint32_t stackBase);
    static void ResumeGuestThread(uint32_t guestThreadAddr);
    static void SuspendGuestThread(uint32_t guestThreadAddr);
    static void ExitGuestThread(uint32_t guestThreadAddr, ThreadState finalState);
    static void SwitchToThread(uint32_t guestThreadAddr, CpuContext* cpu);
    static uint32_t GetCurrentGuestThread();
    static GuestFiber* GetFiber(uint32_t guestThreadAddr);
    static void ProcessTimerEvents(CpuContext* cpu);
    static bool RegisterMainThreadAsFiber(uint32_t guestThreadAddr, CpuContext* cpu);
    static bool HasFiber(uint32_t guestThreadAddr);
    static void DumpGuestThreads(std::ostream& os);
    static bool IsTerminated(uint32_t guestThreadAddr);
    static bool OwnsRunningSchedulerFiber(uint32_t guestThreadAddr);
    static void SetCurrentGuestThread(uint32_t guestThreadAddr);
    static void CompleteSwitchIn(uint32_t guestThreadAddr, CpuContext* cpu);
    static void* SchedulerFiber() { return s_schedulerFiber; }
    static bool RebuildForRestore(const std::vector<FiberRecord>& table, void* boot, void (*bootRoot)(void*),
                                 uint32_t runningThread, void** newBoot, void** newRunning);
    static void ExportTable(std::vector<FiberRecord>& table, uint32_t& currentThread);
    static bool ForEachFiber(void (*visit)(uint32_t guestThreadAddr, const GuestFiber& fiber, bool current, void* user),
                             void* user);

private:
#if defined(_WIN32) && !defined(OTHERM_UWP)
    static void __stdcall FiberProc(void* param);
#else
    static void FiberProc(void* param);
#endif
    static void ResumeProc(void* param);
    static void FinishGuestThread(uint32_t guestThreadAddr);
    static void SwitchToScheduler();

    static std::mutex s_mutex;
    static std::unordered_map<uint32_t, GuestFiber> s_fibers;
    static std::vector<void*> s_fibersPendingDelete;
    static void* s_schedulerFiber;
    static bool s_schedulerFiberRebuilt;
    static uint32_t s_currentGuestThread;
    static bool s_initialized;
    static thread_local CpuContext* s_cpuContext;

    static void PurgePendingFibers();
};

extern std::atomic<uint32_t> g_viRetracePendingCount;

} // namespace Fiber
