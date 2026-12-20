#include "Levels/LevelDefinitions.h"
#include "Levels/LevelBuilder.h"

namespace LevelDefinitions {
    namespace {
        // Shared arena: one dividing wall, one gate, no alternate path.
        LevelBuilder arena(int id, const char *name, LevelTemporalRules rules, const char *hint){
            LevelBuilder builder(99, id, name);
            builder.setDimensions(32, 18, 40)
                .setSpawn({124.f, 324.f})
                .setExit({23, 8})
                .addBoundaryWalls()
                .addVerticalWall(15, 1, 6)
                .addVerticalWall(15, 10, 16)
                .setTemporalRules(rules)
                .setHints(false, hint);
            return builder;
        }

        LevelData switchLab(int id, const char *name, LevelTemporalRules rules, const char *hint){
            return arena(id, name, rules, hint)
                .addSwitch({"lab_switch", {5, 8}, false, 18.f})
                .addDoor({"lab_gate",
                          {{15, 7}, {15, 8}, {15, 9}},
                          {LogicType::Direct, {{"lab_switch", false}}},
                          DoorStyle::Switch})
                .buildValidated();
        }
    }

    std::vector<LevelData> createTemporalLabs(){
        return {switchLab(2, "LOOP DURATION LAB", {300, 12, std::nullopt},
                          "5s loop. Wait for auto rewind or use E at the switch to exit."),
                arena(3, "ECHO CAPACITY LAB", {1200, 2, std::nullopt, EchoOverflowPolicy::ReplaceOldest},
                      "Record on both blue plates. Rewind a third time to test replacement.")
                    .addPressurePlate({"lab_echo_a", {5, 6}, PlateActorFilter::EchoOnly})
                    .addPressurePlate({"lab_echo_b", {5, 10}, PlateActorFilter::EchoOnly})
                    .addDoor({"lab_gate",
                              {{15, 7}, {15, 8}, {15, 9}},
                              {LogicType::And, {{"lab_echo_a", false}, {"lab_echo_b", false}}}})
                    .buildValidated(),
                switchLab(4, "REWIND BUDGET LAB", {600, 3, 2, EchoOverflowPolicy::ReplaceOldest},
                          "10s loop. Use both rewinds, then try R and let time expire."),
                switchLab(5, "ZERO ECHO LAB", {600, 0, std::nullopt, EchoOverflowPolicy::ReplaceOldest},
                          "Rewind freely. No Echo should appear. E at the switch opens the gate."),
                switchLab(6, "REWIND LOCK LAB", {300, 3, 0, EchoOverflowPolicy::ReplaceOldest},
                          "R is locked from the start. Exit within 5s or restart on failure.")};
    }
} // namespace LevelDefinitions
