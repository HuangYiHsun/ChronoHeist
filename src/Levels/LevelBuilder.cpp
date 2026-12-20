#include "Levels/LevelBuilder.h"
#include "Levels/LevelValidator.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

LevelBuilder::LevelBuilder(LevelData level) : level_(std::move(level)){}

LevelBuilder::LevelBuilder(int chapter, int id, std::string name){
    level_.chapter = chapter;
    level_.id = id;
    level_.name = std::move(name);
}

LevelBuilder &LevelBuilder::setDimensions(int columns, int rows, int tileSize){
    if (columns < 1 || rows < 1 || tileSize < 1)
        throw std::invalid_argument("Invalid map dimensions");
    for (const auto &wall : level_.walls){
        if (wall.x < 0 || wall.y < 0 || wall.x >= columns || wall.y >= rows)
            throw std::invalid_argument("Existing wall outside new dimensions");
    }
    level_.columns = columns;
    level_.rows = rows;
    level_.tileSize = tileSize;
    return *this;
}

LevelBuilder &LevelBuilder::setSpawn(chrono::Vec2f position){
    level_.spawnPosition = position;
    return *this;
}

LevelBuilder &LevelBuilder::setExit(chrono::Vec2i tile){
    requireTile(tile);
    level_.exitZone = tile;
    return *this;
}

LevelBuilder &LevelBuilder::setTemporalRules(LevelTemporalRules rules){
    level_.temporalRules = rules;
    return *this;
}

LevelBuilder &LevelBuilder::setHints(bool basic, std::string message){
    level_.showBasicHints = basic;
    level_.mechanicHint = std::move(message);
    return *this;
}

LevelBuilder &LevelBuilder::setInspectionPolicy(InspectionPolicy policy){
    if (!validInspectionPolicy(policy))
        throw std::invalid_argument("Invalid inspection policy");
    level_.inspectionPolicy = policy;
    return *this;
}

LevelBuilder &LevelBuilder::setEnvironment(LevelEnvironmentData environment){
    level_.environment = std::move(environment);
    return *this;
}

LevelBuilder &LevelBuilder::setTransition(LevelTransitionData transition){
    level_.transition = std::move(transition);
    return *this;
}

LevelBuilder &LevelBuilder::setRuntime(LevelRuntimeData runtime){
    level_.runtime = std::move(runtime);
    return *this;
}

void LevelBuilder::requireTile(chrono::Vec2i tile) const{
    if (tile.x < 0 || tile.y < 0 || tile.x >= level_.columns || tile.y >= level_.rows)
        throw std::out_of_range("Tile outside map");
}

LevelBuilder &LevelBuilder::addWall(chrono::Vec2i tile){
    requireTile(tile);
    if (std::find(level_.walls.begin(), level_.walls.end(), tile) == level_.walls.end())
        level_.walls.push_back(tile);
    return *this;
}

LevelBuilder &LevelBuilder::addBoundaryWalls(){
    if (level_.columns < 1 || level_.rows < 1)
        throw std::invalid_argument("Invalid map dimensions");
    for (int x = 0; x < level_.columns; ++x){
        addWall({x, 0});
        addWall({x, level_.rows - 1});
    }
    for (int y = 1; y < level_.rows - 1; ++y){
        addWall({0, y});
        addWall({level_.columns - 1, y});
    }
    return *this;
}

LevelBuilder &LevelBuilder::addHorizontalWall(int y, int firstX, int lastX){
    return addWallRect({firstX, y}, {lastX, y});
}

LevelBuilder &LevelBuilder::addVerticalWall(int x, int firstY, int lastY){
    return addWallRect({x, firstY}, {x, lastY});
}

LevelBuilder &LevelBuilder::addWallRect(chrono::Vec2i first, chrono::Vec2i last){
    requireTile(first);
    requireTile(last);
    if (first.x > last.x || first.y > last.y)
        throw std::invalid_argument("Reversed wall range");
    for (int y = first.y; y <= last.y; ++y)
        for (int x = first.x; x <= last.x; ++x)
            addWall({x, y});
    return *this;
}

LevelBuilder &LevelBuilder::addPressurePlate(PressurePlateData plate){
    requireTile(plate.tile);
    level_.plates.push_back(std::move(plate));
    return *this;
}

LevelBuilder &LevelBuilder::addSwitch(SwitchData object){
    requireTile(object.tile);
    level_.switches.push_back(std::move(object));
    return *this;
}

LevelBuilder &LevelBuilder::addTimedSwitch(TimedSwitchData object){
    requireTile(object.tile);
    level_.timedSwitches.push_back(std::move(object));
    return *this;
}

LevelBuilder &LevelBuilder::addSignalModule(SignalModuleData object){
    level_.signalModules.push_back(std::move(object));
    return *this;
}

LevelBuilder &LevelBuilder::addSequenceLock(SequenceLockData object){
    requireTile(object.tile);
    if (!isValidSequenceLockData(object))
        throw std::invalid_argument("Invalid sequence configuration");
    level_.sequenceLocks.push_back(std::move(object));
    return *this;
}

LevelBuilder &LevelBuilder::addMovableCrate(MovableCrateData object){
    requireTile(object.tile);
    level_.movableCrates.push_back(std::move(object));
    return *this;
}

LevelBuilder &LevelBuilder::addMovingBarrier(MovingBarrierData object){
    requireTile(object.start);
    requireTile(object.end);
    level_.movingBarriers.push_back(std::move(object));
    return *this;
}

LevelBuilder &LevelBuilder::addPassageGate(PassageGateData object){
    for (const auto &tile : object.tiles)
        requireTile(tile);
    level_.passageGates.push_back(std::move(object));
    return *this;
}

LevelBuilder &LevelBuilder::addDoor(DoorData door){
    if (door.tiles.empty())
        throw std::invalid_argument("Door has no tiles");
    for (const auto &tile : door.tiles)
        requireTile(tile);
    level_.doorObjects.push_back(std::move(door));
    return *this;
}

LevelBuilder &LevelBuilder::addLaserBarrier(LaserBarrierData laser){
    if (!isValidLaserBarrierData(laser))
        throw std::invalid_argument("Invalid laser configuration");
    for (const auto &tile : laser.tiles)
        requireTile(tile);
    level_.laserBarriers.push_back(std::move(laser));
    return *this;
}

LevelData LevelBuilder::build() const{
    // A snapshot may be used while constructing a level.
    return level_;
}

LevelData LevelBuilder::buildValidated() const{
    LevelValidator::validate(level_);
    return level_;
}
