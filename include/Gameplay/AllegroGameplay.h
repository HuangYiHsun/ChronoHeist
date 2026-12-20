#pragma once
#include <filesystem>
#include "Levels/InspectionPolicy.h"

namespace chrono {
    class AllegroPlatform;
    class AllegroAssetManager;
    int runAllegroGameplay(AllegroPlatform &platform, AllegroAssetManager &assets, int tutorial,
                           bool developerLab = false, bool direct = false, bool vsync = false,
                           const std::filesystem::path &assetRoot = "assets", bool accountTest = false,
                           std::optional<InspectionPolicy> preview = {}, int launchChapter = 0,
                           int previewOperation = -1);
}
