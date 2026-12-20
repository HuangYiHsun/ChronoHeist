#pragma once

#include "LevelID.h"

#include <set>
#include <optional>
#include <filesystem>
#include <utility>

struct SaveData {
        std::set<LevelID> unlocked;
        std::set<LevelID> completed;

        std::optional<LevelID> lastPlayed;
        std::optional<LevelID> pendingMission;
        std::optional<LevelID> nextTraining;
};

class SaveManager {
    public:
        explicit SaveManager(std::filesystem::path path = "save/progress.dat") : path_(std::move(path)){}

        SaveData load() const;
        bool hasValidSave() const;

        static std::filesystem::path resolveRuntimePath(const std::filesystem::path &executableDir,
                                                        const std::filesystem::path &launchDir, bool developer);

        bool save(const SaveData &data) const;

    private:
        std::filesystem::path path_;
};
