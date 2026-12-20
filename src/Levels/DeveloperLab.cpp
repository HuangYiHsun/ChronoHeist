#include "Levels/LevelDefinitions.h"
#include "Levels/LevelBuilder.h"

namespace LevelDefinitions {
    /*
 * ==================================================
 * Developer Sandbox - Mechanism Laboratory
 * ==================================================
 */

    LevelData createMechanismSandbox(){
        LevelData level;

        level.chapter = 99;
        level.id = 1;
        level.name = "MECHANISM LABORATORY";

        level.columns = 32;
        level.rows = 18;
        level.tileSize = 40;

        // Tutorial Configuration

        level.showBasicHints = false;

        level.mechanicHint = "DEV LAB: DIRECT / AND / OR / NOT / FILTERS";

        // Exit

        level.exitZone = {29, 8};

        // Outer Walls

        level = LevelBuilder(level).addBoundaryWalls().build();

        // Upper and Lower Room Separators

        for (int y = 1; y <= 5; ++y){
            level.walls.push_back({10, y});

            level.walls.push_back({21, y});
        }

        for (int y = 12; y <= 16; ++y){
            level.walls.push_back({10, y});

            level.walls.push_back({21, y});
        }

        // Upper Security Barrier

        for (int x = 1; x < level.columns - 1; ++x){
            if (x == 5 || x == 15 || x == 26){
                continue;
            }

            level.walls.push_back({x, 6});
        }

        // Lower Security Barrier

        for (int x = 1; x < level.columns - 1; ++x){
            if (x == 5 || x == 15 || x == 26){
                continue;
            }

            level.walls.push_back({x, 11});
        }

        // Pressure Plates

        level.plates = {
            // Zone A: Direct
            {"plate_A", {3, 7}, PlateActorFilter::AnyActor},

            // Zone B: AND
            {"plate_B1", {13, 7}, PlateActorFilter::AnyActor},

            {"plate_B2", {17, 7}, PlateActorFilter::AnyActor},

            // Zone C: OR
            {"plate_C", {24, 7}, PlateActorFilter::AnyActor},

            // Zone E: Mixed
            {"plate_E", {13, 10}, PlateActorFilter::AnyActor},

            // Zone F: Player-only
            {"plate_F_player", {23, 10}, PlateActorFilter::PlayerOnly},

            // Zone F: Echo-only
            {"plate_F_echo", {28, 10}, PlateActorFilter::EchoOnly}};

        // Interactive Switches

        level.switches = {
            // Zone C: OR
            {"switch_C", {28, 7}, false, 18.0f},

            // Zone D: NOT
            {"switch_D", {3, 10}, false, 18.0f},

            // Zone E: Mixed
            {"switch_E", {17, 10}, false, 18.0f}};

        // Controlled Doors

        level.doorObjects = {
            // Zone A
            // Door = Plate A

            {"door_A",

             {{5, 6}},

             {LogicType::Direct,

              {{"plate_A", false}}},

             DoorStyle::PressurePlate},

            // Zone B
            // Door = Plate B1 AND Plate B2

            {"door_B",

             {{15, 6}},

             {LogicType::And,

              {{"plate_B1", false}, {"plate_B2", false}}},

             DoorStyle::PressurePlate},

            // Zone C
            // Door = Plate C OR Switch C

            {"door_C",

             {{26, 6}},

             {LogicType::Or,

              {{"plate_C", false}, {"switch_C", false}}},

             DoorStyle::Switch},

            // Zone D
            // Door = NOT Switch D

            {"door_D",

             {{5, 11}},

             {LogicType::Direct,

              {{"switch_D", true}}},

             DoorStyle::Switch},

            // Zone D Secondary Door
            // Door = Switch D
            //
            // One switch controls two doors in
            // opposite directions.

            {"door_D_secondary",

             {{8, 10}},

             {LogicType::Direct,

              {{"switch_D", false}}},

             DoorStyle::Switch},

            // Zone E
            // Door = Plate E AND Switch E

            {"door_E",

             {{15, 11}},

             {LogicType::And,

              {{"plate_E", false}, {"switch_E", false}}},

             DoorStyle::Switch},

            // Zone F
            // Door = PlayerOnly AND EchoOnly

            {"door_F",

             {{26, 11}},

             {LogicType::And,

              {{"plate_F_player", false}, {"plate_F_echo", false}}},

             DoorStyle::PressurePlate}};

        return level;
    }

    namespace {
        // Separate test arenas: every exit is behind its own controlled gate.
        LevelBuilder relayArena(int id, const char *name, const char *hint){
            return LevelBuilder(99, id, name)
                .setDimensions(32, 18, 40)
                .setSpawn({124.f, 324.f})
                .setExit({23, 8})
                .addBoundaryWalls()
                .addVerticalWall(15, 1, 6)
                .addVerticalWall(15, 10, 16)
                .setHints(false, hint);
        }
    }

    std::vector<LevelData> createTimedRelayLabs(){
        return {
            relayArena(7, "TIMED RELAY LAB",
                       "E: activate or refresh the 3s relay. F: inspect. Cross the gate before expiry.")
                .addTimedSwitch({"relay_basic", {12, 8}, 180, true})
                .addDoor({"gate_basic",
                          {{15, 7}, {15, 8}, {15, 9}},
                          {LogicType::Direct, {{"relay_basic", false}}},
                          DoorStyle::Switch})
                .buildValidated(),
            relayArena(8, "TEMPORAL RELAY LAB",
                       "Press E at the Echo relay, then R. Activate the other relay while your Echo replays.")
                .addTimedSwitch({"relay_echo", {11, 7}, 240, true, 18.f, ActorFilter::EchoOnly})
                .addSwitch({"relay_player", {12, 9}, false, 18.f, ActorFilter::PlayerOnly})
                .addDoor({"gate_mixed",
                          {{15, 7}, {15, 8}, {15, 9}},
                          {LogicType::And, {{"relay_echo", false}, {"relay_player", false}}},
                          DoorStyle::Switch})
                .buildValidated(),
            relayArena(9, "ANCHORED RELAY LAB",
                       "E: start the 10s relay. Press E again, then R. Inspect the retained timer.")
                .addTimedSwitch({"relay_anchored",
                                 {12, 8},
                                 600,
                                 false,
                                 18.f,
                                 ActorFilter::PlayerOnly,
                                 ResetPolicy::PersistAcrossRewinds})
                .addDoor({"gate_anchored",
                          {{15, 7}, {15, 8}, {15, 9}},
                          {LogicType::Direct, {{"relay_anchored", false}}},
                          DoorStyle::Switch})
                .buildValidated()};
    }

    std::vector<LevelData> createLaserLabs(){
        const std::vector<chrono::Vec2i> strip{{15, 7}, {15, 8}, {15, 9}};
        return {relayArena(10, "LASER CONTROL LAB",
                           "F: inspect the grid. E: bypass with the relay. Red tiles are lethal.")
                    .addSwitch({"laser_relay", {12, 8}, false, 18.f})
                    .addLaserBarrier({"laser_signal",
                                      strip,
                                      LaserMode::SignalControlled,
                                      {LogicType::Direct, {{"laser_relay", false}}}})
                    .buildValidated(),
                relayArena(11, "LASER CYCLE LAB",
                           "Wait for green. Amber warns of activation. Echoes cannot enter red tiles.")
                    .addLaserBarrier({"laser_cycle", strip, LaserMode::Periodic, {}, 180, 180, 0})
                    .buildValidated(),
                relayArena(12, "HYBRID LASER LAB",
                           "Record E at the Echo relay, then R. Use its bypass to cross the grid.")
                    .addTimedSwitch({"laser_echo_relay", {12, 8}, 240, true, 18.f, ActorFilter::EchoOnly})
                    .addLaserBarrier({"laser_hybrid",
                                      strip,
                                      LaserMode::Hybrid,
                                      {LogicType::Direct, {{"laser_echo_relay", false}}},
                                      480,
                                      120,
                                      0})
                    .buildValidated()};
    }

    LevelData createAnalysisLab(){
        const std::vector<chrono::Vec2i> strip{{15, 7}, {15, 8}, {15, 9}};
        return relayArena(13, "TEMPORAL ANALYSIS LAB",
                          "R on Echo plate; E at relay; F then SPACE to freeze. Resume to cross green laser.")
            .addPressurePlate({"analysis_plate", {3, 8}, PlateActorFilter::EchoOnly})
            .addTimedSwitch({"analysis_relay", {12, 8}, 600, true, 18.f})
            .addDoor({"analysis_gate",
                      strip,
                      {LogicType::And, {{"analysis_plate", false}, {"analysis_relay", false}}},
                      DoorStyle::Switch})
            .addVerticalWall(19, 1, 6)
            .addVerticalWall(19, 10, 16)
            .addLaserBarrier(
                {"analysis_laser", {{19, 7}, {19, 8}, {19, 9}}, LaserMode::Periodic, {}, 120, 240, 0})
            .buildValidated();
    }

    LevelData createSequenceLab(){
        return relayArena(14, "SEQUENCE LOCK LAB",
                          "F: inspect lock. Record E at R01 (Echo), R; activate R03 then R02.")
            .addSwitch({"sequence_a", {6, 8}, false, 18.f, ActorFilter::EchoOnly})
            .addSwitch({"sequence_c", {9, 8}, false, 18.f, ActorFilter::PlayerOnly})
            .addSwitch({"sequence_b", {12, 8}, false, 18.f, ActorFilter::PlayerOnly})
            .addSequenceLock({"sequence_lock", {11, 7}, {"sequence_a", "sequence_c", "sequence_b"}})
            .addDoor({"sequence_gate",
                      {{15, 7}, {15, 8}, {15, 9}},
                      {LogicType::Direct, {{"sequence_lock", false}}},
                      DoorStyle::Switch})
            .buildValidated();
    }

    LevelData createCrateLab(){
        return relayArena(15, "CARGO TRANSFER LAB",
                          "Echo at lower plate: R. Push cargo onto weight plate; cross gate.")
            .addMovableCrate({"cargo", {6, 8}})
            .addPressurePlate({"weight", {10, 8}, PlateActorFilter::AnyActor, true})
            .addPressurePlate({"echo_hold", {3, 11}, PlateActorFilter::EchoOnly})
            .addDoor({"cargo_gate",
                      {{15, 7}, {15, 8}, {15, 9}},
                      {LogicType::And, {{"weight", false}, {"echo_hold", false}}},
                      DoorStyle::PressurePlate})
            .buildValidated();
    }

    LevelData createMovingBarrierLab(){
        return relayArena(16, "MOBILE SECURITY LAB",
                          "Record E at purple relay; R. Enable other relay. Avoid moving steel barriers.")
            .addSwitch({"mobile_echo", {5, 6}, false, 18.f, ActorFilter::EchoOnly})
            .addSwitch({"mobile_player", {9, 8}, false, 18.f, ActorFilter::PlayerOnly})
            .addMovingBarrier({"patrol", {11, 7}, {11, 10}, {1, 2}, 120, MovingBarrierMode::Periodic, {}})
            .addMovingBarrier({"shutter",
                               {19, 7},
                               {19, 3},
                               {1, 3},
                               90,
                               MovingBarrierMode::SignalControlled,
                               {LogicType::Direct, {{"mobile_player", false}}}})
            .addMovingBarrier({"hybrid",
                               {21, 10},
                               {21, 6},
                               {1, 2},
                               120,
                               MovingBarrierMode::Hybrid,
                               {LogicType::Direct, {{"mobile_echo", false}}}})
            .addVerticalWall(19, 1, 2)
            .addVerticalWall(19, 10, 16)
            .addDoor({"mobile_gate",
                      {{15, 7}, {15, 8}, {15, 9}},
                      {LogicType::And, {{"mobile_echo", false}, {"mobile_player", false}}},
                      DoorStyle::Switch})
            .buildValidated();
    }

    LevelData createOneWayLab(){
        return relayArena(17, "ONE-WAY ACCESS LAB",
                          "R on purple plate. Cross arrow gate; return is blocked. Echo holds exit access.")
            .addPressurePlate({"oneway_echo", {3, 11}, PlateActorFilter::EchoOnly})
            .addPassageGate({"oneway", {{15, 7}, {15, 8}, {15, 9}}, PassageKind::Right})
            .addVerticalWall(19, 1, 6)
            .addVerticalWall(19, 10, 16)
            .addDoor({"oneway_exit",
                      {{19, 7}, {19, 8}, {19, 9}},
                      {LogicType::Direct, {{"oneway_echo", false}}},
                      DoorStyle::PressurePlate})
            .buildValidated();
    }

    LevelData createTemporalGateLab(){
        return LevelBuilder(99, 18, "TEMPORAL ACCESS LAB")
            .setDimensions(32, 18, 40)
            .setSpawn({124, 324})
            .setExit({23, 13})
            .addBoundaryWalls()
            .addVerticalWall(15, 1, 6)
            .addVerticalWall(15, 10, 11)
            .addVerticalWall(15, 15, 16)
            .addPassageGate({"echo_access", {{15, 7}, {15, 8}, {15, 9}}, PassageKind::EchoOnly})
            .addPassageGate({"player_access", {{15, 12}, {15, 13}, {15, 14}}, PassageKind::PlayerOnly})
            .addPressurePlate({"echo_remote",
                               {19, 8},
                               PlateActorFilter::EchoOnly}) // Use the existing wall at x=20 as the stop.
            .addVerticalWall(20, 1, 11)
            .addVerticalWall(20, 15, 16)
            .addDoor({"temporal_exit",
                      {{20, 12}, {20, 13}, {20, 14}},
                      {LogicType::Direct, {{"echo_remote", false}}},
                      DoorStyle::PressurePlate})
            .setHints(false, "Hold D from spawn for 4s; R. Echo holds plate. Take cyan passage below.")
            .buildValidated();
    }

    LevelData createSignalLogicLab(){
        return relayArena(19, "SIGNAL LOGIC LAB",
                          "R on purple plate. E at R01 only. F checks gate inputs; latch holds authorization.")
            .addPressurePlate({"echo", {3, 11}, PlateActorFilter::EchoOnly})
            .addSwitch({"a", {6, 8}, false, 18.f, ActorFilter::PlayerOnly})
            .addSwitch({"b", {9, 8}, false, 18.f, ActorFilter::PlayerOnly})
            .addSignalModule({"EXCLUSIVE", {LogicType::Xor, {{"a", false}, {"b", false}}}})
            .addSignalModule({"NOT B", {LogicType::Not, {{"b", false}}}})
            .addSignalModule(
                {"QUORUM", {LogicType::Threshold, {{"echo", false}, {"a", false}, {"b", false}}, 2}})
            .addSignalModule(
                {"AUTH LATCH",
                 {LogicType::And, {{"EXCLUSIVE", false}, {"NOT B", false}, {"QUORUM", false}, {"echo", false}}},
                 true})
            .addDoor({"logic_gate",
                      {{15, 7}, {15, 8}, {15, 9}},
                      {LogicType::And, {{"AUTH LATCH", false}, {"EXCLUSIVE", false}}},
                      DoorStyle::Switch})
            .buildValidated();
    }

    LevelData createIntegratedLab(){
        return LevelBuilder(99, 20, "INTEGRATED SYSTEMS LAB")
            .setDimensions(32, 18, 40)
            .setSpawn({124, 324})
            .setExit({26, 13})
            .addBoundaryWalls()
            .addVerticalWall(15, 1, 6)
            .addVerticalWall(15, 10, 11)
            .addVerticalWall(15, 15, 16)
            .addPassageGate({"echo_access", {{15, 7}, {15, 8}, {15, 9}}, PassageKind::EchoOnly})
            .addPassageGate({"player_access", {{15, 12}, {15, 13}, {15, 14}}, PassageKind::PlayerOnly})
            .addPressurePlate({"echo_remote",
                               {19, 8},
                               PlateActorFilter::EchoOnly}) // Use the existing wall at x=20 as the stop.
            .addMovableCrate({"cargo", {6, 13}})
            .addPressurePlate({"weight", {10, 13}, PlateActorFilter::AnyActor, true})
            .addTimedSwitch({"cargo_relay", {12, 13}, 600, true, 18.f, ActorFilter::PlayerOnly})
            .addSequenceLock({"cargo_sequence", {12, 12}, {"weight", "cargo_relay"}})
            .addSignalModule({"CARGO AUTH", {LogicType::And, {{"weight", false}, {"cargo_sequence", false}}}})
            .addMovingBarrier({"cargo_shutter",
                               {13, 12},
                               {13, 10},
                               {1, 2},
                               60,
                               MovingBarrierMode::SignalControlled,
                               {LogicType::Direct, {{"CARGO AUTH", false}}}})
            .addVerticalWall(20, 1, 11)
            .addVerticalWall(20, 15, 16)
            .addDoor({"integrated_exit",
                      {{20, 12}, {20, 13}, {20, 14}},
                      {LogicType::And, {{"echo_remote", false}, {"CARGO AUTH", false}}},
                      DoorStyle::PressurePlate})
            .addVerticalWall(21, 1, 11)
            .addVerticalWall(21, 15, 16)
            .addPassageGate({"forward", {{21, 12}, {21, 13}, {21, 14}}, PassageKind::Right})
            .addVerticalWall(23, 1, 11)
            .addVerticalWall(23, 15, 16)
            .addLaserBarrier({"integrated_laser",
                              {{23, 12}, {23, 13}, {23, 14}},
                              LaserMode::SignalControlled,
                              {LogicType::And, {{"echo_remote", false}, {"CARGO AUTH", false}}}})
            .setHints(
                false,
                "Hold D from spawn for 4s; R. Push cargo onto lower plate, E at relay, cross cyan and arrow gates.")
            .buildValidated();
    }

    LevelData createRuntimeLab(){
        using C = LevelCondition;
        using K = LevelConditionKind;
        LevelRuntimeData runtime;
        runtime.objectiveLifetime = LevelLifetime::Attempt;
        runtime.objectives = {
            {"relay_step",
             "Activate the access relay",
             {C::whenSignal({LogicType::Direct, {{"runtime_relay", false}}})}},
            {"scan_step", "Visit the lower scanner area", {C::whenRegion({{9, 11}, {3, 2}})}, true}};
        runtime.events = {
            {"relay_confirmed", "Access registered. Visit the lower scanner.", {C::atLeast(K::Objectives, 1)}},
            {"scan_confirmed", "Scan complete. Proceed to extraction.", {C::atLeast(K::Objectives, 2)}},
            {"new_recording", "New timeline detected.", {C::atLeast(K::Rewinds, 1)}, LevelLifetime::Loop}};
        runtime.hints = {
            {"Use E near the relay to register access.",
             {C::atLeast(K::LoopTicks, 180), C::whenSignal({LogicType::Not, {{"runtime_relay", false}}})}}};
        return relayArena(21, "LEVEL RUNTIME LAB", "")
            .addSwitch({"runtime_relay",
                        {6, 8},
                        false,
                        18.f,
                        ActorFilter::PlayerOnly,
                        ResetPolicy::PersistAcrossRewinds})
            .addDoor({"runtime_gate",
                      {{15, 7}, {15, 8}, {15, 9}},
                      {LogicType::Direct, {{"runtime_relay", false}}},
                      DoorStyle::Switch})
            .setRuntime(std::move(runtime))
            .setEnvironment({EnvironmentTheme::Cold, 21021u, 35, {{{15, 6}, 2}}})
            .setTransition({"lab21_enter", "lab21_complete"})
            .buildValidated();
    }
} // namespace LevelDefinitions
