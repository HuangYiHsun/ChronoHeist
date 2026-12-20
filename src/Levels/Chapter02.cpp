#include "Levels/LevelBuilder.h"
#include "Levels/LevelDefinitions.h"

namespace LevelDefinitions {
    namespace {
        using chrono::Vec2i;

        LogicCondition sig(const char *id){
            return {LogicType::Direct, {{id, false}}};
        }

        LogicCondition off(const char *id){
            return {LogicType::Direct, {{id, true}}};
        }

        LogicCondition mixed(const char *a, const char *b){
            return {LogicType::And, {{a, false}, {b, true}}};
        }

        LogicCondition both(const char *a, const char *b){
            return {LogicType::And, {{a, false}, {b, false}}};
        }

        LevelBuilder base(int n, const char *title, Vec2i spawn, Vec2i exit, int chapter = 2){
            LevelBuilder b(chapter, n, title);
            const auto cue = chapter == 10 ? std::string("h02") : "ch02_0" + std::to_string(n);
            b.setDimensions(32, 18, 40)
                .setSpawn({spawn.x * 40.f + 4, spawn.y * 40.f + 4})
                .setExit(exit)
                .addBoundaryWalls()
                .setTransition({cue + "_entry", cue + "_complete"})
                .setEnvironment({EnvironmentTheme::Cold, static_cast<unsigned>(200 + n), 0, {}})
                .setHints(false, "Restore the local communications network.");
            return b;
        }

        void vgate(LevelBuilder &b, int x, int y, const char *id, LogicCondition c, DoorStyle style){
            b.addVerticalWall(x, 1, y - 1)
                .addVerticalWall(x, y + 1, 16)
                .addDoor({id, {{x, y}}, std::move(c), style});
        }

        void hgate(LevelBuilder &b, int y, int x, const char *id, LogicCondition c, DoorStyle style){
            b.addHorizontalWall(y, 1, x - 1)
                .addHorizontalWall(y, x + 1, 30)
                .addDoor({id, {{x, y}}, std::move(c), style});
        }

        void sw(LevelBuilder &b, const char *id, Vec2i p){
            b.addSwitch({id, p, false, 18.f, ActorFilter::AnyActor, ResetPolicy::ResetOnRewind});
        }

        void pulse(LevelBuilder &b, const char *id, Vec2i p, int ticks){
            b.addTimedSwitch({id, p, ticks, false, 18.f, ActorFilter::AnyActor, ResetPolicy::ResetOnRewind});
        }

        void terminal(LevelBuilder &b, const char *id, Vec2i p){
            b.addSwitch({id, p, false, 18.f, ActorFilter::PlayerOnly, ResetPolicy::ResetOnRewind, true});
        }

        LevelObjective objective(const char *id, const char *text, LogicCondition c){
            return {id, text, {LevelCondition::whenSignal(std::move(c))}, false};
        }
    } // namespace

    std::vector<LevelData> createChapterTwo(){
        std::vector<LevelData> out;
        {
            auto b = base(1, "Relay Station", {3, 14}, {28, 3});
            b.addWallRect({1, 1}, {7, 5})
                .addWallRect({23, 12}, {30, 16})
                .addHorizontalWall(9, 1, 7)
                .addVerticalWall(18, 5, 12);
            // A reply is only accepted after a quiet interval at the uplink.
            b.addWallRect({13, 1}, {17, 4})
                .addWallRect({23, 1}, {25, 5})
                .addVerticalWall(26, 1, 7)
                .addVerticalWall(26, 9, 11)
                .addDoor({"reply_gate", {{26, 8}}, both("return_switch", "relay_switch"), DoorStyle::Switch});
            pulse(b, "relay_switch", {2, 12}, 90);
            sw(b, "return_switch", {20, 14});
            vgate(b, 12, 6, "relay_gate", sig("relay_switch"), DoorStyle::Switch);
            vgate(b, 22, 8, "uplink_gate", mixed("return_switch", "relay_switch"), DoorStyle::Switch);
            LevelRuntimeData r;
            r.objectives.push_back(objective("relay", "Establish the relay carrier.", sig("relay_switch")));
            r.objectives.push_back(objective("uplink", "Restore the station's communications uplink.",
                                             mixed("return_switch", "relay_switch")));
            b.setRuntime(r);
            out.push_back(b.buildValidated());
        }
        {
            auto b = base(2, "Broken Connection", {27, 14}, {3, 3});
            b.addWallRect({1, 11}, {8, 16})
                .addWallRect({24, 1}, {30, 4})
                .addVerticalWall(20, 12, 16)
                .addHorizontalWall(7, 11, 23);
            // The repair trench has separate carrier and release compartments.
            b.addWallRect({1, 1}, {2, 4})
                .addWallRect({10, 1}, {16, 4})
                .addWallRect({9, 8}, {17, 9})
                .addWallRect({21, 13}, {24, 16})
                .addWallRect({1, 7}, {5, 9});
            sw(b, "link_switch", {12, 14});
            b.addPressurePlate({"link_hold", {26, 12}});
            hgate(b, 10, 26, "link_gate", both("link_switch", "link_hold"), DoorStyle::PressurePlate);
            hgate(b, 5, 7, "exit_gate", {LogicType::Xor, {{"link_switch", false}, {"link_hold", false}}},
                  DoorStyle::Switch);
            LevelRuntimeData r;
            r.objectives.push_back(objective("link", "Bridge the repair gate with both channels active.",
                                             both("link_switch", "link_hold")));
            r.objectives.push_back(objective("release", "Leave the relay on and release the plate.",
                                             mixed("link_switch", "link_hold")));
            b.setRuntime(r);
            out.push_back(b.buildValidated());
        }
        {
            auto b = base(3, "The Second Voice", {3, 3}, {28, 3});
            b.addWallRect({1, 11}, {7, 16}).addWallRect({17, 5}, {23, 10});
            b.addWallRect({8, 1}, {14, 4}).addWallRect({10, 9}, {14, 11});
            b.addHorizontalWall(8, 1, 5).addHorizontalWall(8, 7, 14);
            sw(b, "channel_switch", {9, 13});
            vgate(b, 15, 13, "channel_gate", sig("channel_switch"), DoorStyle::Switch);
            // Access the analyzer while listening. Dispatch only accepts a silent line.
            b.addVerticalWall(24, 9, 12)
                .addVerticalWall(24, 14, 16)
                .addDoor({"listen_gate",
                          {{24, 13}},
                          {LogicType::Or, {{"channel_switch", false}, {"monitor_terminal", false}}},
                          DoorStyle::Switch});
            terminal(b, "monitor_terminal", {26, 13});
            b.addVerticalWall(24, 1, 2).addVerticalWall(24, 4, 8).addHorizontalWall(8, 25, 30).addDoor(
                {"report_gate", {{24, 3}}, mixed("monitor_terminal", "channel_switch"), DoorStyle::Switch});
            LevelRuntimeData r;
            r.objectives.push_back(objective("voice", "Recover the transmission at the monitoring console.",
                                             sig("monitor_terminal")));
            r.objectives.push_back(
                objective("isolate", "Close the intercepted channel.", off("channel_switch")));
            b.setRuntime(r);
            out.push_back(b.buildValidated());
        }
        {
            auto b = base(4, "Parallel Circuit", {15, 14}, {28, 3});
            b.addWallRect({1, 1}, {9, 5}).addWallRect({13, 10}, {17, 12}).addWallRect({25, 10}, {30, 12});
            b.addVerticalWall(10, 10, 16).addVerticalWall(22, 10, 16);
            b.addWallRect({10, 1}, {16, 3}).addWallRect({24, 1}, {26, 3}).addWallRect({5, 11}, {9, 16});
            b.addPressurePlate({"channel_a", {4, 13}}).addPressurePlate({"channel_b", {27, 14}});
            b.addSequenceLock({"channel_order", {14, 9}, {"channel_a", "channel_b"}});
            pulse(b, "sync_switch", {15, 9}, 180);
            hgate(b, 8, 15, "parallel_gate",
                  {LogicType::And,
                   {{"channel_a", false},
                    {"channel_b", false},
                    {"channel_order", false},
                    {"sync_switch", false}}},
                  DoorStyle::PressurePlate);
            b.addVerticalWall(23, 1, 4).addVerticalWall(23, 6, 7).addDoor(
                {"sync_gate",
                 {{23, 5}},
                 {LogicType::And, {{"sync_switch", true}, {"channel_a", true}, {"channel_b", false}}},
                 DoorStyle::Switch});
            LevelRuntimeData r;
            r.objectives.push_back(objective("sync", "Synchronize the redundant network.",
                                             {LogicType::And,
                                              {{"channel_a", false},
                                               {"channel_b", false},
                                               {"channel_order", false},
                                               {"sync_switch", false}}}));
            r.objectives.push_back(objective(
                "release", "Keep the backup line on its own.",
                {LogicType::And, {{"sync_switch", true}, {"channel_a", true}, {"channel_b", false}}}));
            b.setRuntime(r);
            out.push_back(b.buildValidated());
        }
        {
            auto b = base(5, "Recorded Arrival", {28, 14}, {3, 3});
            b.addWallRect({24, 1}, {30, 5}).addWallRect({1, 11}, {8, 16});
            b.addWallRect({17, 1}, {21, 9})
                .addWallRect({7, 1}, {14, 4})
                .addVerticalWall(9, 8, 9)
                .addDoor(
                    {"index_reader", {{9, 10}}, both("monitor_terminal", "archive_switch"), DoorStyle::Switch})
                .addVerticalWall(9, 11, 16);
            b.addPressurePlate({"archive_hold", {28, 11}});
            pulse(b, "archive_switch", {19, 14}, 300);
            vgate(b, 15, 12, "archive_gate", both("archive_hold", "archive_switch"), DoorStyle::PressurePlate);
            b.addHorizontalWall(7, 1, 5).addHorizontalWall(7, 7, 14);
            b.addDoor({"archive_isolation",
                       {{6, 7}},
                       mixed("monitor_terminal", "archive_switch"),
                       DoorStyle::Switch});
            terminal(b, "maintenance_terminal", {10, 14});
            terminal(b, "monitor_terminal", {12, 10});
            terminal(b, "archive_terminal", {3, 5});
            LevelRuntimeData r;
            r.objectives.push_back(
                objective("index", "Recover the index at the monitoring console.", sig("monitor_terminal")));
            r.objectives.push_back(objective("arrival", "Recover arrival records at the archive console.",
                                             sig("archive_terminal")));
            r.events.push_back({"discover_h02",
                                "An isolated experiment archive has been located.",
                                {LevelCondition::whenSignal(sig("maintenance_terminal"))},
                                LevelLifetime::Attempt});
            b.setRuntime(r);
            out.push_back(b.buildValidated());
        }
        {
            auto b = base(6, "Disconnect", {3, 14}, {28, 3});
            b.addWallRect({1, 1}, {7, 5}).addWallRect({17, 11}, {21, 16}).addWallRect({25, 11}, {30, 16});
            b.addWallRect({13, 1}, {17, 5})
                .addWallRect({24, 7}, {27, 10})
                .addHorizontalWall(5, 24, 27)
                .addHorizontalWall(5, 29, 30)
                .addDoor({"disconnect_seal",
                          {{28, 5}},
                          mixed("record_terminal", "carrier_hold"),
                          DoorStyle::Switch});
            b.addPressurePlate({"carrier_hold", {4, 11}});
            pulse(b, "carrier_switch", {9, 14}, 300);
            vgate(b, 12, 9, "carrier_gate", both("carrier_hold", "carrier_switch"), DoorStyle::PressurePlate);
            sw(b, "isolate_switch", {19, 4});
            b.addSequenceLock({"disconnect_order", {20, 8}, {"carrier_switch", "isolate_switch"}});
            b.addPressurePlate({"isolate_hold", {16, 7}});
            vgate(b, 23, 6, "isolate_gate",
                  {LogicType::And,
                   {{"isolate_switch", false},
                    {"isolate_hold", false},
                    {"carrier_switch", true},
                    {"disconnect_order", false}}},
                  DoorStyle::PressurePlate);
            // Keep the approach clear for direct inspection of the seal.
            terminal(b, "record_terminal", {29, 9});
            LevelRuntimeData r;
            r.objectives.push_back(objective("disconnect", "Isolate the local channel at the control console.",
                                             sig("record_terminal")));
            b.setRuntime(r);
            out.push_back(b.buildValidated());
        }
        {
            auto b = base(2, "Echo Test 017", {27, 14}, {3, 3}, 10);
            b.addWallRect({24, 1}, {30, 5}).addWallRect({1, 10}, {8, 16}).addWallRect({17, 1}, {20, 5});
            // A live capture permits entry to the comparison room. Its baseline must be read in silence.
            b.addWallRect({1, 1}, {2, 5}).addWallRect({9, 1}, {15, 5}).addWallRect({18, 7}, {23, 10});
            b.addHorizontalWall(11, 9, 11)
                .addHorizontalWall(11, 13, 15)
                .addDoor({"sampling_gate",
                          {{12, 11}},
                          {LogicType::Or, {{"lab_switch", false}, {"monitor_terminal", false}}},
                          DoorStyle::Switch});
            b.addWall({11, 12})
                .addVerticalWall(11, 14, 16)
                .addDoor(
                    {"baseline_gate", {{11, 13}}, mixed("monitor_terminal", "lab_switch"), DoorStyle::Switch});
            b.addPressurePlate({"lab_hold", {27, 11}});
            pulse(b, "lab_switch", {21, 14}, 300);
            vgate(b, 16, 12, "lab_gate", both("lab_hold", "lab_switch"), DoorStyle::PressurePlate);
            terminal(b, "record_terminal", {10, 13});
            terminal(b, "monitor_terminal", {12, 9});
            b.addPressurePlate({"evidence_hold", {13, 14}});
            b.addHorizontalWall(7, 1, 6).addHorizontalWall(7, 8, 15).addDoor({"evidence_gate",
                                                                              {{7, 7}},
                                                                              {LogicType::And,
                                                                               {{"record_terminal", false},
                                                                                {"monitor_terminal", false},
                                                                                {"lab_switch", true},
                                                                                {"evidence_hold", false}}},
                                                                              DoorStyle::Switch});
            LevelRuntimeData r;
            r.objectives.push_back(objective(
                "experiment", "Retrieve experiment logs at the monitoring console.", sig("monitor_terminal")));
            r.objectives.push_back(objective("evidence", "Recover the residual signal at the record console.",
                                             sig("record_terminal")));
            r.events.push_back({"collect_evidence",
                                "Residual cognitive signal recovered.",
                                {LevelCondition::whenSignal(both("record_terminal", "monitor_terminal"))},
                                LevelLifetime::Attempt});
            b.setRuntime(r);
            out.push_back(b.buildValidated());
        }
        return out;
    }
} // namespace LevelDefinitions
