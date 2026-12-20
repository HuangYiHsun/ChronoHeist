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

        LogicCondition mixed(const char *a, const char *b){
            return {LogicType::And, {{a, false}, {b, true}}};
        }

        struct Sector {
                std::vector<LevelData> &out;
                LevelBuilder b;
                LevelRuntimeData r;

                Sector(std::vector<LevelData> &levels, int i, const char *name, Vec2i p, Vec2i q,
                       std::initializer_list<Floor> rooms)
                    : out(levels), b(i == 7 ? 10 : 6, i == 7 ? 6 : i, name){
                    const auto cue = i == 7 ? std::string("h06") : "ch06_0" + std::to_string(i);
                    b.setDimensions(32, 18, 40)
                        .setSpawn({p.x * 40.f + 4, p.y * 40.f + 4})
                        .setExit(q)
                        .addBoundaryWalls()
                        .setTemporalRules({1200, 1, 1})
                        .setTransition({cue + "_entry", cue + "_complete"})
                        .setEnvironment({EnvironmentTheme::Industrial, static_cast<unsigned>(600 + i), 0, {}})
                        .setHints(false, "");
                    layout(b, rooms);
                }

                void cargo(const char *id, int x, int y){
                    b.addMovableCrate({id, {x, y}});
                }

                void load(const char *id, int x, int y){
                    b.addPressurePlate({id, {x, y}, PlateActorFilter::AnyActor, true});
                }

                void key(const char *id, int x, int y){
                    b.addSwitch({id, {x, y}, false, 18.f, ActorFilter::PlayerOnly});
                }

                void echo(const char *id, int x, int y){
                    b.addSwitch({id, {x, y}, false, 18.f, ActorFilter::EchoOnly});
                }

                void pulse(const char *id, int x, int y, int t){
                    b.addTimedSwitch({id, {x, y}, t, false, 18.f, ActorFilter::PlayerOnly});
                }

                void door(const char *id, int x, int y, LogicCondition c){
                    b.addDoor({id, {{x, y}}, c, DoorStyle::Switch});
                }

                void slide(const char *id, int x, int y, int dest, int t, LogicCondition c = {}){
                    b.addMovingBarrier(
                        {id,
                         {x, y},
                         {x, dest},
                         {1, 2},
                         t,
                         c.inputs.empty() ? MovingBarrierMode::Periodic : MovingBarrierMode::SignalControlled,
                         c});
                }

                void task(const char *id, const char *msg, LogicCondition c){
                    r.objectives.push_back({id, msg, {LevelCondition::whenSignal(c)}, false});
                }

                void event(const char *id, const char *msg, LogicCondition c){
                    r.events.push_back({id, msg, {LevelCondition::whenSignal(c)}});
                }

                void terminal(const char *id, int x, int y){
                    b.addSwitch(
                        {id, {x, y}, false, 18.f, ActorFilter::PlayerOnly, ResetPolicy::ResetOnRewind, true});
                }

                void read(const char *id, int x, int y, const char *msg){
                    terminal(id, x, y);
                    task("record", msg, on(id));
                }

                // These interlocks remember a valid overlap for this loop only.
                void latch(const char *id, LogicCondition c){
                    b.addSignalModule({id, std::move(c), true});
                }

                void note(const char *text, LogicCondition c){
                    r.hints.push_back({text, {LevelCondition::whenSignal(std::move(c))}});
                }

                void finish(){
                    b.setRuntime(std::move(r));
                    out.push_back(b.buildValidated());
                }
        };
    } // namespace

    std::vector<LevelData> createChapterSix(){
        std::vector<LevelData> out;
        {
            Sector s(
                out, 1, "Cargo Control", {4, 10}, {26, 4},
                {{2, 7, 14, 14}, {7, 4, 7, 6}, {3, 2, 9, 4}, {10, 5, 14, 6}, {15, 6, 19, 6}, {20, 3, 29, 9}});
            s.cargo("freight", 7, 10);
            s.load("scale", 11, 10);
            s.load("bus", 11, 6);
            s.door("weigh_in", 7, 5, on("scale"));
            s.key("stamp", 5, 3);
            s.door("dispatch", 17, 6, both("bus", "stamp"));
            s.task("grid", "Power the dispatch bus.", both("bus", "stamp"));
            s.read("record_terminal", 23, 7, "Read the cargo manifest.");
            s.finish();
        }
        {
            Sector s(out, 2, "Mechanical Rhythm", {4, 12}, {28, 5},
                     {{2, 9, 7, 15},
                      {5, 4, 5, 8},
                      {3, 2, 7, 4},
                      {8, 11, 14, 11},
                      {10, 7, 10, 10},
                      {15, 8, 20, 14},
                      {17, 3, 17, 7},
                      {14, 2, 20, 4},
                      {21, 5, 27, 5},
                      {24, 6, 24, 10},
                      {27, 2, 30, 9},
                      {17, 5, 20, 5},
                      {17, 2, 17, 2},
                      {10, 12, 10, 12},
                      {24, 11, 24, 11}});
            s.key("feed", 4, 3);
            s.slide("ram", 10, 11, 7, 92);
            s.door("intake", 12, 11, on("feed"));
            s.pulse("cycle", 18, 11, 235);
            s.slide("lift", 17, 6, 2, 48, on("cycle"));
            s.key("brake", 19, 3);
            s.slide("press", 24, 5, 9, 85);
            s.latch("brake_set", both("cycle", "brake"));
            s.door("outfeed", 22, 5, mixed("brake_set", "cycle"));
            s.note("Brake stored. The outlet takes power when the bypass ends.", both("brake_set", "cycle"));
            s.note("Bypass energized. Set the brake before the lift returns.", mixed("cycle", "brake_set"));
            s.read("monitor_terminal", 28, 8, "Read the line monitor.");
            s.finish();
        }
        {
            Sector s(out, 3, "Containment", {5, 9}, {27, 13},
                     {{2, 3, 8, 14},
                      {9, 4, 15, 4},
                      {16, 2, 20, 6},
                      {9, 10, 17, 14},
                      {12, 6, 12, 9},
                      {18, 12, 23, 12},
                      {20, 8, 20, 11},
                      {24, 9, 29, 15},
                      {12, 15, 12, 15},
                      {20, 13, 20, 13}});
            s.echo("crane", 18, 4);
            s.r.hints.push_back({"Playback controls the clamp. Leave space between lift and release.",
                                 {LevelCondition::whenRegion({{16, 2}, {5, 5}})}});
            s.cargo("shield", 9, 12);
            s.load("lock", 14, 12);
            s.slide("clamp", 12, 11, 6, 70, on("crane"));
            s.latch("lifted", both("lock", "crane"));
            s.door("interlock", 18, 12,
                   {LogicType::And, {{"lifted", false}, {"lock", false}, {"crane", true}}});
            s.note("Load captured. Dispatch waits for the recorded crane to release.", both("lifted", "crane"));
            s.note("Crane raised. The load must settle before the second command.", mixed("crane", "lifted"));
            s.note("The crane uses recorded commands. Allow time to load, then release it.",
                   mixed("lock", "lifted"));
            s.slide("piston", 20, 12, 8, 80);
            s.read("archive_terminal", 26, 10, "Recover the containment order.");
            s.finish();
        }
        {
            Sector s(out, 4, "The Architect", {6, 3}, {25, 3},
                     {{2, 1, 11, 10},
                      {3, 11, 8, 15},
                      {9, 13, 15, 13},
                      {12, 9, 12, 12},
                      {16, 9, 21, 15},
                      {19, 4, 19, 8},
                      {17, 2, 29, 5},
                      {25, 6, 25, 10},
                      {23, 10, 29, 14},
                      {12, 14, 12, 14}});
            s.cargo("cell", 6, 6);
            s.load("oxygen", 6, 11);
            s.slide("valve", 12, 13, 9, 66, {LogicType::Or, {{"oxygen", false}, {"reserve", false}}});
            s.key("bypass", 18, 12);
            s.latch("reserve", both("bypass", "oxygen"));
            s.door("airlock", 19, 7, mixed("reserve", "oxygen"));
            s.note("Reserve charged. The valve stays open. Disconnect the main supply.",
                   both("reserve", "oxygen"));
            s.note("Annex isolated. Check the patient terminal beyond the airlock.",
                   mixed("reserve", "oxygen"));
            s.note("Main supply active. The bypass can charge the reserve.", mixed("oxygen", "reserve"));
            s.event("vale_contact", "Live patient channel.", on("monitor_terminal"));
            s.task("air", "Transfer oxygen to the reserve.", on("reserve"));
            s.read("monitor_terminal", 27, 12, "Identify the patient on life support.");
            s.finish();
        }
        {
            Sector s(out, 5, "Absolute Directive", {4, 9}, {27, 12},
                     {{2, 6, 10, 13},
                      {6, 3, 6, 5},
                      {3, 1, 15, 3},
                      {16, 2, 21, 2},
                      {22, 1, 29, 5},
                      {11, 9, 19, 13},
                      {20, 11, 24, 11},
                      {25, 8, 29, 15},
                      {16, 6, 16, 8}});
            s.b.addSwitch({"index", {13, 2}, false, 18.f, ActorFilter::AnyActor});
            s.cargo("reader", 8, 11);
            s.load("main", 15, 11);
            s.door("sealed", 18, 2, mixed("index", "main"));
            s.terminal("maintenance_terminal", 26, 3);
            s.event("discover_h06", "Maintenance path indexed.", on("maintenance_terminal"));
            s.slide("reader_arm", 16, 10, 6, 50, on("index"));
            s.latch("aligned", both("index", "main"));
            s.door("directive", 22, 11,
                   {LogicType::And, {{"aligned", false}, {"main", false}, {"index", true}}});
            s.note("Reader aligned. Isolate the index without moving the load.", both("aligned", "index"));
            s.note("Main load seals service access. Leave time for playback to return to the index.",
                   mixed("index", "main"));
            s.read("archive_terminal", 27, 9, "Retrieve the original protection order.");
            s.finish();
        }
        {
            Sector s(out, 6, "A Necessary Lie", {5, 11}, {4, 3},
                     {{2, 8, 12, 15},
                      {13, 12, 20, 12},
                      {16, 8, 16, 11},
                      {21, 7, 29, 15},
                      {26, 4, 26, 6},
                      {21, 2, 28, 4},
                      {10, 3, 20, 3},
                      {13, 4, 13, 7},
                      {2, 1, 9, 5},
                      {16, 13, 16, 13},
                      {13, 8, 13, 8}});
            s.echo("recall", 4, 14);
            s.r.hints.push_back({"Record a delayed recall. Keep it active for the warning, then release it.",
                                 {LevelCondition::whenRegion({{2, 13}, {5, 3}})}});
            s.cargo("coil", 8, 12);
            s.load("link", 11, 12);
            s.door("outbound", 14, 12, mixed("link", "recall"));
            s.slide("coupler", 16, 12, 8, 68);
            s.read("record_terminal", 27, 9, "Recover Vale's signed warning.");
            s.latch("acknowledged", both("record_terminal", "recall"));
            s.door("inbound", 26, 5, mixed("acknowledged", "recall"));
            s.slide("return_arm", 13, 3, 6, 45, mixed("acknowledged", "recall"));
            s.task("return", "Complete the recall and release.", mixed("acknowledged", "recall"));
            s.note("Warning acknowledged. The return arm waits for recall to end.",
                   both("acknowledged", "recall"));
            s.note("Warning stored. A recorded recall must reach this desk.",
                   mixed("record_terminal", "acknowledged"));
            s.note("Recall blocks freight. Leave time to cross and read before releasing the call.",
                   on("recall"));
            s.finish();
        }
        {
            Sector s(out, 7, "Directive Zero", {5, 8}, {27, 8},
                     {{2, 3, 12, 13},
                      {13, 5, 17, 5},
                      {13, 11, 17, 11},
                      {18, 3, 22, 13},
                      {23, 8, 25, 8},
                      {26, 4, 29, 12}});
            s.cargo("supply", 6, 5);
            s.load("power", 10, 5);
            s.cargo("memory", 6, 11);
            s.load("storage", 10, 11);
            s.door("source", 15, 5, mixed("power", "storage"));
            s.door("mirror", 15, 11, mixed("storage", "power"));
            s.key("sample", 20, 4);
            s.door("bridge", 24, 8, both("sample", "storage"));
            s.task("original", "Establish a core-only baseline.", both("power", "sample"));
            s.task("test", "Test storage without core power.", mixed("storage", "power"));
            s.event("collect_evidence", "Independent supply verified.", both("sample", "record_terminal"));
            s.read("record_terminal", 28, 6, "Read the isolated storage trace.");
            s.finish();
        }
        return out;
    }
} // namespace LevelDefinitions
