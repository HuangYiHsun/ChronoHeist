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

        void contact(LevelBuilder &b, const char *id, Vec2i p, ActorFilter who = ActorFilter::AnyActor,
                     ResetPolicy reset = ResetPolicy::ResetOnRewind){
            b.addSwitch({id, p, false, 18.f, who, reset});
        }

        void pulse(LevelBuilder &b, const char *id, Vec2i p, int ticks){
            b.addTimedSwitch({id, p, ticks, false, 18.f, ActorFilter::AnyActor, ResetPolicy::ResetOnRewind});
        }

        void terminal(LevelBuilder &b, const char *id, Vec2i p){
            b.addSwitch({id, p, false, 18.f, ActorFilter::PlayerOnly, ResetPolicy::ResetOnRewind, true});
        }

        void gate(LevelBuilder &b, Vec2i p, const char *id, LogicCondition c){
            b.addDoor({id, {p}, std::move(c), DoorStyle::Switch});
        }

        LevelCondition sig(const char *id){
            return LevelCondition::whenSignal(on(id));
        }

        LevelObjective task(const char *id, const char *text, LogicCondition c){
            return {id, text, {LevelCondition::whenSignal(std::move(c))}, false};
        }

        LevelBuilder room(int c, int i, const char *name, Vec2i spawn, Vec2i exit, int echoes, int rewinds){
            auto cue = c == 10 ? std::string("h04") : "ch05_0" + std::to_string(i);
            return LevelBuilder(c, i, name)
                .setDimensions(32, 18, 40)
                .setSpawn({spawn.x * 40.f + 4, spawn.y * 40.f + 4})
                .setExit(exit)
                .addBoundaryWalls()
                .setTemporalRules({1200, echoes, rewinds})
                .setTransition({cue + "_entry", cue + "_complete"})
                .setEnvironment({EnvironmentTheme::Cold, static_cast<unsigned>(500 + i), 0, {}})
                .setHints(false, "");
        }

        void finish(std::vector<LevelData> &out, LevelBuilder &b, LevelRuntimeData r){
            b.setRuntime(std::move(r));
            out.push_back(b.buildValidated());
        }
    } // namespace

    std::vector<LevelData> createChapterFive(){
        std::vector<LevelData> out;
        // The reference line must be sampled high, quiet and high again.
        {
            auto b = room(5, 1, "Analysis Protocol", {5, 8}, {26, 2}, 1, 1);
            b.setInspectionPolicy(InspectionPolicy::Full);
            layout(b, {{2, 6, 9, 11},
                       {5, 3, 5, 5},
                       {3, 1, 8, 3},
                       {10, 8, 11, 8},
                       {12, 6, 18, 12},
                       {19, 10, 21, 10},
                       {22, 7, 29, 12},
                       {26, 5, 26, 6},
                       {23, 1, 29, 4}});
            pulse(b, "reference", {5, 2}, 175);
            contact(b, "invert", {15, 8}, ActorFilter::PlayerOnly);
            gate(b, {11, 8}, "read_head", on("reference"));
            gate(b, {20, 10}, "negative", mixed("invert", "reference"));
            terminal(b, "monitor_terminal", {24, 10});
            gate(b, {26, 5}, "compare", both("reference", "monitor_terminal"));
            LevelRuntimeData r;
            r.objectives.push_back({"analysis",
                                    "Freeze a live inspection with F and SPACE.",
                                    {LevelCondition::atLeast(LevelConditionKind::AnalysisUsed, 1)},
                                    false});
            r.objectives.push_back(task("read", "Recover the comparison protocol.", on("monitor_terminal")));
            r.hints.push_back({"Reference live. F then SPACE freezes the trace while you inspect.",
                               {LevelCondition::whenSignal(on("reference"))}});
            r.hints.push_back({"The inverted path needs silence. Only a later pulse can power the comparison.",
                               {LevelCondition::whenSignal(on("invert"))}});
            finish(out, b, r);
        }
        // Separate the source and index lanes. The splice must fall between the two exposures.
        {
            auto b = room(5, 2, "Ordered Memory", {4, 13}, {28, 8}, 1, 1);
            layout(b, {{2, 10, 8, 15},
                       {4, 6, 4, 9},
                       {2, 2, 9, 5},
                       {10, 3, 16, 3},
                       {17, 1, 22, 4},
                       {9, 13, 11, 13},
                       {12, 10, 18, 15},
                       {15, 7, 15, 9},
                       {13, 6, 20, 7},
                       {21, 7, 23, 7},
                       {24, 6, 29, 10}});
            pulse(b, "source", {7, 3}, 240);
            pulse(b, "print", {20, 3}, 260);
            contact(b, "splice", {15, 12}, ActorFilter::PlayerOnly);
            b.addSequenceLock({"film_order", {17, 7}, {"source", "splice", "print"}});
            gate(b, {10, 13}, "feed", on("source"));
            b.addSignalModule({"film_ready",
                               {LogicType::And, {{"film_order", false}, {"source", true}, {"print", false}}},
                               true});
            gate(b, {22, 7}, "develop", on("film_ready"));
            terminal(b, "archive_terminal", {25, 9});
            LevelRuntimeData r;
            r.objectives.push_back(task("film", "Develop the memory strip in order.", on("film_order")));
            r.objectives.push_back(task("scan", "Read the original film register.", on("archive_terminal")));
            r.hints.push_back({"Film developed. The gate holds until rewind.",
                               {LevelCondition::whenSignal(on("film_ready"))}});
            r.hints.push_back({"Sequence accepted. Source must fade while print is still live.",
                               {LevelCondition::whenSignal(on("film_order"))}});
            r.hints.push_back({"Splice is a live input. Leave room between the two recorded reels.",
                               {LevelCondition::whenSignal(on("source"))}});
            r.hints.push_back({"Check the film lock with F. A wrong edge clears the sequence.",
                               {LevelCondition::whenSignal(on("print"))}});
            finish(out, b, r);
        }
        // A one-use west vault retains the key. On the final pass a recorded selector
        // must switch the live operator from the north index to the south index.
        {
            auto b = room(5, 3, "Missing Identity", {14, 8}, {11, 14}, 2, 2);
            layout(b, {{11, 6, 17, 10},
                       {8, 8, 10, 8},
                       {2, 5, 7, 11},
                       {14, 3, 14, 5},
                       {11, 1, 19, 3},
                       {20, 2, 22, 2},
                       {23, 1, 29, 5},
                       {25, 6, 25, 9},
                       {22, 10, 29, 15},
                       {14, 11, 14, 12},
                       {11, 13, 18, 15},
                       {19, 13, 21, 13}});
            contact(b, "west_key", {4, 8}, ActorFilter::PlayerOnly, ResetPolicy::PersistAcrossRewinds);
            contact(b, "selector", {14, 14});
            gate(b, {9, 8}, "one_way", {LogicType::Direct, {{"west_key", true}}});
            gate(b, {14, 5}, "index", mixed("west_key", "selector"));
            terminal(b, "monitor_terminal", {18, 2});
            b.addSignalModule({"index_link", both("monitor_terminal", "selector"), true});
            gate(b, {21, 2}, "transfer", on("index_link"));
            gate(b, {25, 8}, "redact", mixed("monitor_terminal", "selector"));
            terminal(b, "archive_terminal", {24, 13});
            gate(b, {20, 13}, "reverse", both("archive_terminal", "monitor_terminal"));
            LevelRuntimeData r;
            r.objectives.push_back({"retain",
                                    "Retain the vault key across a rewind.",
                                    {LevelCondition::retainedSignal("west_key")},
                                    false});
            r.objectives.push_back(task("badge", "Read the credential fragment.", on("monitor_terminal")));
            r.objectives.push_back(task("match", "Compare the subject fragment.", on("archive_terminal")));
            r.hints.push_back({"Transfer stored. The south reader needs the selector off.",
                               {LevelCondition::whenSignal(on("index_link"))}});
            r.hints.push_back({"Credential read. Waiting for the selector to change channels.",
                               {LevelCondition::whenSignal(on("monitor_terminal"))}});
            r.hints.push_back(
                {"West key retained. Record both selector positions and leave time to reach the index.",
                 {LevelCondition::retainedSignal("west_key")}});
            r.hints.push_back({"West vault sealed. R carries this key into the next loop.",
                               {LevelCondition::whenSignal(on("west_key"))}});
            finish(out, b, r);
        }
        // A death certificate opens the return loop. The experiment index is off that route.
        {
            auto b = room(5, 4, "The Original", {5, 12}, {3, 14}, 1, 1);
            layout(b, {{2, 10, 9, 15},
                       {5, 6, 5, 9},
                       {2, 2, 9, 5},
                       {10, 4, 13, 4},
                       {14, 2, 20, 6},
                       {18, 7, 18, 9},
                       {14, 10, 21, 15},
                       {10, 13, 13, 13},
                       {22, 12, 24, 12},
                       {25, 10, 29, 15},
                       {26, 7, 26, 9},
                       {24, 5, 29, 6}});
            pulse(b, "exposure", {8, 12}, 180);
            contact(b, "signature", {7, 4}, ActorFilter::PlayerOnly);
            b.addSequenceLock({"attestation", {15, 4}, {"exposure", "signature", "exposure"}});
            gate(b, {5, 8}, "read_window", on("exposure"));
            b.addSignalModule({"dark_interval", mixed("signature", "exposure"), true});
            gate(b, {12, 4}, "witness", on("dark_interval"));
            b.addSignalModule(
                {"chart_ready",
                 {LogicType::And, {{"dark_interval", false}, {"attestation", false}, {"exposure", false}}},
                 true});
            gate(b, {18, 8}, "certify", on("chart_ready"));
            terminal(b, "record_terminal", {18, 12});
            gate(b, {11, 13}, "return", on("record_terminal"));
            gate(b, {23, 12}, "annex", mixed("record_terminal", "exposure"));
            terminal(b, "maintenance_terminal", {26, 6});
            LevelRuntimeData r;
            r.objectives.push_back(task("seal", "Authenticate the original chart.", on("attestation")));
            r.objectives.push_back(
                task("record", "Recover the signed clinical record.", on("record_terminal")));
            r.events.push_back({"death_record", "Clinical record authenticated.", {sig("record_terminal")}});
            r.events.push_back({"discover_h04", "Experiment index recovered.", {sig("maintenance_terminal")}});
            r.hints.push_back({"Chart sealed. The passage holds until rewind.",
                               {LevelCondition::whenSignal(on("chart_ready"))}});
            r.hints.push_back({"Dark interval stored. The scanner needs a fresh exposure.",
                               {LevelCondition::whenSignal(on("dark_interval"))}});
            r.hints.push_back({"Signature registered. Let the exposure fade before the scanner fires again.",
                               {LevelCondition::whenSignal(on("signature"))}});
            r.hints.push_back({"Exposure live. Two separate flashes leave a gap for a live signature.",
                               {LevelCondition::whenSignal(on("exposure"))}});
            finish(out, b, r);
        }

        // Two generations of the same recording. The original goes quiet for the
        // reconstruction and must come back after the model has expired.
        {
            auto b = room(5, 5, "Replicated Mind", {5, 9}, {28, 3}, 2, 2);
            layout(b, {{2, 7, 8, 12},
                       {5, 4, 5, 6},
                       {2, 1, 8, 4},
                       {9, 3, 12, 3},
                       {13, 1, 18, 5},
                       {5, 13, 5, 14},
                       {6, 14, 12, 14},
                       {13, 11, 19, 15},
                       {16, 8, 16, 10},
                       {14, 7, 21, 8},
                       {22, 8, 24, 8},
                       {25, 6, 29, 11},
                       {27, 4, 27, 5},
                       {24, 1, 29, 3}});
            pulse(b, "original", {5, 3}, 220);
            pulse(b, "model", {16, 3}, 250);
            gate(b, {10, 3}, "seed", on("original"));
            gate(b, {11, 14}, "copy", mixed("model", "original"));
            terminal(b, "monitor_terminal", {16, 13});
            contact(b, "deviation", {19, 8}, ActorFilter::PlayerOnly);
            b.addSequenceLock({"branch", {15, 8}, {"model", "deviation", "original"}});
            b.addSignalModule(
                {"match_ready",
                 {LogicType::And,
                  {{"monitor_terminal", false}, {"branch", false}, {"original", false}, {"model", true}}},
                 true});
            gate(b, {23, 8}, "divergence", on("match_ready"));
            terminal(b, "record_terminal", {27, 9});
            gate(b, {27, 5}, "identity", on("record_terminal"));
            LevelRuntimeData r;
            r.objectives.push_back(task("model", "Trace the active memory model.", on("monitor_terminal")));
            r.objectives.push_back(task("branch", "Validate a divergent response.", on("branch")));
            r.objectives.push_back(
                task("identity", "Open the live identity comparison.", on("record_terminal")));
            r.events.push_back({"identity_match", "Comparison complete.", {sig("record_terminal")}});
            r.hints.push_back({"Response matched. The comparison lane holds until rewind.",
                               {LevelCondition::whenSignal(on("match_ready"))}});
            r.hints.push_back({"Deviation logged. The original must return after the model fades.",
                               {LevelCondition::whenSignal(on("deviation"))}});
            r.hints.push_back({"Model active. The copy lane needs the original silent.",
                               {LevelCondition::whenSignal(on("model"))}});
            r.hints.push_back({"The model uses the first original pulse. Leave time for a different response.",
                               {LevelCondition::whenSignal(on("original"))}});
            finish(out, b, r);
        }
        // Seal a local transcript in one loop. Then interleave a recorded call
        // with a live acknowledgement and release both lines before transmission.
        {
            auto b = room(5, 6, "I Am Still Here", {16, 13}, {15, 2}, 2, 2);
            layout(b, {{12, 11, 19, 15},
                       {9, 13, 11, 13},
                       {2, 10, 8, 15},
                       {5, 6, 5, 9},
                       {2, 3, 8, 5},
                       {20, 13, 23, 13},
                       {24, 10, 29, 15},
                       {27, 6, 27, 9},
                       {23, 2, 29, 5},
                       {19, 4, 22, 4},
                       {12, 1, 18, 6},
                       {15, 8, 15, 10}});
            contact(b, "transcript", {5, 4}, ActorFilter::PlayerOnly, ResetPolicy::PersistAcrossRewinds);
            gate(b, {10, 13}, "write_once", {LogicType::Direct, {{"transcript", true}}});
            pulse(b, "call", {15, 9}, 210);
            gate(b, {15, 10}, "desk", on("transcript"));

            gate(b, {21, 13}, "carrier", both("transcript", "call"));
            contact(b, "answer", {27, 12}, ActorFilter::PlayerOnly);
            b.addSequenceLock({"duplex", {25, 11}, {"call", "answer", "call"}});
            b.addSignalModule({"reply_ready",
                               {LogicType::And, {{"duplex", false}, {"call", false}, {"answer", true}}},
                               true});
            gate(b, {27, 8}, "receive", on("reply_ready"));
            terminal(b, "record_terminal", {25, 4});
            gate(b, {20, 4}, "send",
                 {LogicType::And, {{"record_terminal", false}, {"call", true}, {"answer", true}}});
            LevelRuntimeData r;
            r.objectives.push_back({"copy",
                                    "Retain the transcript across a rewind.",
                                    {LevelCondition::retainedSignal("transcript")},
                                    false});
            r.objectives.push_back(task("line", "Establish two-way contact.", on("duplex")));
            r.objectives.push_back(
                task("talk", "Speak to EILEEN at the secure console.", on("record_terminal")));
            r.events.push_back({"trust_choice", "Secure line connected.", {sig("record_terminal")}});
            r.hints.push_back({"Reply accepted. Both lines must fall silent before transmission.",
                               {LevelCondition::whenSignal(on("reply_ready"))}});
            r.hints.push_back({"Duplex verified. Release the answer while the call is live.",
                               {LevelCondition::whenSignal(on("duplex"))}});
            r.hints.push_back(
                {"Answer registered. Wait for another call.", {LevelCondition::whenSignal(on("answer"))}});
            r.hints.push_back({"Transcript retained. The live answer belongs between two distinct calls.",
                               {LevelCondition::retainedSignal("transcript")}});
            r.hints.push_back({"Transcript sealed. Rewind to access the call desk.",
                               {LevelCondition::whenSignal(on("transcript"))}});
            finish(out, b, r);
        }
        // Read the control tape in one direction, then reconstruct the response
        // in reverse. The middle input must be released and sampled a second time.
        {
            auto b = room(10, 4, "The First Copy", {4, 9}, {28, 12}, 1, 1);
            layout(b, {{2, 6, 7, 12},
                       {4, 3, 4, 5},
                       {3, 1, 10, 3},
                       {11, 2, 14, 2},
                       {15, 1, 20, 4},
                       {8, 10, 11, 10},
                       {12, 7, 18, 13},
                       {19, 9, 22, 9},
                       {23, 7, 29, 13}});
            pulse(b, "start_frame", {7, 2}, 140);
            pulse(b, "end_frame", {16, 2}, 130);
            contact(b, "mark", {14, 10}, ActorFilter::PlayerOnly);
            b.addSequenceLock({"forward", {13, 8}, {"start_frame", "mark", "end_frame"}});
            b.addSequenceLock({"backward", {17, 12}, {"end_frame", "mark", "start_frame"}});
            gate(b, {10, 10}, "input", on("start_frame"));
            gate(b, {20, 9}, "proof", both("forward", "backward"));
            terminal(b, "monitor_terminal", {16, 8});
            terminal(b, "record_terminal", {25, 9});
            LevelRuntimeData r;
            r.objectives.push_back(
                task("tape", "Verify the control recording.", both("monitor_terminal", "forward")));
            r.objectives.push_back(task("response", "Validate the reverse response.", on("backward")));
            r.objectives.push_back(task("proof", "Extract the comparison log.", on("record_terminal")));
            r.events.push_back(
                {"collect_evidence",
                 "Response comparison recovered.",
                 {sig("record_terminal"), sig("monitor_terminal"), sig("forward"), sig("backward")}});
            finish(out, b, r);
        }
        return out;
    }
} // namespace LevelDefinitions
