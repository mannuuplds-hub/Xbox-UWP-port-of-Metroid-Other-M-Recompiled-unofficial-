#pragma once

#include <filesystem>

#include "platform/host_platform.h"

// Where the player's big, own files live. On every platform but UWP this is the application data folder, exactly
// as before. On UWP (Xbox Dev Mode) they sit in the "Other M" folder on external storage:
//
//   Other M/
//     Disc/DATA/            the extracted disc
//     mods/                 mods
//     textures/             custom texture packs
//     movies/               HD movies (cutscenes)
//
// Saves, settings and logs stay in the app's LocalState (RuntimePlatform::ApplicationDataDirectory).
namespace GamePaths {

inline std::filesystem::path Root(const std::filesystem::path& applicationData) {
#if defined(OTHERM_UWP)
    if (const auto external = RuntimePlatform::ExternalGameRoot()) return *external;
#endif
    return applicationData;
}

inline std::filesystem::path Mods(const std::filesystem::path& applicationData) {
    return Root(applicationData) / "mods";
}

inline std::filesystem::path Movies(const std::filesystem::path& applicationData) {
    return Root(applicationData) / "movies";
}

inline std::filesystem::path TextureReplacements(const std::filesystem::path& applicationData) {
#if defined(OTHERM_UWP)
    if (const auto external = RuntimePlatform::ExternalGameRoot()) return *external / "textures";
#endif
    return applicationData / "texture_replacements";
}

}  // namespace GamePaths
