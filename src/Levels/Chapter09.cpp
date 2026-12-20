#include "Levels/LevelBuilder.h"
#include "Levels/LevelDefinitions.h"

#include <initializer_list>
#include <utility>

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

        LogicCondition isolated(const char *a, const char *b){
            return {LogicType::And, {{a, false}, {b, true}}};
        }

        using P = PassageKind;

        struct Route {
                LevelBuilder b;
                LevelRuntimeData r;

                Route(int i, const char *title, Vec2i p, Vec2i q, int slots, std::initializer_list<Floor> rooms)
                    : b(i == 8 ? 10 : 9, i >= 3 && i <= 6 ? 3 : i, title){
                    const std::string cue = i == 8             ? "h08"
                                            : i >= 3 && i <= 6 ? "ch09_03_" + std::string(1, char('a' + i - 3))
                                                               : "ch09_0" + std::to_string(i);
                    b.setDimensions(32, 18, 40)
                        .setSpawn({p.x * 40.f + 4, p.y * 40.f + 4})
                        .setExit(q)
                        .addBoundaryWalls()
                        .setTemporalRules({1200, slots ? slots : 1, slots})
                        .setTransition({cue + "_entry", cue + "_complete"})
                        .setInspectionPolicy(InspectionPolicy::Full)
                        .setEnvironment({EnvironmentTheme::Cold, static_cast<unsigned>(900 + i), 0, {}})
                        .setHints(false, "");
                    layout(b, rooms);
                }

                void lane(const char *id, int x, int y, P kind){
                    b.addPassageGate({id, {{x, y}}, kind});
                }

                void door(const char *id, int x, int y, LogicCondition c){
                    b.addDoor({id, {{x, y}}, c, DoorStyle::Switch});
                }

                void key(const char *id, int x, int y, ActorFilter who = ActorFilter::PlayerOnly,
                         ResetPolicy life = ResetPolicy::ResetOnRewind){
                    b.addSwitch({id, {x, y}, false, 18.f, who, life});
                }

                void pad(const char *id, int x, int y){
                    b.addPressurePlate({id, {x, y}, PlateActorFilter::EchoOnly});
                }

                void record(const char *id, int x, int y, bool keep = false){
                    b.addSwitch({id,
                                 {x, y},
                                 false,
                                 18.f,
                                 ActorFilter::PlayerOnly,
                                 keep ? ResetPolicy::PersistAcrossRewinds : ResetPolicy::ResetOnRewind,
                                 true});
                }

                void hold(const char *id, LogicCondition c){
                    b.addSignalModule({id, c, true});
                }

                void task(const char *id, const char *msg, LogicCondition c){
                    r.objectives.push_back({id, msg, {LevelCondition::whenSignal(c)}, false});
                }

                void carry(const char *id, const char *msg){
                    r.objectives.push_back({"carry", msg, {LevelCondition::retainedSignal(id)}, false});
                }

                void event(const char *id, const char *msg, LogicCondition c){
                    r.events.push_back({id, msg, {LevelCondition::whenSignal(c)}});
                }

                void note(const char *msg, LogicCondition c){
                    r.hints.push_back({msg, {LevelCondition::whenSignal(c)}});
                }

                void zone(const char *msg, int x, int y, int w, int h){
                    r.hints.push_back({msg, {LevelCondition::whenRegion({{x, y}, {w, h}})}});
                }

                LevelData finish(){
                    b.setRuntime(std::move(r));
                    return b.buildValidated();
                }
        };
    } // namespace

    std::vector<LevelData> createChapterNine(){
        std::vector<LevelData> out;
        {
            Route s(1, "Last Timeline", {11, 9}, {27, 3}, 2,
                    {{1, 6, 5, 12},
                     {6, 9, 7, 9},
                     {8, 6, 13, 12},
                     {11, 3, 11, 5},
                     {8, 2, 14, 4},
                     {14, 9, 17, 9},
                     {18, 7, 21, 14},
                     {22, 12, 24, 12},
                     {25, 9, 29, 15},
                     {27, 5, 27, 8},
                     {24, 2, 30, 4}});
            s.record("archive_terminal", 3, 9, true);
            s.pad("rail", 11, 3);
            s.door("perimeter", 15, 9, both("archive_terminal", "rail"));
            s.pad("reserve", 19, 13);
            s.key("bridge", 19, 8);
            s.hold("stable", both("bridge", "reserve"));
            s.door("island", 23, 12, isolated("stable", "bridge"));
            s.key("sign", 27, 12);
            s.door("executive", 27, 6, both("sign", "stable"));
            s.carry("archive_terminal", "Retain the west access log through R.");
            s.task("bus", "Join reserve power to the bridge.", on("stable"));
            s.task("cut", "Disconnect the temporary bridge.", isolated("stable", "bridge"));
            s.task("entry", "Sign at the isolated east station.", on("sign"));
            s.note("Bus stable until rewind. Disconnect the bridge before signing.", both("stable", "bridge"));
            s.note("Reserve is carrying the load. The east desk accepts a live signature.",
                   isolated("stable", "bridge"));
            s.zone("Two replay contacts. Keep the north rail live to reach the reserve.", 8, 6, 6, 7);
            s.zone("West register persists through R. Record a path to the north rail.", 1, 6, 5, 7);
            s.zone("Bridge and reserve together charge the isolated bus until R.", 18, 7, 4, 8);
            out.push_back(s.finish());
        }
        {
            Route s(2, "The Choice", {15, 14}, {15, 2}, 1,
                    {{11, 11, 19, 15},
                     {7, 13, 10, 13},
                     {20, 13, 23, 13},
                     {2, 6, 7, 15},
                     {23, 6, 28, 15},
                     {5, 4, 5, 5},
                     {25, 4, 25, 5},
                     {4, 4, 26, 4},
                     {12, 1, 18, 3}});
            s.record("monitor_terminal", 15, 11, true);
            s.door("west", 9, 13, on("monitor_terminal"));
            s.door("east", 21, 13, on("monitor_terminal"));
            s.key("release", 5, 8, ActorFilter::PlayerOnly, ResetPolicy::PersistAcrossRewinds);
            s.key("sustain", 25, 8, ActorFilter::PlayerOnly, ResetPolicy::PersistAcrossRewinds);
            s.event("core_shutdown", "Release order signed.", both("release", "monitor_terminal"));
            s.event("core_maintain", "Continuity order signed.", both("sustain", "monitor_terminal"));
            const LogicCondition signedOrder{LogicType::Xor, {{"release", false}, {"sustain", false}}};
            s.door("uplink", 15, 3, signedOrder);
            s.task("survey", "Review the core status.", on("monitor_terminal"));
            s.task("order", "Confirm one operation in person.", signedOrder);
            s.note("Signed. Take the north uplink to put the order into effect.", signedOrder);
            s.zone("West releases the loop. East sustains the core. E previews the consequences.", 11, 11, 9,
                   5);
            s.zone("RELEASE / End core control. Check the risk to dependent minds before signing.", 2, 6, 6,
                   10);
            s.zone("SUSTAIN / Keep the core running. Check the risk to the trapped crew.", 23, 6, 6, 10);
            out.push_back(s.finish());
        }
        return out;
    }

    std::vector<LevelData> createLastOperations(){
        std::vector<LevelData> out;
        {
            Route s(3, "Chrono Heist", {5, 8}, {27, 13}, 1,
                    {{2, 3, 8, 13},
                     {9, 8, 12, 8},
                     {13, 3, 18, 11},
                     {16, 12, 16, 14},
                     {13, 14, 21, 14},
                     {22, 12, 24, 12},
                     {21, 10, 21, 14},
                     {25, 9, 29, 15}});
            s.pad("air", 5, 4);
            s.key("vent", 5, 11);
            s.door("ward", 10, 8, both("air", "vent"));
            s.key("muster", 16, 5);
            s.hold("shelter", both("muster", "air"));
            s.door("bulkhead", 16, 12, on("shelter"));
            s.key("cut", 21, 14);
            s.door("drain", 23, 12, both("shelter", "cut"));
            s.task("life", "Vent the ward on backup air.", both("vent", "air"));
            s.task("crew", "Verify the shelter manifest.", on("shelter"));
            s.task("stop", "Cut the core feed from shelter.", both("shelter", "cut"));
            s.event("ward_clear", "Crew in refuge. Local air online.", on("shelter"));
            s.zone("A replay can run the air pump. Open the vent for the ward.", 2, 3, 7, 11);
            s.zone("Verify everyone is inside the refuge before cutting the feed.", 13, 3, 6, 9);
            out.push_back(s.finish());
        }
        {
            Route s(4, "Chrono Heist", {15, 13}, {15, 3}, 2,
                    {{3, 11, 27, 15},
                     {3, 4, 7, 10},
                     {23, 4, 27, 10},
                     {13, 7, 17, 9},
                     {15, 5, 15, 6},
                     {11, 2, 19, 4},
                     {15, 10, 15, 10}});
            s.pad("primary", 5, 6);
            s.pad("standby", 25, 6);
            s.door("balance", 15, 10, both("primary", "standby"));
            s.key("accept", 15, 8);
            s.hold("guardian", both("accept", "standby"));
            s.door("succession", 15, 5, isolated("guardian", "accept"));
            s.task("pair", "Stabilize both processing banks.", both("primary", "standby"));
            s.task("hand", "Accept custody on the center bus.", on("guardian"));
            s.task("free", "Release the manual override.", isolated("guardian", "accept"));
            s.zone("The west and east banks must run together throughout the transfer.", 3, 11, 25, 5);
            s.note("Custody latched. Drop the override to let the automatic controller take over.",
                   both("accept", "guardian"));
            out.push_back(s.finish());
        }
        {
            Route s(5, "Chrono Heist", {15, 9}, {27, 4}, 1,
                    {{2, 3, 7, 13},
                     {8, 9, 11, 9},
                     {12, 6, 18, 12},
                     {15, 13, 15, 14},
                     {13, 14, 21, 14},
                     {22, 9, 29, 15},
                     {27, 6, 27, 8},
                     {24, 2, 29, 5}});
            s.pad("cell", 15, 6);
            s.key("tie", 13, 9);
            s.door("feeder", 9, 9, both("tie", "cell"));
            s.key("egress", 4, 9);
            s.hold("outside", both("egress", "cell"));
            s.door("break", 15, 13, isolated("outside", "tie"));
            s.lane("inside", 20, 14, P::Right);
            s.key("seal", 27, 11);
            s.door("chamber", 27, 7, both("seal", "outside"));
            s.task("load", "Connect local power to the ward.", both("tie", "cell"));
            s.task("airlock", "Open the west evacuation route.", on("outside"));
            s.task("divide", "Disconnect the outside feeder.", isolated("outside", "tie"));
            s.task("stay", "Seal the core from inside.", on("seal"));
            s.zone("Tie the ward to local power. Break that link only after evacuation.", 12, 6, 7, 7);
            s.note("External route clear. Return to the tie before entering the cell.", both("outside", "tie"));
            out.push_back(s.finish());
        }
        {
            Route s(6, "Chrono Heist", {6, 12}, {27, 14}, 1,
                    {{2, 2, 9, 5},
                     {6, 6, 6, 8},
                     {2, 9, 9, 15},
                     {10, 12, 13, 12},
                     {14, 9, 18, 15},
                     {16, 5, 16, 8},
                     {13, 2, 20, 4},
                     {21, 3, 23, 3},
                     {27, 7, 27, 12},
                     {24, 13, 29, 16},
                     {24, 2, 29, 6}});
            s.key("battery", 6, 3, ActorFilter::PlayerOnly, ResetPolicy::PersistAcrossRewinds);
            s.pad("host", 3, 12);
            s.door("power", 11, 12, both("battery", "host"));
            s.key("copy", 16, 12);
            s.hold("verified", both("host", "copy"));
            s.door("detached", 16, 7, isolated("verified", "copy"));
            s.key("evac", 16, 3);
            s.door("delegate", 22, 3, both("evac", "verified"));
            s.key("consent", 27, 4);
            s.hold("choice", both("evac", "consent"));
            s.event("directive_review", "Protection directive amended.", on("choice"));
            s.door("release", 27, 8, on("choice"));
            s.key("yield", 27, 11);
            s.door("last", 27, 12, both("yield", "choice"));
            s.carry("battery", "Retain external power through R.");
            s.task("transfer", "Copy verified minds to the host.", on("verified"));
            s.task("free", "Detach the copy link and evacuate.", on("evac"));
            s.task("change", "Authorize individual consent.", on("choice"));
            s.task("end", "Surrender temporal control.", on("yield"));
            s.zone("Battery power persists through R. The host needs a replay on its load contact.", 2, 9, 8,
                   7);
            s.note("Verified host online. Disconnect the copy link to isolate the external supply.",
                   both("verified", "copy"));
            s.zone("The crew can take the independent route. Confirm evacuation before amending policy.", 13, 2,
                   8, 3);
            out.push_back(s.finish());
        }
        return out;
    }

    LevelData createEpilogue(){
        {
            Route s(8, "00:00", {4, 8}, {27, 8}, 0, {{1, 1, 15, 16}, {16, 8, 16, 8}, {17, 1, 30, 16}});
            s.key("dawn", 9, 4);
            s.event("trace_dawn", "Local trace recovered.", on("dawn"));
            s.key("guide", 9, 13);
            s.event("trace_guide", "Local trace recovered.", on("guide"));
            s.key("radio", 23, 4);
            s.event("trace_radio", "Local trace recovered.", on("radio"));
            s.key("sky", 23, 13);
            s.event("trace_sky", "Local trace recovered.", on("sky"));
            s.zone("No assignment. E recalls a trace. Leave through the open passage at any time.", 1, 1, 30,
                   16);
            return s.finish();
        }
    }
} // namespace LevelDefinitions
