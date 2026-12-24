// UWP (Xbox Dev Mode): RetroAchievements is removed. This file stands in for achievements.cpp, ra_phone.cpp and
// ra_web_login.cpp so that the rest of the program links unchanged. Empty on every other platform.
#ifdef OTHERM_UWP
#include "achievements.h"

namespace Achievements {

void Frame() {}
void Idle() {}
void StateSaving(const std::filesystem::path&) {}
void StateSaved(const std::filesystem::path&) {}
void StateLoaded(const std::filesystem::path&) {}

Status Current() { return {}; }
bool Enabled() { return false; }
void SetEnabled(bool) {}
void Login(const std::string&, const std::string&) {}
void Logout() {}
bool DolphinLoginAvailable() { return false; }
bool ImportDolphinLogin(std::string& message) {
    message = "RetroAchievements is not available on Xbox.";
    return false;
}

bool WebLoginStart(std::string&, std::string& error) {
    error = "RetroAchievements is not available on Xbox.";
    return false;
}
void WebLoginStop() {}
bool WebLoginRunning() { return false; }
void WebLoginPoll() {}
void WebLoginResult(bool, const std::string&) {}

void PhoneLoginStart() {}
void PhoneLoginStop() {}
PhoneLogin PhoneLoginStatus() { return {}; }
bool PhoneLoginDark(const PhoneLogin&, int, int) { return false; }
void PhoneLoginPoll() {}
void PhoneLoginResult(bool, const std::string&) {}

std::vector<Achievement> List() { return {}; }
std::vector<Popup>& Popups() {
    static std::vector<Popup> none;
    return none;
}
uint64_t Image(const std::string&) { return 0; }

}  // namespace Achievements
#endif
