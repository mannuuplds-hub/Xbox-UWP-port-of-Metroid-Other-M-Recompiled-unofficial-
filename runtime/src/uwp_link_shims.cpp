// UWP (Xbox Dev Mode): symbols that the UWP libraries reference but do not provide.
// Empty on every other platform.
#ifdef OTHERM_UWP
#include <string>

// The abseil inside webgpu_dawn.lib asks for the Windows time zone name but its UWP build does not
// define this function. An empty name makes abseil use its fallback (UTC).
namespace absl::time_internal::cctz {
std::string GetWindowsLocalTimeZone() { return {}; }
}  // namespace absl::time_internal::cctz
#endif
