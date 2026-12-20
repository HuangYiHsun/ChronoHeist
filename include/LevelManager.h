#pragma once

#include "Levels/LevelCatalog.h"
#include "SaveManager.h"

#include <cstddef>
#include <vector>
#include <string>

class LevelManager {
    public:
        explicit LevelManager(bool developer = false, std::filesystem::path savePath = "save/progress.dat");

        bool hasSaveError() const{
            return saveError;
        }

        const LevelData &current() const;

        const LevelData *finaleVariant(chrono::Ending ending) const{
            return LevelCatalog::finale(catalog, ending);
        }

        const LevelData &getLevel(std::size_t index) const;

        std::size_t getCurrentIndex() const;
        std::size_t getLevelCount() const;

        const std::vector<ChapterData> &getChapters() const{
            return catalog.chapters;
        }

        std::vector<std::size_t> levelsInChapter(int chapter) const;

        LevelID key(std::size_t index) const;

        std::optional<std::size_t> nextIndex() const;
        bool hasNextLevel() const;
        bool nextLevel();

        bool selectLevel(std::size_t index);
        bool selectLevel(LevelID id);

        void completeCurrentLevel();

        bool isUnlocked(std::size_t index) const;
        bool isCompleted(std::size_t index) const;

        bool isDeveloper() const{
            return developer;
        }

        void switchProfile(std::filesystem::path path);
        void markPlayed();
        void resume();

        bool hasLastPlayed() const{
            return progress.lastPlayed.has_value();
        }

        bool newGame();

    private:
        LevelCatalogData catalog;

        std::size_t currentIndex = 0;

        bool developer;
        bool saveError = false;

        SaveManager saves;
        SaveData progress;

        void registerLevels();
        void reconcile();
        bool persist();
};
