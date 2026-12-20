#include "Levels/LevelBuilder.h"
#include "Levels/LevelDefinitions.h"

#include <initializer_list>

namespace LevelDefinitions {
    namespace {
        using chrono::Vec2i;

        LogicCondition on(const char *id){
            return {LogicType::Direct, {{id, false}}};
        }

        LogicCondition both(const char *a, const char *b){
            return {LogicType::And, {{a, false}, {b, false}}};
        }

        LogicCondition alone(const char *live, const char *quiet){
            return {LogicType::And, {{live, false}, {quiet, true}}};
        }

        LevelObjective proof(const char *id, const char *label, const char *key){
            return {id, label, {LevelCondition::retainedSignal(key)}, false};
        }

        // Rooms and connecting corridors are authored as floor rectangles.
        struct Floor {
                int x1, y1, x2, y2;
        };

        void layout(LevelBuilder &b, std::initializer_list<Floor> rooms){
            for (int y = 1; y < 17; ++y)
                for (int x = 1; x < 31; ++x){
                    bool open = false;
                    for (auto r : rooms)
                        if (x >= r.x1 && x <= r.x2 && y >= r.y1 && y <= r.y2)
                            open = true;
                    if (!open)
                        b.addWall({x, y});
                }
        }

        void door(LevelBuilder &b, int x, int y, const char *id, LogicCondition c){
            b.addDoor({id, {{x, y}}, std::move(c), DoorStyle::Switch});
        }

        void plate(LevelBuilder &b, const char *id, Vec2i p){
            b.addPressurePlate({id, p, ActorFilter::EchoOnly});
        }

        void relay(LevelBuilder &b, const char *id, Vec2i p){
            b.addSwitch({id, p, false, 18.f, ActorFilter::PlayerOnly, ResetPolicy::PersistAcrossRewinds});
        }

        void pulse(LevelBuilder &b, const char *id, Vec2i p, int ticks){
            b.addTimedSwitch({id, p, ticks, false, 18.f, ActorFilter::AnyActor, ResetPolicy::ResetOnRewind});
        }

        void terminal(LevelBuilder &b, const char *id, Vec2i p){
            b.addSwitch({id, p, false, 18.f, ActorFilter::PlayerOnly, ResetPolicy::ResetOnRewind, true});
        }

        LevelObjective task(const char *id, const char *text, LogicCondition c){
            return {id, text, {LevelCondition::whenSignal(std::move(c))}, false};
        }

        LevelBuilder room(int c, int i, const char *name, Vec2i spawn, Vec2i exit, int ticks, int echoes,
                          int rewinds){
            const auto cue = c == 10 ? std::string("h03") : "ch03_0" + std::to_string(i);
            return LevelBuilder(c, i, name)
                .setDimensions(32, 18, 40)
                .setSpawn({spawn.x * 40.f + 4, spawn.y * 40.f + 4})
                .setExit(exit)
                .addBoundaryWalls()
                .setTemporalRules({ticks, echoes, rewinds})
                .setTransition({cue + "_entry", cue + "_complete"})
                .setEnvironment({EnvironmentTheme::Cold, static_cast<unsigned>(300 + i), 0, {}})
                .setHints(false, "");
        }
    } // namespace

    std::vector<LevelData> createChapterThree(){
        std::vector<LevelData> out;
        // Calibration hub: second recording must enter the first recording's wing.
        {
            auto b = room(3, 1, "Time Budget", {5, 8}, {27, 8}, 1200, 2, 2);
            layout(b, {{2, 5, 10, 11},
                       {4, 2, 6, 4},
                       {11, 8, 11, 8},
                       {12, 5, 17, 11},
                       {14, 12, 14, 12},
                       {12, 13, 17, 15},
                       {18, 8, 18, 8},
                       {19, 7, 23, 9},
                       {23, 5, 29, 11},
                       {20, 10, 22, 11}});
            plate(b, "budget_a", {5, 2});
            door(b, 11, 8, "budget_access", on("budget_a"));
            plate(b, "budget_b", {14, 14});
            door(b, 18, 8, "budget_gate", alone("budget_b", "budget_a"));
            terminal(b, "monitor_terminal", {24, 6});
            LevelRuntimeData r;
            r.objectives.push_back(
                task("budget", "Recover the local time-budget report.", on("monitor_terminal")));
            b.setRuntime(r);
            out.push_back(b.buildValidated());
        }
        // Northern relay route and southern transit route; one recording supplies both windows.
        {
            auto b = room(3, 2, "A Few Seconds", {5, 8}, {28, 13}, 1200, 1, 1);
            layout(b, {{2, 6, 9, 10},
                       {5, 2, 5, 5},
                       {3, 2, 11, 4},
                       {12, 3, 19, 3},
                       {20, 2, 25, 4},
                       {10, 8, 10, 8},
                       {11, 7, 16, 10},
                       {16, 11, 16, 11},
                       {13, 12, 19, 15},
                       {20, 13, 20, 13},
                       {21, 11, 29, 15}});
            pulse(b, "window_relay", {10, 3}, 240);
            pulse(b, "window_second", {23, 3}, 210);
            door(b, 10, 8, "window_gate", on("window_relay"));
            door(b, 20, 13, "window_exit_gate", alone("window_second", "window_relay"));
            terminal(b, "monitor_terminal", {26, 13});
            LevelRuntimeData r;
            r.objectives.push_back(
                task("window", "Recover the timing experiment report.", on("monitor_terminal")));
            b.setRuntime(r);
            out.push_back(b.buildValidated());
        }
        // Three wings: persistent authorizations are accumulated before final deployment.
        {
            auto b = room(3, 3, "Permanent Trace", {15, 8}, {27, 13}, 1200, 1, 2);
            layout(b, {{12, 6, 18, 10},
                       {11, 8, 11, 8},
                       {3, 6, 10, 10},
                       {6, 3, 6, 5},
                       {3, 2, 9, 3},
                       {15, 5, 15, 5},
                       {12, 2, 20, 4},
                       {19, 8, 19, 8},
                       {20, 7, 25, 10},
                       {25, 11, 25, 11},
                       {23, 12, 29, 15}});
            pulse(b, "trace_window", {13, 8}, 110);
            door(b, 11, 8, "trace_access", alone("trace_window", "retained_relay"));
            relay(b, "retained_relay", {6, 3});
            door(b, 15, 5, "trace_upper", alone("retained_relay", "retained_second"));
            relay(b, "retained_second", {18, 3});
            door(b, 19, 8, "trace_exit", both("retained_relay", "retained_second"));
            terminal(b, "record_terminal", {25, 13});
            LevelRuntimeData r;
            r.objectives.push_back(proof("trace_a", "Carry the west seal across a rewind.", "retained_relay"));
            r.objectives.push_back(
                proof("trace_b", "Carry the north seal across a rewind.", "retained_second"));
            r.objectives.push_back(task("trace", "Recover the retained-state record.", on("record_terminal")));
            b.setRuntime(r);
            out.push_back(b.buildValidated());
        }
        // Personnel wing: outward route and return via the security shortcut.
        {
            auto b = room(3, 4, "Familiar Face", {5, 13}, {3, 13}, 1200, 2, 2);
            layout(b, {{2, 11, 9, 15},
                       {5, 7, 5, 10},
                       {3, 4, 8, 7},
                       {9, 5, 9, 5},
                       {10, 3, 16, 7},
                       {16, 8, 16, 8},
                       {13, 9, 19, 13},
                       {20, 11, 20, 11},
                       {21, 9, 29, 15},
                       {25, 8, 25, 8},
                       {22, 5, 29, 7},
                       {26, 3, 29, 4},
                       {21, 5, 21, 5},
                       {17, 5, 20, 5}});
            plate(b, "personnel_hold", {5, 5});
            door(b, 9, 5, "personnel_access", on("personnel_hold"));
            relay(b, "personnel_relay", {13, 4});
            door(b, 16, 8, "personnel_lower", alone("personnel_relay", "monitor_terminal"));
            plate(b, "personnel_second", {16, 12});
            door(b, 20, 11, "personnel_gate",
                 {LogicType::And,
                  {{"personnel_relay", false}, {"personnel_second", false}, {"monitor_terminal", true}}});
            terminal(b, "monitor_terminal", {26, 12});
            terminal(b, "maintenance_terminal", {27, 4});
            door(b, 25, 8, "personnel_return", on("monitor_terminal"));
            door(b, 21, 5, "personnel_shortcut", on("monitor_terminal"));
            LevelRuntimeData r;
            r.objectives.push_back(task("personnel",
                                        "Recover the personnel database entry and return to extraction.",
                                        on("monitor_terminal")));
            r.events.push_back({"discover_h03",
                                "Private research index located.",
                                {LevelCondition::whenSignal(on("maintenance_terminal"))},
                                LevelLifetime::Attempt});
            b.setRuntime(r);
            out.push_back(b.buildValidated());
        }
        // An Echo services two relays, while a second recording holds the isolation line.
        {
            auto b = room(3, 5, "Residual Signal", {15, 13}, {15, 2}, 1200, 2, 2);
            layout(b, {{11, 11, 19, 15},
                       {10, 13, 10, 13},
                       {3, 10, 9, 15},
                       {5, 7, 5, 9},
                       {3, 3, 9, 7},
                       {10, 5, 10, 5},
                       {11, 5, 19, 5},
                       {14, 4, 18, 7},
                       {15, 8, 15, 10},
                       {20, 13, 20, 13},
                       {21, 10, 29, 15},
                       {25, 7, 25, 9},
                       {21, 3, 29, 7},
                       {20, 5, 20, 5},
                       {15, 3, 15, 3},
                       {12, 1, 18, 2}});
            plate(b, "residual_hold", {5, 5});
            pulse(b, "residual_pulse", {25, 12}, 180);
            pulse(b, "residual_second", {25, 5}, 210);
            door(b, 10, 5, "residual_left_seal", both("residual_hold", "residual_pulse"));
            door(b, 20, 5, "residual_right_seal", both("residual_hold", "residual_pulse"));
            door(b, 15, 10, "residual_access", both("residual_hold", "residual_pulse"));
            door(b, 15, 3, "residual_gate",
                 {LogicType::And,
                  {{"residual_hold", false},
                   {"residual_second", false},
                   {"residual_pulse", true},
                   {"monitor_terminal", false}}});
            terminal(b, "monitor_terminal", {17, 5});
            LevelRuntimeData r;
            r.objectives.push_back(
                task("residual", "Recover the residual cognitive reading.", on("monitor_terminal")));
            b.setRuntime(r);
            out.push_back(b.buildValidated());
        }
        // Subject archive: establish two independent authorizations, then retrieve both files.
        {
            auto b = room(3, 6, "Subject Record", {4, 13}, {27, 3}, 1200, 2, 2);
            layout(b, {{2, 10, 8, 15},
                       {4, 6, 4, 9},
                       {2, 3, 8, 6},
                       {9, 5, 9, 5},
                       {10, 3, 17, 7},
                       {14, 8, 14, 10},
                       {11, 11, 17, 15},
                       {18, 13, 18, 13},
                       {19, 12, 25, 14},
                       {24, 10, 29, 15},
                       {25, 7, 25, 9},
                       {21, 3, 29, 6}});
            plate(b, "subject_hold", {4, 4});
            door(b, 9, 5, "subject_access", on("subject_hold"));
            relay(b, "subject_relay", {14, 4});
            terminal(b, "monitor_terminal", {16, 5});
            plate(b, "subject_second", {14, 13});
            door(b, 18, 13, "subject_lower", both("subject_relay", "subject_second"));
            door(b, 25, 7, "subject_gate",
                 {LogicType::And,
                  {{"subject_hold", false}, {"subject_second", false}, {"monitor_terminal", false}}});
            terminal(b, "record_terminal", {27, 4});
            LevelRuntimeData r;
            r.objectives.push_back(proof("seal", "Carry the archive seal across a rewind.", "subject_relay"));
            r.objectives.push_back(task("index", "Recover the subject index.", on("monitor_terminal")));
            r.objectives.push_back(
                task("subject", "Recover the archived subject record.", on("record_terminal")));
            b.setRuntime(r);
            out.push_back(b.buildValidated());
        }
        // Private office: recover notes through a service loop and return via archive shortcut.
        {
            auto b = room(10, 3, "Eileen's Room", {26, 13}, {28, 13}, 1200, 1, 2);
            layout(b, {{22, 10, 29, 15},
                       {26, 6, 26, 9},
                       {22, 3, 29, 6},
                       {21, 5, 21, 5},
                       {13, 3, 20, 7},
                       {16, 8, 16, 8},
                       {14, 9, 18, 11},
                       {12, 12, 20, 14},
                       {11, 12, 11, 12},
                       {3, 9, 10, 15},
                       {6, 6, 6, 8},
                       {3, 2, 10, 6},
                       {11, 4, 11, 4},
                       {12, 4, 12, 4}});
            plate(b, "private_hold", {26, 4});
            door(b, 21, 5, "private_access", on("private_hold"));
            relay(b, "private_relay", {16, 5});
            door(b, 16, 8, "private_gate", alone("private_relay", "record_terminal"));
            door(b, 11, 12, "private_notes_gate", alone("private_relay", "record_terminal"));
            terminal(b, "record_terminal", {6, 11});
            door(b, 11, 4, "private_shortcut", on("record_terminal"));
            LevelRuntimeData r;
            r.objectives.push_back(
                proof("diary_key", "Retain the desk key through a rewind.", "private_relay"));
            r.objectives.push_back(task("notes", "Recover the private research notes and return to extraction.",
                                        on("record_terminal")));
            b.setRuntime(r);
            out.push_back(b.buildValidated());
        }
        return out;
    }
} // namespace LevelDefinitions
