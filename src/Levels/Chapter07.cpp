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
                    : b(7, i, title){
                    const std::string cue = "ch07_0" + std::to_string(i);
                    b.setDimensions(32, 18, 40)
                        .setSpawn({p.x * 40.f + 4, p.y * 40.f + 4})
                        .setExit(q)
                        .addBoundaryWalls()
                        .setTemporalRules({1200, slots, slots})
                        .setTransition({cue + "_entry", cue + "_complete"})
                        .setInspectionPolicy(InspectionPolicy::Full)
                        .setEnvironment({EnvironmentTheme::Cold, static_cast<unsigned>(700 + i), 0, {}})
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

    std::vector<LevelData> createChapterSeven(){
        std::vector<LevelData> out;
        {
            Route s(1, "Point of No Return", {5, 5}, {4, 12}, 1,
                    {{2, 2, 9, 8},
                     {10, 5, 20, 5},
                     {21, 2, 29, 8},
                     {26, 9, 26, 12},
                     {20, 13, 29, 15},
                     {9, 14, 19, 14},
                     {2, 11, 8, 15}});
            s.key("prime", 8, 3);
            s.key("reverse", 3, 7, ActorFilter::EchoOnly);
            s.lane("inlet", 11, 5, P::Right);
            s.door("outer", 16, 5, isolated("prime", "reverse"));
            s.record("monitor_terminal", 24, 4);
            s.lane("drop", 26, 10, P::Down);
            s.lane("return", 17, 14, P::Left);
            s.door("release", 12, 14, both("monitor_terminal", "reverse"));
            s.task("log", "Read the isolation log.", on("monitor_terminal"));
            s.task("route", "Reverse the return circuit.", both("reverse", "prime"));
            s.r.hints.push_back({"Inlet sealed behind you. Restart to prepare the west controls first.",
                                 {LevelCondition::whenRegion({{12, 5}, {4, 1}}),
                                  LevelCondition::whenSignal({LogicType::Direct, {{"prime", true}}})}});
            s.r.hints.push_back(
                {"Return selected too soon. Restart and allow more time for entry.",
                 {LevelCondition::whenRegion({{2, 2}, {14, 7}}), LevelCondition::whenSignal(on("reverse"))}});
            s.note("Return selected. The north lock cannot admit another crossing this loop.", on("reverse"));
            s.note("Entry primed. The west recorder controls the return circuit.", on("prime"));
            s.zone("Prime before crossing. Only a replay can reverse the circuit from here.", 2, 2, 14, 7);
            out.push_back(s.finish());
        }
        {
            Route s(2, "Separation", {4, 5}, {28, 11}, 1,
                    {{2, 2, 6, 8},
                     {7, 5, 24, 5},
                     {19, 2, 24, 7},
                     {4, 9, 4, 12},
                     {2, 12, 6, 15},
                     {7, 13, 10, 13},
                     {11, 10, 16, 15},
                     {17, 12, 23, 12},
                     {24, 9, 29, 15}});
            s.lane("copy", 9, 5, P::EchoOnly);
            s.door("bridge", 15, 5, on("feed"));
            s.pad("dock", 24, 5);
            s.lane("live", 8, 13, P::PlayerOnly);
            s.key("feed", 13, 13);
            s.hold("docked", both("feed", "dock"));
            s.door("handoff", 20, 12, isolated("docked", "feed"));
            s.record("record_terminal", 26, 13);
            s.task("mate", "Dock the replay on the upper rail.", on("docked"));
            s.task("log", "Recover the paired output.", on("record_terminal"));
            s.note("Dock confirmed. Transfer runs on the disconnected feed.", both("docked", "feed"));
            s.note("Feed active. A replay can keep walking against a closed bridge.", isolated("feed", "dock"));
            s.zone("Blocked movement still records. Allow time for a full crossing and feed startup.", 2, 2, 9,
                   7);
            out.push_back(s.finish());
        }
        {
            Route s(3, "Fractured Passage", {15, 8}, {27, 14}, 2,
                    {{12, 6, 18, 10},
                     {15, 1, 15, 5},
                     {12, 1, 18, 2},
                     {2, 8, 11, 8},
                     {2, 6, 3, 10},
                     {9, 3, 9, 7},
                     {7, 2, 10, 4},
                     {19, 8, 24, 8},
                     {25, 4, 29, 10},
                     {27, 11, 27, 13},
                     {23, 14, 29, 16}});
            s.lane("north", 15, 4, P::EchoOnly);
            s.pad("pilot", 15, 1);
            s.door("spur", 9, 6, on("pilot"));
            s.key("permit", 9, 3, ActorFilter::PlayerOnly, ResetPolicy::PersistAcrossRewinds);
            s.lane("west", 7, 8, P::EchoOnly);
            s.door("transfer", 6, 8, both("permit", "pilot"));
            s.lane("ratchet", 4, 8, P::Left);
            s.pad("buffer", 2, 8);
            s.hold("stored", both("pilot", "buffer"));
            s.lane("east", 20, 8, P::PlayerOnly);
            s.door("dispatch", 23, 8, isolated("stored", "pilot"));
            s.record("archive_terminal", 27, 6);
            s.lane("south", 27, 12, P::Down);
            s.carry("permit", "Carry the spur permit across a rewind.");
            s.task("bridge", "Transfer the pilot to the west buffer.", on("stored"));
            s.task("read", "Recover the transfer record.", on("archive_terminal"));
            s.note("Dispatch ready. The west buffer holds the transfer until rewind.",
                   isolated("stored", "pilot"));
            s.note("Buffer loaded. Dispatch needs the north pilot clear.", both("stored", "pilot"));
            s.note("Permit issued. West accepts a replay while the north rail is occupied.",
                   isolated("permit", "stored"));
            s.note("Pilot contact. The service spur opens west of the hub.", isolated("pilot", "permit"));
            s.zone("The north rail lends its signal to the west. A parked pilot blocks dispatch.", 12, 5, 7, 6);
            out.push_back(s.finish());
        }
        {
            Route s(4, "Lost Connection", {4, 4}, {4, 13}, 1,
                    {{2, 2, 8, 6},
                     {9, 4, 19, 4},
                     {20, 2, 29, 6},
                     {26, 7, 26, 12},
                     {21, 12, 29, 15},
                     {10, 13, 20, 13},
                     {2, 10, 9, 15}});
            s.lane("east", 10, 4, P::Right);
            s.pad("backup", 13, 4);
            s.lane("staff", 14, 4, P::PlayerOnly);
            s.record("monitor_terminal", 24, 4);
            s.event("link_lost", "Remote channel offline. Local controls available.", on("monitor_terminal"));
            s.lane("loop", 26, 9, P::Down);
            s.key("local", 23, 14);
            s.door("loopback", 18, 13, both("backup", "local"));
            s.lane("back", 13, 13, P::Left);
            s.task("fault", "Read the failed repeater.", on("monitor_terminal"));
            s.task("loop", "Power the local return circuit.", both("local", "backup"));
            s.note("LOCAL / Return unpowered. The staff filter stops a replay on the backup contact.",
                   isolated("local", "backup"));
            s.note("LOCAL / Backup active. The south loop has a manual return relay.",
                   isolated("backup", "local"));
            s.zone("The backup contact sits against the staff filter. Only a replay can power it.", 2, 2, 11,
                   5);
            out.push_back(s.finish());
        }
        {
            Route s(5, "Without Guidance", {14, 11}, {28, 13}, 1,
                    {{11, 9, 17, 14},
                     {14, 2, 14, 8},
                     {4, 2, 13, 2},
                     {3, 1, 7, 4},
                     {4, 7, 13, 7},
                     {3, 6, 7, 8},
                     {18, 11, 21, 11},
                     {22, 7, 29, 11},
                     {26, 12, 26, 14},
                     {23, 14, 29, 16},
                     {28, 13, 28, 13}});
            s.lane("staff", 14, 6, P::PlayerOnly);
            s.lane("in", 14, 4, P::Up);
            s.lane("shadow", 10, 7, P::EchoOnly);
            s.lane("west", 9, 2, P::Left);
            s.record("archive_terminal", 3, 2, true);
            s.pad("mirror", 3, 7);
            s.door("local", 19, 11, both("archive_terminal", "mirror"));
            s.lane("out", 21, 11, P::Right);
            s.key("isolate", 24, 9);
            s.door("dry", 26, 13, isolated("isolate", "mirror"));
            s.carry("archive_terminal", "Carry the offline drawing through R.");
            s.task("tap", "Connect the mirrored service tap.", on("mirror"));
            s.task("isolation", "Isolate the local circuit.", isolated("isolate", "mirror"));
            s.note("LOCAL / Mirror energized. The drain is safe only with the mirror off.", on("mirror"));
            s.note("LOCAL / Drain isolated. Follow the south outlet.", isolated("isolate", "mirror"));
            s.note("LOCAL / Diagram stored. West stop feeds the mirror. Moving away cuts power.",
                   on("archive_terminal"));
            s.zone("LOCAL / Upper rail for staff. The lower rail follows the same westward inputs.", 10, 5, 8,
                   10);
            out.push_back(s.finish());
        }
        {
            Route s(6, "Independent Will", {5, 9}, {6, 3}, 2,
                    {{2, 6, 8, 12},
                     {9, 9, 23, 9},
                     {24, 6, 29, 11},
                     {5, 13, 5, 15},
                     {6, 15, 20, 15},
                     {17, 13, 21, 16},
                     {18, 10, 18, 12},
                     {26, 3, 26, 5},
                     {21, 1, 29, 3},
                     {10, 2, 20, 2},
                     {3, 1, 9, 4}});
            s.lane("out", 5, 13, P::Down);
            s.lane("staff", 9, 15, P::PlayerOnly);
            s.pad("ground", 8, 15);
            s.key("access", 20, 15, ActorFilter::PlayerOnly, ResetPolicy::PersistAcrossRewinds);
            s.lane("bus", 11, 9, P::EchoOnly);
            s.door("split", 15, 9, both("access", "ground"));
            s.pad("carrier", 29, 9);
            s.lane("lift", 18, 11, P::Up);
            s.lane("operator", 18, 12, P::PlayerOnly);
            s.hold("sync", both("ground", "carrier"));
            s.door("uplink", 26, 5, on("sync"));
            s.record("record_terminal", 24, 2);
            s.lane("west", 19, 2, P::Left);
            s.door("confirm", 13, 2, both("sync", "record_terminal"));
            s.carry("access", "Retain service access through R.");
            s.task("sync", "Pair ground and carrier.", on("sync"));
            s.task("call", "Open a local maintenance link.", on("record_terminal"));
            s.event("narrow_link", "Maintenance uplink established.", both("sync", "record_terminal"));
            s.note("LOCAL / Pair stored. The uplink needs a live operator.", on("sync"));
            s.note("LOCAL / Ground connected. The carrier travels east beyond the split.", on("ground"));
            s.zone("LOCAL / The south access rail separates the operator from the ground contact.", 2, 6, 7, 7);
            out.push_back(s.finish());
        }
        return out;
    }
} // namespace LevelDefinitions
