#pragma once

#include "Core/Types.h"

#include "Mechanisms/MechanismData.h"
#include "Levels/LevelTemporalRules.h"
#include "Levels/InspectionPolicy.h"
#include "Levels/LevelRuntime.h"
#include "Levels/LevelEnvironment.h"
#include "Levels/LevelTransition.h"

#include <string>
#include <vector>

// Level Configuration

struct LevelData {
        // Level Identity

        int chapter = 0;

        int id = 1;

        std::string name;
        bool placeholder = false;

        // Map Configuration

        int columns = 32;

        int rows = 18;

        int tileSize = 40;

        std::vector<chrono::Vec2i> walls;

        chrono::Vec2i exitZone{27, 8};
        chrono::Vec2f spawnPosition{200.0f, 324.0f};

        // Mechanism Configuration

        std::vector<PressurePlateData> plates;

        std::vector<SwitchData> switches;

        std::vector<DoorData> doorObjects;

        // Tutorial Configuration

        bool showBasicHints = false;

        std::string mechanicHint;
        // Visible practice instructions, never additional victory predicates.
        std::vector<std::string> trainingBrief;

        LevelTemporalRules temporalRules;

        std::vector<TimedSwitchData> timedSwitches;
        std::vector<LaserBarrierData> laserBarriers;
        std::vector<SequenceLockData> sequenceLocks;
        std::vector<MovableCrateData> movableCrates;
        std::vector<MovingBarrierData> movingBarriers;
        std::vector<PassageGateData> passageGates;
        std::vector<SignalModuleData> signalModules;

        // Unset: keep legacy tutorials/labs Full; story levels default Partial.
        LevelRuntimeData runtime;
        LevelEnvironmentData environment;
        LevelTransitionData transition;
        std::optional<InspectionPolicy> inspectionPolicy;

        InspectionPolicy effectiveInspectionPolicy() const{
            return resolveInspectionPolicy(chapter, inspectionPolicy);
        }
};
