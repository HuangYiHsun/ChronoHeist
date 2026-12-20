#include "Levels/LevelDefinitions.h"

namespace LevelDefinitions {
    // Level 1 - The First Paradox

    LevelData createLevelOne(){
        LevelData level;

        level.chapter = 0;
        level.id = 1;
        level.environment = {EnvironmentTheme::Cold, 8201u, 0, {}};
        level.name = "THE FIRST PARADOX";
        level.transition = {"training01_entry", "training01_complete"};

        level.columns = 32;
        level.rows = 18;
        level.tileSize = 40;

        // Pressure Plate

        level.plates = {{"plate_A", {9, 8}, PlateActorFilter::AnyActor}};

        // Door: Plate A

        level.doorObjects = {{"door_A",

                              {{16, 8}},

                              {LogicType::Direct,

                               {{"plate_A", false}}},

                              DoorStyle::PressurePlate}};

        // Exit and Tutorial

        level.exitZone = {27, 8};

        level.showBasicHints = true;

        // Outer Walls

        for (int x = 0; x < level.columns; ++x){
            level.walls.push_back({x, 0});

            level.walls.push_back({x, level.rows - 1});
        }

        for (int y = 1; y < level.rows - 1; ++y){
            level.walls.push_back({0, y});

            level.walls.push_back({level.columns - 1, y});
        }

        // Central Wall

        for (int y = 1; y < level.rows - 1; ++y){
            if (y == 8){
                continue;
            }

            level.walls.push_back({16, y});
        }

        return level;
    }

    // Level 2 - Echoes in Sync

    LevelData createLevelTwo(){
        LevelData level;

        level.chapter = 0;
        level.id = 2;
        level.environment = {EnvironmentTheme::Cold, 8202u, 0, {}};
        level.name = "ECHOES IN SYNC";
        level.transition = {"training02_entry", "training02_complete"};

        level.columns = 32;
        level.rows = 18;
        level.tileSize = 40;

        // Independent Pressure Plates

        level.plates = {
            {"plate_A", {9, 5}, PlateActorFilter::AnyActor},

            {"plate_B", {9, 11}, PlateActorFilter::AnyActor}};

        // Two-Tile Door: Plate A AND Plate B

        level.doorObjects = {{"door_A",

                              {{16, 8}, {16, 9}},

                              {LogicType::And,

                               {{"plate_A", false}, {"plate_B", false}}},

                              DoorStyle::PressurePlate}};

        // Exit and Tutorial

        level.exitZone = {27, 8};

        level.showBasicHints = false;

        level.mechanicHint = "ACTIVATE BOTH PLATES AT THE SAME TIME";

        // Outer Walls

        for (int x = 0; x < level.columns; ++x){
            level.walls.push_back({x, 0});

            level.walls.push_back({x, level.rows - 1});
        }

        for (int y = 1; y < level.rows - 1; ++y){
            level.walls.push_back({0, y});

            level.walls.push_back({level.columns - 1, y});
        }

        // Central Security Barrier

        for (int y = 1; y < level.rows - 1; ++y){
            if (y == 8 || y == 9){
                continue;
            }

            level.walls.push_back({16, y});
        }

        return level;
    }

    // Level 3 - Security Breach

    LevelData createLevelThree(){
        LevelData level;

        level.chapter = 0;
        level.id = 3;
        level.environment = {EnvironmentTheme::Cold, 8203u, 0, {}};
        level.name = "SECURITY BREACH";
        level.transition = {"training03_entry", "training03_complete"};

        level.columns = 32;
        level.rows = 18;
        level.tileSize = 40;

        // Interactive Switch

        level.switches = {{"switch_A",

                           {9, 8},

                           false,

                           18.0f}};

        // Door: Switch A

        level.doorObjects = {{"door_A",

                              {{16, 8}},

                              {LogicType::Direct,

                               {{"switch_A", false}}},

                              DoorStyle::Switch}};

        // Exit and Tutorial

        level.exitZone = {27, 8};

        level.showBasicHints = false;

        level.mechanicHint = "APPROACH THE CONSOLE AND PRESS E TO OPEN THE GATE";

        // Outer Walls

        for (int x = 0; x < level.columns; ++x){
            level.walls.push_back({x, 0});

            level.walls.push_back({x, level.rows - 1});
        }

        for (int y = 1; y < level.rows - 1; ++y){
            level.walls.push_back({0, y});

            level.walls.push_back({level.columns - 1, y});
        }

        // Central Security Wall

        for (int y = 1; y < level.rows - 1; ++y){
            if (y == 8){
                continue;
            }

            level.walls.push_back({16, y});
        }

        return level;
    }

} // namespace LevelDefinitions
