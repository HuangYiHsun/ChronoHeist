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
                    : b(i == 7 ? 10 : 8, i, title){
                    const std::string cue = i == 7 ? "h07" : "ch08_0" + std::to_string(i);
                    b.setDimensions(32, 18, 40)
                        .setSpawn({p.x * 40.f + 4, p.y * 40.f + 4})
                        .setExit(q)
                        .addBoundaryWalls()
                        .setTemporalRules({1200, slots, slots})
                        .setTransition({cue + "_entry", cue + "_complete"})
                        .setInspectionPolicy(InspectionPolicy::Full)
                        .setEnvironment({EnvironmentTheme::Cold, static_cast<unsigned>(800 + i), 0, {}})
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

    std::vector<LevelData> createChapterEight(){
        std::vector<LevelData> out;
        {
            Route s(1, "Contradiction", {5, 8}, {28, 13}, 1,
                    {{2, 3, 10, 14}, {11, 5, 16, 5}, {17, 2, 23, 7}, {11, 12, 22, 12}, {23, 10, 29, 15}});
            s.pad("watch", 4, 4);
            s.key("seal", 9, 8);
            s.door("intake", 13, 5, both("watch", "seal"));
            s.record("monitor_terminal", 20, 5);
            s.door("conflict", 12, 12, {LogicType::Xor, {{"watch", false}, {"seal", false}}});
            s.door("release", 18, 12, isolated("monitor_terminal", "seal"));
            s.task("trace", "Read the conflict log under dual control.", on("monitor_terminal"));
            s.task("route", "Keep watch without the seal.", isolated("watch", "seal"));
            s.note("Seal and watch conflict at the lower gate. The upper log is safe.",
                   both("monitor_terminal", "seal"));
            s.note("Both circuits protect the intake. Only one may drive the lower rail.", on("watch"));
            s.zone("The watch contact needs a replay. The seal controls both corridors.", 2, 3, 9, 12);
            out.push_back(s.finish());
        }
        {
            Route s(2, "Minimum Condition", {6, 9}, {27, 4}, 1,
                    {{2, 2, 9, 15},
                     {10, 8, 16, 8},
                     {17, 5, 21, 12},
                     {22, 6, 26, 6},
                     {22, 11, 26, 11},
                     {27, 2, 29, 14},
                     {24, 2, 26, 4}});
            s.pad("cell", 3, 9);
            s.key("wind", 8, 4);
            s.key("grid", 8, 13);
            s.door("supply", 13, 8,
                   {LogicType::Threshold, {{"wind", false}, {"grid", false}, {"cell", false}}, 2});
            s.door("north", 24, 6, isolated("cell", "grid"));
            s.door("south", 24, 11, isolated("cell", "wind"));
            s.record("record_terminal", 28, 9);
            s.task("load", "Route a safe load to either branch.",
                   {LogicType::Threshold, {{"wind", false}, {"grid", false}, {"cell", false}}, 2});
            s.task("audit", "Read the eastern load receipt.", on("record_terminal"));
            s.note("All feeds live. Each branch needs a free line and a cell on standby.",
                   both("wind", "grid"));
            s.note("The cell counts toward the minimum and backs both branches.", on("cell"));
            s.zone("Two feeds carry the floor. Each branch borrows a different idle line.", 2, 2, 8, 14);
            out.push_back(s.finish());
        }
        {
            Route s(3, "Preserved State", {6, 9}, {27, 14}, 1,
                    {{2, 6, 10, 11},
                     {6, 3, 6, 13},
                     {3, 2, 8, 4},
                     {4, 13, 9, 15},
                     {11, 9, 16, 9},
                     {17, 3, 21, 12},
                     {22, 5, 25, 5},
                     {26, 3, 29, 9},
                     {27, 10, 27, 13},
                     {24, 14, 29, 15}});
            s.pad("sample", 6, 3);
            s.pad("send", 6, 14);
            s.key("arm", 10, 9);
            s.hold("stamp", both("sample", "arm"));
            s.door("vault", 14, 9, isolated("stamp", "arm"));
            s.door("bus", 23, 5, isolated("send", "sample"));
            s.record("archive_terminal", 28, 5);
            s.lane("down", 27, 11, P::Down);
            s.task("store", "Store a sample with the arm live.", on("stamp"));
            s.task("free", "Release the arm and transfer to send.", isolated("send", "arm"));
            s.task("file", "Retrieve the signed state.", on("archive_terminal"));
            s.note("Stamp held until R. The live arm still occupies the vault bus.", both("stamp", "arm"));
            s.note("Stamp held until R. The original sample line is free for dispatch.",
                   isolated("stamp", "arm"));
            s.zone("The arm writes a sample once. Send needs the same replay on the south rail.", 2, 2, 10, 14);
            out.push_back(s.finish());
        }
        {
            Route s(4, "The Last Witness", {15, 9}, {28, 6}, 1,
                    {{2, 6, 6, 12},
                     {7, 9, 11, 9},
                     {12, 7, 18, 12},
                     {15, 3, 15, 6},
                     {11, 2, 19, 4},
                     {19, 9, 23, 9},
                     {24, 9, 29, 13},
                     {26, 7, 26, 8},
                     {24, 3, 29, 6}});
            s.lane("audit", 9, 9, P::PlayerOnly);
            s.pad("witness", 10, 9);
            s.lane("west", 7, 9, P::Left);
            s.record("archive_terminal", 4, 9, true);
            s.door("telemetry", 15, 5, both("witness", "archive_terminal"));
            s.record("monitor_terminal", 15, 3);
            s.door("merge", 21, 9,
                   {LogicType::And,
                    {{"monitor_terminal", false}, {"archive_terminal", false}, {"witness", false}}});
            s.key("compare", 26, 11);
            s.door("index", 26, 8, both("monitor_terminal", "compare"));
            s.carry("archive_terminal", "Retain the west risk report through R.");
            s.task("read", "Recover the north telemetry.", on("monitor_terminal"));
            s.task("merge", "Compare the records at the east desk.", on("compare"));
            s.event("witness_splice", "Chronology restored. Administrator on line.",
                    both("monitor_terminal", "compare"));
            s.note("Telemetry matched. The east comparator can order the two streams.", on("monitor_terminal"));
            s.note("West report cached. A replay stops at the witness contact beside the staff gate.",
                   on("archive_terminal"));
            s.zone("The west archive retains its report across R. North needs a witness.", 12, 7, 7, 6);
            out.push_back(s.finish());
        }
        {
            Route s(5, "A Different Answer", {5, 9}, {28, 13}, 2,
                    {{2, 2, 10, 5},
                     {2, 6, 7, 11},
                     {5, 12, 5, 14},
                     {2, 14, 8, 16},
                     {8, 9, 15, 9},
                     {16, 6, 20, 12},
                     {21, 9, 25, 9},
                     {26, 3, 29, 15},
                     {22, 2, 25, 4}});
            s.pad("pilot", 5, 3);
            s.pad("spare", 10, 3);
            s.pad("cell", 5, 15);
            s.door("safe", 12, 9,
                   {LogicType::Threshold, {{"pilot", false}, {"cell", false}, {"spare", false}}, 2});
            s.key("drive", 18, 9);
            s.hold("proof", {LogicType::And, {{"drive", false}, {"cell", false}, {"pilot", false}}});
            s.door("shift", 22, 9, isolated("proof", "drive"));
            s.door("branch", 25, 9, {LogicType::And, {{"cell", false}, {"spare", false}, {"pilot", true}}});
            s.record("record_terminal", 28, 7);
            s.record("maintenance_terminal", 23, 3);
            s.task("test", "Certify the pilot and cell under drive.", on("proof"));
            s.task("new", "Keep the cell and spare without drive.",
                   {LogicType::And, {{"cell", false}, {"spare", false}, {"drive", true}}});
            s.task("file", "Read the alternative routing study.", on("record_terminal"));
            s.event("discover_h07", "Bench index queried against local records.", on("maintenance_terminal"));
            s.r.hints.push_back({"Pilot left before certification. Restart with a longer sample.",
                                 {LevelCondition::whenSignal(isolated("spare", "proof")),
                                  LevelCondition::whenSignal(on("cell"))}});
            s.note("Proof saved until R. Drive still owns the bus.", both("proof", "drive"));
            s.note("Pilot must yield to spare. The cell protects both configurations.",
                   isolated("proof", "spare"));
            s.note("Optional bench index upstairs. The routing study is on the east wall.", on("proof"));
            s.zone("The pilot and cell certify the test. Only the pilot has a spare on its rail.", 2, 2, 13,
                   15);
            out.push_back(s.finish());
        }
        {
            Route s(6, "Final Authorization", {10, 8}, {28, 3}, 2,
                    {{2, 2, 4, 5},
                     {5, 3, 9, 3},
                     {10, 2, 12, 13},
                     {4, 13, 9, 13},
                     {2, 11, 5, 15},
                     {13, 8, 17, 8},
                     {18, 6, 21, 12},
                     {22, 10, 27, 10},
                     {26, 8, 29, 13},
                     {26, 5, 26, 7},
                     {21, 2, 26, 4},
                     {27, 3, 29, 3}});
            s.lane("west", 5, 3, P::Left);
            s.lane("owner", 6, 3, P::PlayerOnly);
            s.pad("guard", 7, 3);
            s.key("badge", 3, 3, ActorFilter::PlayerOnly, ResetPolicy::PersistAcrossRewinds);
            s.key("query", 4, 13, ActorFilter::EchoOnly);
            s.door("proxy", 15, 8, {LogicType::And, {{"badge", false}, {"guard", false}, {"query", false}}});
            s.key("sign", 20, 8);
            s.hold("seal", both("sign", "query"));
            s.door("revoke", 23, 10, isolated("seal", "query"));
            s.lane("staff", 26, 7, P::PlayerOnly);
            s.record("record_terminal", 23, 3);
            s.door("final", 27, 3, both("seal", "record_terminal"));
            s.carry("badge", "Retain the west badge through R.");
            s.task("stamp", "Sign during a guarded query.", on("seal"));
            s.task("grant", "Read the admin grant after query ends.", isolated("record_terminal", "query"));
            s.note("Signature stored until R. The proxy query must end for sole control.",
                   both("seal", "query"));
            s.note("Proxy released. The administrator terminal requires a live operator.",
                   isolated("seal", "query"));
            s.note("Query active. The operator can sign while the proxy is connected.", on("query"));
            s.note("QUERY records both E presses. Only a replay can open and close it.", on("guard"));
            s.zone("The west office holds the badge. Its filter stops a replay on guard.", 6, 2, 7, 13);
            out.push_back(s.finish());
        }
        {
            Route s(7, "One More Future", {12, 9}, {19, 14}, 1,
                    {{2, 6, 6, 11},
                     {7, 9, 9, 9},
                     {10, 3, 15, 13},
                     {16, 9, 20, 9},
                     {21, 3, 23, 11},
                     {24, 9, 26, 9},
                     {27, 5, 29, 14},
                     {19, 14, 26, 14}});
            s.pad("replay", 4, 9);
            s.b.addSwitch({"core", {14, 9}, true, 18.f, ActorFilter::PlayerOnly});
            s.key("host", 12, 12);
            s.key("cool", 22, 5);
            s.hold("trace", {LogicType::And, {{"replay", false}, {"core", false}, {"host", true}}});
            s.door("bench", 18, 9,
                   {LogicType::Threshold, {{"core", false}, {"host", false}, {"cool", false}}, 2});
            s.door("isolate", 25, 9,
                   {LogicType::And, {{"trace", false}, {"core", true}, {"replay", true}, {"host", false}}});
            s.key("ask", 28, 6);
            s.hold("reply",
                   {LogicType::And, {{"ask", false}, {"core", true}, {"cool", false}, {"trace", false}}});
            s.event("independent_reply", "New response captured. Seal the independent record.", on("reply"));
            s.door("report", 26, 14, on("reply"));
            s.record("record_terminal", 24, 14);
            s.door("proof", 21, 14, both("reply", "record_terminal"));
            s.task("sample", "Sample replay on core power alone.", on("trace"));
            s.task("response", "Request an isolated response.", on("reply"));
            s.task("save", "Seal the verification record.", on("record_terminal"));
            s.note("Independent reply recorded. The south desk seals the result.", on("reply"));
            s.note("Trace saved until R. The reference replay must leave its contact.",
                   both("trace", "replay"));
            s.note("Cooling is online. The external host can now run without the core.", both("trace", "cool"));
            s.note("Reference saved. The cooling isolator is beyond the load gate.", on("trace"));
            s.zone("Sample replay with host off. An active replay would bias the new test.", 2, 3, 14, 12);
            out.push_back(s.finish());
        }
        return out;
    }
} // namespace LevelDefinitions
