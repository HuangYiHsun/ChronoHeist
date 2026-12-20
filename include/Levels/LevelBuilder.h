#pragma once

#include "LevelData.h"

class LevelBuilder {
    public:
        explicit LevelBuilder(LevelData level);
        LevelBuilder(int chapter, int id, std::string name);

        LevelBuilder &setDimensions(int columns, int rows, int tileSize);
        // Spawn coordinates are world pixels; exit and walls use tiles.
        LevelBuilder &setSpawn(chrono::Vec2f position);
        LevelBuilder &setExit(chrono::Vec2i tile);
        LevelBuilder &setTemporalRules(LevelTemporalRules rules);
        LevelBuilder &setHints(bool basic, std::string message);
        LevelBuilder &setRuntime(LevelRuntimeData runtime);
        LevelBuilder &setEnvironment(LevelEnvironmentData environment);
        LevelBuilder &setTransition(LevelTransitionData transition);
        LevelBuilder &setInspectionPolicy(InspectionPolicy policy);
        LevelBuilder &addWall(chrono::Vec2i tile);
        LevelBuilder &addBoundaryWalls();
        // Endpoints are inclusive. Rectangles are filled.
        LevelBuilder &addHorizontalWall(int y, int firstX, int lastX);
        LevelBuilder &addVerticalWall(int x, int firstY, int lastY);
        LevelBuilder &addWallRect(chrono::Vec2i first, chrono::Vec2i last);
        LevelBuilder &addPressurePlate(PressurePlateData plate);
        LevelBuilder &addSwitch(SwitchData object);
        LevelBuilder &addTimedSwitch(TimedSwitchData object);
        LevelBuilder &addSignalModule(SignalModuleData object);
        LevelBuilder &addSequenceLock(SequenceLockData object);
        LevelBuilder &addMovableCrate(MovableCrateData object);
        LevelBuilder &addMovingBarrier(MovingBarrierData object);
        LevelBuilder &addPassageGate(PassageGateData object);
        LevelBuilder &addDoor(DoorData door);
        LevelBuilder &addLaserBarrier(LaserBarrierData laser);

        LevelData build() const;
        LevelData buildValidated() const;

    private:
        LevelData level_;
        void requireTile(chrono::Vec2i tile) const;
};
