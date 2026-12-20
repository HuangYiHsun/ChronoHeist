#include "Levels/LevelBuilder.h"
#include "Levels/LevelDefinitions.h"
#include "Levels/StationScenery.h"

#include <initializer_list>
#include <stdexcept>

namespace LevelDefinitions {
    namespace {
        using chrono::Vec2i;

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

        LogicCondition on(const char *a){
            return {LogicType::Direct, {{a, false}}};
        }

        LogicCondition both(const char *a, const char *b){
            return {LogicType::And, {{a, false}, {b, false}}};
        }

        LogicCondition mixed(const char *a, const char *b){
            return {LogicType::And, {{a, false}, {b, true}}};
        }

        void echo(LevelBuilder &b, const char *id, Vec2i p){
            b.addSwitch({id, p, false, 18.f, ActorFilter::EchoOnly});
        }

        void pulse(LevelBuilder &b, const char *id, Vec2i p, int ticks){
            b.addTimedSwitch({id, p, ticks, false, 18.f, ActorFilter::EchoOnly, ResetPolicy::ResetOnRewind});
        }

        void relay(LevelBuilder &b, const char *id, Vec2i p){
            b.addSwitch({id, p, false, 18.f, ActorFilter::PlayerOnly});
        }

        void terminal(LevelBuilder &b, const char *id, Vec2i p){
            b.addSwitch({id, p, false, 18.f, ActorFilter::PlayerOnly, ResetPolicy::ResetOnRewind, true});
        }

        void gate(LevelBuilder &b, Vec2i p, const char *id, LogicCondition c){
            b.addDoor({id, {p}, std::move(c), DoorStyle::Switch});
        }

        void beam(LevelBuilder &b, Vec2i p, const char *id, LogicCondition c){
            b.addLaserBarrier({id, {p}, LaserMode::SignalControlled, std::move(c)});
        }

        void cycle(LevelBuilder &b, Vec2i p, const char *id, int phase = 0){
            b.addLaserBarrier({id, {p}, LaserMode::Periodic, {}, 120, 240, phase});
        }

        LevelCondition sig(const char *id){
            return LevelCondition::whenSignal(on(id));
        }

        LevelObjective task(const char *id, const char *text, LogicCondition c){
            return {id, text, {LevelCondition::whenSignal(std::move(c))}, false};
        }

        LevelBuilder room(int c, int i, const char *name, Vec2i spawn, Vec2i exit, int echoes, int rewinds){
            auto cue = c == 10 ? std::string("h05") : "ch04_0" + std::to_string(i);
            return LevelBuilder(c, i, name)
                .setDimensions(32, 18, 40)
                .setSpawn({spawn.x * 40.f + 4, spawn.y * 40.f + 4})
                .setExit(exit)
                .addBoundaryWalls()
                .setTemporalRules({1200, echoes, rewinds})
                .setTransition({cue + "_entry", cue + "_complete"})
                .setEnvironment({EnvironmentTheme::Warm, static_cast<unsigned>(400 + i), 0, {}})
                .setHints(false, "");
        }

        void finish(std::vector<LevelData> &out, LevelBuilder &b, LevelRuntimeData r){
            b.setRuntime(std::move(r));
            auto l = b.buildValidated();
            for (const auto &f : chrono::chapterScenery(l.chapter, l.id))
                if (!chrono::stationFixtureFits(l, f))
                    throw std::logic_error(std::string("CH4 fixture overlaps floor: ") + std::string(f.asset));
            out.push_back(std::move(l));
        }
    } // namespace

    std::vector<LevelData> createChapterFour(){
        std::vector<LevelData> out;
        {
            // Live intake and replay credentials must change hands before transfer expires.
            auto b = room(4, 1, "Restricted Access", {4, 10}, {26, 13}, 1, 1);
            layout(b, {{2, 7, 8, 14},
                       {3, 3, 5, 6},
                       {5, 3, 12, 4},
                       {9, 10, 12, 10},
                       {12, 8, 17, 14},
                       {15, 3, 17, 7},
                       {18, 4, 22, 4},
                       {22, 2, 29, 6},
                       {25, 7, 25, 10},
                       {22, 11, 29, 15}});
            echo(b, "echo_credential", {4, 3});
            pulse(b, "transfer", {12, 3}, 220);
            relay(b, "body_credential", {14, 13});
            gate(b, {10, 10}, "credential_gate", on("echo_credential"));
            b.addDoor({"inner_gate",
                       {{15, 6}, {16, 6}, {17, 6}},
                       mixed("body_credential", "echo_credential"),
                       DoorStyle::Switch});
            gate(b, {20, 4}, "transfer_gate", both("body_credential", "transfer"));
            terminal(b, "record_terminal", {25, 4});
            LevelRuntimeData r;
            r.objectives.push_back(
                task("body_credential_check", "Validate the live intake signature.", on("body_credential")));
            r.objectives.push_back(
                task("manifest", "Read the intake manifest at Records.", on("record_terminal")));
            finish(out, b, r);
        }
        {
            // The central scanner has an independent clock between the two remote shunts.
            auto b = room(4, 2, "Hazard Zone", {5, 5}, {27, 12}, 1, 1);
            layout(b, {{2, 2, 9, 7},
                       {4, 8, 4, 14},
                       {2, 12, 12, 15},
                       {10, 5, 16, 5},
                       {14, 2, 19, 7},
                       {16, 8, 16, 13},
                       {14, 11, 19, 15},
                       {20, 12, 23, 12},
                       {23, 10, 29, 15}});
            pulse(b, "safety_hold", {4, 12}, 180);
            pulse(b, "flush", {12, 14}, 230);
            relay(b, "beam_bypass", {8, 5});
            beam(b, {11, 5}, "safety_beam", both("safety_hold", "beam_bypass"));
            cycle(b, {16, 9}, "cycle_beam", 30);
            relay(b, "vent", {18, 12});
            beam(b, {21, 12}, "purge_beam", both("flush", "vent"));
            terminal(b, "record_terminal", {26, 14});
            LevelRuntimeData r;
            r.objectives.push_back(task("vent_check", "Stabilize the purge vents.", on("vent")));
            r.objectives.push_back(task("hazard", "Download the safety incident log.", on("record_terminal")));
            finish(out, b, r);
        }
        {
            // Live power lets the recording reach the transmitter. Receiving needs radio silence.
            auto b = room(4, 3, "Survivor", {15, 12}, {27, 4}, 1, 1);
            layout(b, {{11, 10, 18, 15},
                       {4, 12, 10, 12},
                       {2, 8, 7, 14},
                       {5, 4, 5, 7},
                       {3, 2, 9, 5},
                       {15, 4, 15, 9},
                       {12, 2, 18, 5},
                       {19, 4, 23, 4},
                       {23, 2, 29, 6},
                       {19, 13, 26, 13},
                       {24, 10, 29, 15}});
            relay(b, "body_bypass", {26, 13});
            gate(b, {9, 12}, "uplink_power", on("body_bypass"));
            echo(b, "echo_call", {5, 3});
            gate(b, {15, 8}, "comms_gate", both("echo_call", "body_bypass"));
            relay(b, "receiver", {13, 4});
            beam(b, {21, 4}, "comms_beam", mixed("receiver", "echo_call"));
            terminal(b, "monitor_terminal", {25, 4});
            LevelRuntimeData r;
            r.objectives.push_back(task("receiver_check", "Bring the receiver online.", on("receiver")));
            r.objectives.push_back(
                task("contact", "Answer the call at the triage monitor.", on("monitor_terminal")));
            r.events.push_back({"survivor_contact", "Medical channel established.", {sig("monitor_terminal")}});
            finish(out, b, r);
        }
        {
            // Pump priming needs both lines. Release startup pressure for the ward controller.
            auto b = room(4, 4, "Life Support", {14, 8}, {27, 14}, 2, 2);
            layout(b, {{11, 6, 17, 10},
                       {3, 8, 10, 8},
                       {2, 6, 6, 10},
                       {4, 2, 4, 5},
                       {2, 2, 8, 4},
                       {14, 2, 14, 5},
                       {12, 2, 19, 4},
                       {18, 8, 27, 8},
                       {24, 3, 29, 9},
                       {14, 11, 14, 14},
                       {12, 13, 19, 15},
                       {20, 14, 26, 14},
                       {25, 12, 29, 15}});
            echo(b, "oxygen_hold", {4, 3});
            gate(b, {14, 5}, "pump_gate", on("oxygen_hold"));
            echo(b, "coolant_hold", {17, 3});
            gate(b, {20, 8}, "prime_gate", both("oxygen_hold", "coolant_hold"));
            relay(b, "pressure", {26, 5});
            beam(b, {14, 12}, "life_beam", mixed("pressure", "oxygen_hold"));
            terminal(b, "record_terminal", {16, 14});
            gate(b, {22, 14}, "ward_gate", both("record_terminal", "coolant_hold"));
            LevelRuntimeData r;
            r.objectives.push_back(
                task("pressure_check", "Prime the ward pressure regulator.", on("pressure")));
            r.objectives.push_back(task("support", "Confirm flow at the ward console.", on("record_terminal")));
            finish(out, b, r);
        }
        {
            // Reading the bedside ledger arms the archive recording. The live operator takes the lower return.
            auto b = room(4, 5, "Human Priority", {4, 8}, {15, 8}, 2, 2);
            layout(b, {{2, 5, 6, 11},
                       {4, 3, 4, 4},
                       {4, 2, 16, 3},
                       {13, 2, 18, 5},
                       {4, 12, 4, 14},
                       {3, 13, 10, 15},
                       {11, 14, 26, 14},
                       {24, 11, 29, 15},
                       {26, 4, 26, 10},
                       {23, 2, 29, 5},
                       {19, 4, 22, 4},
                       {15, 6, 15, 9},
                       {13, 8, 18, 10}});
            echo(b, "ward_hold", {8, 14});
            gate(b, {10, 2}, "ward_records", on("ward_hold"));
            gate(b, {10, 3}, "ward_records_lower", on("ward_hold"));
            terminal(b, "monitor_terminal", {15, 4});
            gate(b, {20, 4}, "reader_access", on("monitor_terminal"));
            pulse(b, "archive_relay", {26, 4}, 300);
            beam(b, {13, 14}, "archive_beam", on("archive_relay"));
            terminal(b, "record_terminal", {26, 13});
            gate(b, {26, 8}, "return_gate", on("record_terminal"));
            gate(b, {15, 7}, "review_gate", both("monitor_terminal", "record_terminal"));
            LevelRuntimeData r;
            r.objectives.push_back(task("ward", "Read the physical-survivor ledger.", on("monitor_terminal")));
            r.objectives.push_back(
                task("archive", "Read the preservation-system ledger.", on("record_terminal")));
            finish(out, b, r);
        }
        {
            // Startup current protects the crossing but prevents permanent bus assignment.
            auto b = room(4, 6, "Divided Loyalties", {15, 13}, {27, 5}, 2, 2);
            layout(b, {{11, 11, 19, 15},
                       {4, 13, 10, 13},
                       {2, 10, 6, 15},
                       {4, 4, 4, 9},
                       {2, 2, 8, 5},
                       {15, 4, 15, 10},
                       {12, 2, 18, 5},
                       {20, 13, 26, 13},
                       {24, 10, 29, 15},
                       {26, 5, 26, 9},
                       {23, 2, 29, 6},
                       {19, 4, 22, 4},
                       {20, 2, 21, 3}});
            pulse(b, "junction_hold", {4, 4}, 260);
            gate(b, {15, 8}, "junction_access", on("junction_hold"));
            echo(b, "echo_junction", {15, 4});
            gate(b, {19, 4}, "maintenance_lock", on("record_terminal"));
            gate(b, {22, 4}, "workshop_lock", on("record_terminal"));
            relay(b, "ground", {18, 13});
            beam(b, {22, 13}, "junction_beam",
                 {LogicType::And, {{"echo_junction", false}, {"ground", false}, {"junction_hold", false}}});
            relay(b, "load", {26, 13});
            gate(b, {26, 8}, "bus_gate", mixed("load", "junction_hold"));
            terminal(b, "record_terminal", {24, 5});
            terminal(b, "maintenance_terminal", {20, 2});
            LevelRuntimeData r;
            r.objectives.push_back(task("load_check", "Bring the emergency bus under load.", on("load")));
            r.objectives.push_back(
                task("junction", "Set priority at the junction console.", on("record_terminal")));
            r.events.push_back({"energy_choice", "Emergency power routing ready.", {sig("record_terminal")}});
            r.events.push_back(
                {"discover_h05", "Isolation workshop coordinates recovered.", {sig("maintenance_terminal")}});
            finish(out, b, r);
        }
        {
            // Prove the independent supply under load before releasing either service exit.
            auto b = room(10, 5, "Isolation Chamber", {5, 13}, {5, 4}, 2, 2);
            layout(b, {{2, 11, 9, 15},
                       {10, 13, 16, 13},
                       {13, 10, 19, 15},
                       {16, 4, 16, 9},
                       {13, 2, 19, 5},
                       {20, 12, 26, 12},
                       {24, 12, 29, 15},
                       {26, 11, 26, 11},
                       {24, 9, 29, 10},
                       {26, 4, 26, 8},
                       {23, 2, 29, 5},
                       {20, 4, 22, 4},
                       {6, 4, 12, 4},
                       {2, 2, 8, 6},
                       {5, 7, 5, 10}});
            echo(b, "isolation_hold", {8, 13});
            // Once the independent load is proven the service circuit can carry the return trip.
            const LogicCondition service{LogicType::Or, {{"isolation_hold", false}, {"test_load", false}}};
            gate(b, {11, 13}, "hardware_access", service);
            echo(b, "echo_isolation", {26, 14});
            gate(b, {16, 8}, "proof_gate", both("isolation_hold", "echo_isolation"));
            relay(b, "body_isolation", {16, 4});
            beam(b, {21, 4}, "hardware_beam", mixed("body_isolation", "isolation_hold"));
            gate(b, {26, 8}, "access_lock", on("record_terminal"));
            relay(b, "test_load", {28, 10});
            gate(b, {26, 11}, "load_lock", on("record_terminal"));
            b.addLaserBarrier({"isolation_cycle", {{26, 7}}, LaserMode::Periodic, {}, 80, 180, 60});
            gate(b, {22, 12}, "return_lock", service);
            terminal(b, "record_terminal", {24, 4});
            gate(b, {10, 4}, "seal_gate", mixed("test_load", "echo_isolation"));
            gate(b, {5, 9}, "service_lock", mixed("test_load", "echo_isolation"));
            LevelRuntimeData r;
            r.objectives.push_back(
                task("isolation", "Recover the isolation schematic.", on("record_terminal")));
            r.objectives.push_back(task("proof", "Verify the independent test load.", on("test_load")));
            r.events.push_back({"collect_evidence",
                                "Hardware isolation procedure verified.",
                                {sig("record_terminal"), sig("test_load")}});
            finish(out, b, r);
        }
        return out;
    }
} // namespace LevelDefinitions
