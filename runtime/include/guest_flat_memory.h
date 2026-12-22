#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace GuestFlat {

inline constexpr uint64_t kGuestSpaceSize = 0x1'0000'0000ull;
inline constexpr size_t kGuestPageSize = 0x1000;
#if defined(__x86_64__) || defined(_M_X64) || defined(_M_AMD64)
inline constexpr uintptr_t kFixedFlatGuestBase = 0x0000'1000'0000'0000ull;
#elif defined(__aarch64__) && defined(__APPLE__)
inline constexpr uintptr_t kFixedFlatGuestBase = 0x0000'0080'0000'0000ull;
#elif defined(__aarch64__) || defined(_M_ARM64)
inline constexpr uintptr_t kFixedFlatGuestBase = 0x0000'0010'0000'0000ull;
#else
#error "guest_flat_memory.h has no fixed flat guest base chosen for this architecture"
#endif

#define OTHERM_FLAT_GUEST_BASE (reinterpret_cast<uint8_t*>(GuestFlat::kFixedFlatGuestBase))

enum class Backing {
    Owned,
    Mem1,
    Mem2,
};

struct RegionRequest {
    uint32_t base = 0;
    uint64_t size = 0;
    Backing backing = Backing::Owned;
};

struct FaultCounters {
    uint32_t mmio = 0;
    uint32_t efb = 0;
    uint32_t xguard = 0;
    uint32_t unmapped = 0;
    uint32_t unmappedRegions = 0;
};

bool IsActive();

#if defined(_WIN32) || defined(__x86_64__)
#define OTHERM_GUEST_FLAT_FIXED_PAGE_SIZE 1
#endif

#if defined(OTHERM_GUEST_FLAT_FIXED_PAGE_SIZE)
inline constexpr bool RequiresCheckedAccess() noexcept { return false; }
#else
extern bool g_requiresCheckedAccess;
inline bool RequiresCheckedAccess() noexcept { return g_requiresCheckedAccess; }
#endif

#if defined(OTHERM_UWP)
// UWP uses CreateFileMappingFromApp / MapViewOfFileFromApp / VirtualProtectFromApp.
inline constexpr bool UsesAppSectionViews() noexcept { return true; }
#else
inline constexpr bool UsesAppSectionViews() noexcept { return false; }
#endif

void Initialize(const std::vector<RegionRequest>& regions);
uint8_t* HostPointer(uint32_t guestAddress);
uint8_t* BackMmioRange(uint32_t guestStart, size_t size);
void ProtectDeferredRange(uint32_t address, size_t length);
void UnprotectDeferredRange(uint32_t address, size_t length);
void RegisterExecutableRange(uint32_t start, uint32_t end);
FaultCounters Counters();
void LogFaultSummary() noexcept;
bool HandleAccessViolation(void* faultAddress, bool isWrite) noexcept;

} // namespace GuestFlat
