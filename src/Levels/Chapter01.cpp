#include "Levels/LevelBuilder.h"
#include "Levels/LevelDefinitions.h"

namespace LevelDefinitions {
    namespace {
        using chrono::Vec2i;

        LogicCondition direct(const char *id){
            return {LogicType::Direct, {{id, false}}};
        }

        LogicCondition both(const char *a, const char *b){
            return {LogicType::And, {{a, false}, {b, false}}};
        }

        LevelBuilder sector(int chapter, int stage, const char *name, Vec2i spawn, Vec2i exit,
                            EnvironmentTheme theme, int density){
            LevelBuilder b(chapter, stage, name);
            b.setDimensions(32, 18, 40)
                .setSpawn({spawn.x * 40.f + 4, spawn.y * 40.f + 4})
                .setExit(exit)
                .addBoundaryWalls();
            const auto prefix = chapter == 10 ? std::string("h01") : "ch01_0" + std::to_string(stage);
            b.setTransition({prefix + "_entry", prefix + "_complete"});
            (void)density; // Authored, exposed wall-mounted fixtures only.
            // Authored rendering maps variants 1/2 to integrated vent/pipe details, 3 to power boxes.
            const std::vector<SceneProp> props =
                chapter == 10 ? std::vector<SceneProp>{{{8, 2}, 1}, {{16, 6}, 2}}
                : stage == 1  ? std::vector<SceneProp>{{{2, 5}, 1}, {{6, 7}, 2}, {{14, 3}, 3}}
                : stage == 2  ? std::vector<SceneProp>{{{12, 7}, 2}, {{21, 7}, 3}, {{15, 3}, 1}}
                : stage == 3  ? std::vector<SceneProp>{{{3, 8}, 3}, {{19, 8}, 2}, {{28, 2}, 1}}
                : stage == 4  ? std::vector<SceneProp>{{{3, 6}, 2}, {{7, 6}, 3}, {{25, 4}, 1}}
                              : std::vector<SceneProp>{{{14, 2}, 1}, {{15, 11}, 2}, {{19, 11}, 3}};
            b.setEnvironment({theme, static_cast<unsigned>(chapter * 100 + stage), 0, props});
            return b;
        }

        void verticalGate(LevelBuilder &b, int x, int y, const char *id, LogicCondition c){
            b.addVerticalWall(x, 1, y - 1)
                .addVerticalWall(x, y + 1, 16)
                .addDoor({id, {{x, y}}, std::move(c), DoorStyle::PressurePlate});
        }

        void horizontalGate(LevelBuilder &b, int y, int x, const char *id, LogicCondition c){
            b.addHorizontalWall(y, 1, x - 1)
                .addHorizontalWall(y, x + 1, 30)
                .addDoor({id, {{x, y}}, std::move(c), DoorStyle::PressurePlate});
        }

        void console(LevelBuilder &b, const char *id, Vec2i tile){
            b.addSwitch({id, tile, false, 18.f, ActorFilter::PlayerOnly, ResetPolicy::ResetOnRewind, true});
        }

        LevelObjective task(const char *id, const char *text, const char *signal){
            return {id, text, {LevelCondition::whenSignal(direct(signal))}, false};
        }
    } // namespace

    std::vector<LevelData> createChapterOne(){
        std::vector<LevelData> result;
        {
            // Outer security: staggered gates, a recessed recording alcove, and a long return route.
            auto b = sector(1, 1, "First Contact", {3, 14}, {28, 3}, EnvironmentTheme::Cold, 14);
            b.setHints(false, "Restore the outer security circuit.");
            b.addPressurePlate({"access_a", {6, 3}});
            verticalGate(b, 12, 5, "outer_gate", direct("access_a"));
            verticalGate(b, 22, 13, "inner_gate", direct("access_a"));
            b.addWallRect({1, 9}, {6, 11})
                .addWallRect({18, 1}, {21, 4})
                .addHorizontalWall(7, 1, 8)
                .addVerticalWall(17, 7, 11)
                .addHorizontalWall(9, 24, 30)
                .addWallRect({1, 1}, {3, 5})
                .addWallRect({13, 1}, {15, 3})
                .addWallRect({26, 14}, {30, 16});
            LevelRuntimeData r;
            r.objectives.push_back(task("restore_security", "Restore the outer security circuit.", "access_a"));
            b.setRuntime(r);
            result.push_back(b.buildValidated());
        }
        {
            // Service wing: record a two-station patrol. The first gate closes behind the player.
            auto b = sector(1, 2, "The Waiting Echo", {28, 14}, {3, 3}, EnvironmentTheme::Industrial, 23);
            b.setHints(false, "Restore access through the service wing.");
            LevelTemporalRules rules;
            rules.maxEchoes = 1;
            rules.overflowPolicy = EchoOverflowPolicy::ReplaceOldest;
            b.setTemporalRules(rules);
            b.addPressurePlate({"relay_a", {26, 12}}).addPressurePlate({"relay_b", {18, 14}});
            horizontalGate(b, 10, 26, "lower_gate", direct("relay_a"));
            horizontalGate(b, 5, 7, "upper_gate", direct("relay_b"));
            b.addWallRect({9, 1}, {14, 3})
                .addWallRect({13, 8}, {20, 9})
                .addVerticalWall(22, 13, 16)
                .addHorizontalWall(7, 12, 21)
                .addVerticalWall(15, 1, 3)
                .addWallRect({1, 11}, {12, 16})
                .addWallRect({1, 6}, {4, 8})
                .addWallRect({23, 1}, {30, 4});
            LevelRuntimeData r;
            r.objectives.push_back(task("first_relay", "Restore service-wing access.", "relay_a"));
            r.objectives.push_back(task("second_relay", "Restore the remaining security circuit.", "relay_b"));
            b.setRuntime(r);
            result.push_back(b.buildValidated());
        }
        {
            // Monitoring station: a lower recording loop and a separate upper access corridor.
            auto b = sector(1, 3, "Blind Corridor", {4, 4}, {28, 4}, EnvironmentTheme::Cold, 8);
            b.setHints(false, "Recover the monitoring station's last status report.");
            b.addWallRect({9, 1}, {13, 3})
                .addWallRect({11, 11}, {15, 16})
                .addHorizontalWall(8, 1, 4)
                .addHorizontalWall(8, 6, 15)
                .addVerticalWall(10, 10, 15);
            b.addPressurePlate({"access_a", {8, 13}});
            verticalGate(b, 16, 4, "monitor_gate", direct("access_a"));
            b.addHorizontalWall(8, 18, 30)
                .addVerticalWall(23, 10, 16)
                .addWallRect({18, 11}, {20, 15})
                .addWallRect({27, 1}, {30, 2});
            b.addVerticalWall(25, 1, 3).addVerticalWall(25, 5, 7).addDoor(
                {"report_gate",
                 {{25, 4}},
                 {LogicType::And, {{"monitor_terminal", false}, {"access_a", true}}},
                 DoorStyle::Switch});
            console(b, "monitor_terminal", {26, 13});
            // Route through the west end of the right-wing partition, then back to extraction.
            // Access to the terminal is around x=17 and through the lower corridor at y=9.
            LevelRuntimeData r;
            r.objectives.push_back(task("recover_record",
                                        "Recover the status report at the monitoring console (E).",
                                        "monitor_terminal"));
            b.setRuntime(r);
            result.push_back(b.buildValidated());
        }
        {
            // Dual access: separate lower wings and a central security spine.
            auto b = sector(1, 4, "Dual Access", {15, 14}, {28, 2}, EnvironmentTheme::Industrial, 17);
            b.setHints(false, "Synchronize both authorization channels.");
            b.addPressurePlate({"access_a", {4, 13}}).addPressurePlate({"access_b", {26, 13}});
            b.addVerticalWall(10, 10, 16)
                .addVerticalWall(21, 10, 16)
                .addDoor({"east_shutter", {{21, 9}}, direct("access_a"), DoorStyle::PressurePlate})
                .addWallRect({1, 10}, {3, 16})
                .addWallRect({27, 10}, {30, 16});
            horizontalGate(b, 8, 15, "dual_gate", both("access_a", "access_b"));
            b.addVerticalWall(20, 1, 5)
                .addHorizontalWall(4, 22, 30)
                .addWallRect({1, 1}, {9, 6})
                .addWallRect({12, 11}, {13, 13})
                .addWallRect({17, 11}, {18, 13});
            LevelRuntimeData r;
            r.objectives.push_back({"restore_dual",
                                    "Synchronize both security authorization channels.",
                                    {LevelCondition::whenSignal(both("access_a", "access_b"))},
                                    false});
            b.setRuntime(r);
            result.push_back(b.buildValidated());
        }
        {
            // Station: separate maintenance spur and archive, physically distinct controls.
            auto b = sector(1, 5, "Silent Station", {4, 8}, {28, 8}, EnvironmentTheme::Warm, 20);
            b.setHints(false, "Retrieve the station's access history.");
            b.addPressurePlate({"access_a", {7, 3}}).addPressurePlate({"access_b", {7, 14}});
            verticalGate(b, 12, 8, "station_gate", both("access_a", "access_b"));
            // An open service entrance contaminates the archive. The second station stays staffed.
            verticalGate(b, 21, 4, "archive_gate", {LogicType::And, {{"access_b", false}, {"access_a", true}}});
            b.addHorizontalWall(11, 13, 16).addHorizontalWall(11, 18, 20);
            b.addHorizontalWall(10, 23, 25)
                .addHorizontalWall(10, 27, 30); // Open archive alcove; the record itself gates completion.
            b.addWallRect({1, 1}, {3, 5})
                .addWallRect({1, 11}, {3, 16})
                .addWallRect({13, 1}, {16, 2})
                .addWallRect({28, 12}, {30, 16});
            console(b, "maintenance_terminal", {17, 14});
            console(b, "archive_terminal", {26, 13});
            LevelRuntimeData r;
            r.objectives.push_back(task("recover_record",
                                        "Retrieve the access history at the archive console (E).",
                                        "archive_terminal"));
            r.events.push_back({"discover_h01",
                                "Maintenance passage coordinates recovered.",
                                {LevelCondition::whenSignal(direct("maintenance_terminal"))},
                                LevelLifetime::Attempt});
            b.setRuntime(r);
            result.push_back(b.buildValidated());
        }
        {
            // Secret archive: reverse traversal through a compact two-tier maintenance layout.
            auto b = sector(10, 1, "Previous Agent", {27, 3}, {3, 4}, EnvironmentTheme::Warm, 27);
            b.setHints(false, "Recover the isolated maintenance access records.");
            b.addPressurePlate({"access_a", {25, 7}}).addPressurePlate({"access_b", {19, 13}});
            b.addVerticalWall(22, 2, 6).addWallRect({14, 15}, {21, 16});
            b.addPressurePlate({"return_post", {16, 11}});
            b.addDoor(
                {"return_hatch", {{3, 9}}, both("record_terminal", "return_post"), DoorStyle::PressurePlate});
            b.addHorizontalWall(9, 1, 2).addHorizontalWall(9, 4, 22).addHorizontalWall(9, 24, 30).addDoor(
                {"maintenance_gate", {{23, 9}}, direct("access_a"), DoorStyle::PressurePlate});
            b.addVerticalWall(13, 10, 12)
                .addVerticalWall(13, 14, 16)
                .addDoor({"archive_gate", {{13, 13}}, both("access_a", "access_b"), DoorStyle::PressurePlate});
            // The second recording must enter through the first Echo-held gate.
            // Left return corridor leads from the archive to extraction.
            b.addVerticalWall(13, 1, 8)
                .addWallRect({1, 1}, {11, 2})
                .addWallRect({6, 5}, {11, 8})
                .addWallRect({15, 1}, {18, 6})
                .addWallRect({26, 11}, {30, 16});
            console(b, "record_terminal", {5, 13});
            LevelRuntimeData r;
            r.objectives.push_back(task("recover_record",
                                        "Recover the isolated access records at the console (E).",
                                        "record_terminal"));
            b.setRuntime(r);
            result.push_back(b.buildValidated());
        }
        return result;
    }
} // namespace LevelDefinitions
