#include "LevelManager.h"
#include "Levels/LevelCatalog.h"
#include "Levels/CampaignProgress.h"

#include <stdexcept>
#include <algorithm>
#include <utility>

// Constructor

LevelManager::LevelManager(bool developer, std::filesystem::path savePath)
    : developer(developer), saves(std::move(savePath)){
    registerLevels();

    if (catalog.levels.empty()){
        throw std::runtime_error("No levels registered.");
    }

    if (!developer){
        progress = saves.load();
    }

    reconcile();
    resume();
}

// Level Information

const LevelData &LevelManager::current() const{
    return catalog.levels.at(currentIndex);
}

const LevelData &LevelManager::getLevel(std::size_t index) const{
    return catalog.levels.at(index);
}

std::size_t LevelManager::getCurrentIndex() const{
    return currentIndex;
}

std::size_t LevelManager::getLevelCount() const{
    return catalog.levels.size();
}

LevelID LevelManager::key(std::size_t index) const{
    const auto &level = catalog.levels.at(index);

    return {level.chapter, level.id};
}

// Chapter Management

std::vector<std::size_t> LevelManager::levelsInChapter(int chapter) const{
    std::vector<std::size_t> result;

    for (std::size_t i = 0; i < catalog.levels.size(); ++i){
        if (catalog.levels[i].chapter == chapter){
            result.push_back(i);
        }
    }

    return result;
}

// Level Selection

bool LevelManager::isUnlocked(std::size_t index) const{
    return index < catalog.levels.size() && (developer || progress.unlocked.count(key(index)) != 0);
}

bool LevelManager::isCompleted(std::size_t index) const{
    return index < catalog.levels.size() && progress.completed.count(key(index)) != 0;
}

bool LevelManager::selectLevel(std::size_t index){
    if (!isUnlocked(index)){
        return false;
    }

    currentIndex = index;

    return true;
}

bool LevelManager::selectLevel(LevelID id){
    for (std::size_t i = 0; i < catalog.levels.size(); ++i){
        if (key(i).chapter == id.chapter && key(i).stage == id.stage){
            return selectLevel(i);
        }
    }

    return false;
}

// Level Progression

std::optional<std::size_t> LevelManager::nextIndex() const{
    // Retain legacy authored-level traversal for developer simulation tests.
    if (developer){
        for (std::size_t i = currentIndex + 1; i < catalog.levels.size(); ++i)
            if (!catalog.levels[i].placeholder && catalog.levels[i].chapter == current().chapter)
                return i;
        return {};
    }
    const auto target = chrono::CampaignProgress::route(catalog, progress.completed);
    if (!target)
        return {};
    for (std::size_t i = 0; i < catalog.levels.size(); ++i)
        if (!(key(i) < *target) && !(*target < key(i)) && i != currentIndex)
            return i;
    return {};
}

bool LevelManager::hasNextLevel() const{
    return nextIndex().has_value();
}

bool LevelManager::nextLevel(){
    const auto next = nextIndex();
    return next && selectLevel(*next);
}

void LevelManager::reconcile(){
    if (!developer)
        progress = chrono::CampaignProgress::restore(catalog, progress);
}

void LevelManager::completeCurrentLevel(){
    if (!isUnlocked(currentIndex))
        return;
    auto old = progress;
    progress.completed.insert(key(currentIndex));
    progress.lastPlayed = key(currentIndex);
    if (!persist())
        progress = std::move(old);
}

// Save Management

bool LevelManager::persist(){
    if (developer)
        return true;
    chrono::CampaignProgress::refresh(catalog, progress);
    saveError = !saves.save(progress);
    return !saveError;
}

void LevelManager::switchProfile(std::filesystem::path path){
    saves = SaveManager(std::move(path));
    progress = developer ? SaveData{} : saves.load();
    currentIndex = 0;
    saveError = false;
    reconcile();
    resume();
}

void LevelManager::markPlayed(){
    auto old = progress;
    progress.lastPlayed = key(currentIndex);
    if (!persist())
        progress = std::move(old);
}

void LevelManager::resume(){
    if (!developer && selectLevel(chrono::CampaignProgress::resume(catalog, progress)))
        return;
    currentIndex = 0;
}

bool LevelManager::newGame(){
    SaveData old = progress;

    const auto oldIndex = currentIndex;

    progress = {};
    currentIndex = 0;

    reconcile();

    saveError = !developer && !saves.save(progress);
    if (saveError){
        progress = std::move(old);
        currentIndex = oldIndex;

        return false;
    }

    return true;
}

// Level Registration

void LevelManager::registerLevels(){
    catalog = LevelCatalog::create(developer);
}
