#include "Levels/LevelDefinitions.h"
#include "Levels/LevelBuilder.h"
#include "Levels/StationScenery.h"

#include <algorithm>
#include <utility>
#include <stdexcept>

namespace LevelDefinitions {
    namespace {
        using C = LevelCondition;
        using K = LevelConditionKind;

        C signal(const char *id, bool inverted = false){
            return C::whenSignal({LogicType::Direct, {{id, inverted}}});
        }

        LevelHint step(const char *text, std::vector<C> conditions){
            return {text, std::move(conditions)};
        }

        C area(int x, int y, int w, int h){
            return C::whenRegion({{x, y}, {w, h}});
        }

        C always(){
            return C::atLeast(K::LoopTicks, 0);
        }

        C echo(){
            return C::atLeast(K::EchoCount, 1);
        }

        LevelHint fallback(const char *text){
            return step(text, {always()});
        }

        LevelBuilder room(int id, const char *name){
            return LevelBuilder(0, id, name)
                .setDimensions(32, 18, 40)
                .setSpawn({124, 324})
                .setExit({23, 8})
                .addBoundaryWalls()
                .addVerticalWall(15, 1, 6)
                .addVerticalWall(15, 10, 16);
        }

        LevelData training(LevelData l, int id, const char *name, const char *hint,
                           std::vector<std::string> brief, std::vector<LevelHint> guidance){
            l.chapter = 0;
            l.id = id;
            l.name = name;
            l.placeholder = false;
            l.showBasicHints = false;
            l.mechanicHint = hint;
            l.inspectionPolicy = InspectionPolicy::Full;
            l.environment = {EnvironmentTheme::Cold, static_cast<unsigned>(8200 + id), 0, {}};
            const auto cue = "training" + (id < 10 ? std::string("0") : std::string()) + std::to_string(id);
            l.transition = {cue + "_entry", cue + "_complete"};
            // Training is a physical obstacle course, not an invisible certification test.
            // Hints may observe practice actions but never participate in victory.
            l.runtime = {};
            l.trainingBrief = std::move(brief);
            l.runtime.hints = std::move(guidance);
            // Recesses open onto the calibration lane. They touch the perimeter,
            // outside the exercise, cargo paths and swept barrier volumes.
            constexpr chrono::Vec2i recess[] = {{1, 1},  {7, 13}, {7, 1},  {20, 13}, {1, 13}, {6, 1},
                                                {7, 13}, {1, 1},  {20, 1}, {7, 1},   {7, 13}, {7, 1}};
            const auto corner = recess[id - 4];
            for (int y = corner.y; y < corner.y + 4; ++y)
                for (int x = corner.x; x < corner.x + 8; ++x)
                    l.walls.push_back({x, y});
            for (const auto &f : chrono::chapterScenery(0, id))
                if (!chrono::stationFixtureFits(l, f))
                    throw std::logic_error("Training fixture must occupy an existing wall");
            return LevelBuilder(std::move(l)).buildValidated();
        }
    }

    std::vector<LevelData> createTrainingCenter(){
        std::vector<LevelData> result;
        // 0-4: one recording, one rewind charge, short loop.
        result.push_back(
            training(room(4, "Temporal Limits")
                         .setTemporalRules({480, 1, 1})
                         .addPressurePlate({"holding_station", {5, 8}, PlateActorFilter::EchoOnly})
                         .addDoor({"time_gate",
                                   {{15, 7}, {15, 8}, {15, 9}},
                                   {LogicType::Direct, {{"holding_station", false}}}})
                         .buildValidated(),
                     4, "Temporal Limits",
                     "Record at the holding plate. R costs one charge; reach extraction before time runs out.",
                     {"Stand on the purple plate, then press R.", "Cross while the Echo holds the plate."},
                     {step("Exit ahead. Cross to finish.", {area(16, 1, 15, 16)}),
                      step("Echo holding the plate. Move right through the gate.", {signal("holding_station")}),
                      step("Charge spent. If the Echo misses the plate, restart from Pause.", {echo()}),
                      step("Stand on the purple plate and press R (one charge).", {area(5, 8, 1, 1)}),
                      fallback("Move to the purple plate. One rewind charge; restart if used incorrectly.")}));
        // 0-5: retained signal and a timed traversal in separate rooms.
        result.push_back(training(
            room(5, "Timed and Persistent Signals")
                .setSpawn({564, 324})
                .setTemporalRules({900, 1, 2})
                .addTimedSwitch({"retained_relay",
                                 {1, 8},
                                 108,
                                 false,
                                 18.f,
                                 ActorFilter::PlayerOnly,
                                 ResetPolicy::PersistAcrossRewinds})
                .addDoor({"retained_gate",
                          {{15, 7}, {15, 8}, {15, 9}},
                          {LogicType::Direct, {{"retained_relay", false}}},
                          DoorStyle::Switch})
                .addVerticalWall(19, 1, 6)
                .addVerticalWall(19, 10, 16)
                .addTimedSwitch({"window_relay", {17, 8}, 150, true, 18.f, ActorFilter::PlayerOnly})
                .addDoor({"window_gate",
                          {{19, 7}, {19, 8}, {19, 9}},
                          {LogicType::Direct, {{"window_relay", false}}},
                          DoorStyle::Switch})
                .buildValidated(),
            5, "Timed and Persistent Signals",
            "Walk to far-left relay, E then R immediately. Cross the first gate and use the middle relay.",
            {"Far-left relay: E, then R (1.8s).", "Middle relay: E; cross within 2.5 sec."},
            {step("Both gates crossed. Walk to the green exit.", {area(20, 1, 11, 16)}),
             step("Timed gate open: move right now (2.5-second window).",
                  {area(16, 1, 3, 16), signal("window_relay")}),
             step("Press E at the middle relay; immediately move right through the timed gate.",
                  {area(16, 1, 3, 16)}),
             step("Retained signal verified. Move right through the first gate.",
                  {C::retainedSignal("retained_relay"), signal("retained_relay")}),
             step("Charge used. If the relay went dark, try again from the left.",
                  {echo(), signal("retained_relay", true)}),
             step("First relay active for 1.8s. Press R now; spawn is next to the gate.",
                  {signal("retained_relay")}),
             fallback("Walk left to the far relay. E activates it for 1.8s; R returns you near the gate.")}));
        result.push_back(training(
            room(6, "Role Restricted Devices")
                .addPressurePlate({"echo_plate", {3, 11}, PlateActorFilter::EchoOnly})
                .addSwitch({"agent_relay", {9, 8}, false, 18.f, ActorFilter::PlayerOnly})
                .addDoor({"role_gate",
                          {{15, 7}, {15, 8}, {15, 9}},
                          {LogicType::And, {{"echo_plate", false}, {"agent_relay", false}}},
                          DoorStyle::Switch})
                .buildValidated(),
            6, "Role Restricted Devices", "Record on the Echo plate; use E at the player relay.",
            {"Record on the purple plate; press R.", "Press E at the player-only relay."},
            {step("Gate crossed. Reach the exit.", {area(16, 1, 15, 16)}),
             step("Both signals active. Cross the open gate.", {signal("echo_plate"), signal("agent_relay")}),
             step("Your relay is on. Record a stop on the purple plate.",
                  {signal("agent_relay"), signal("echo_plate", true)}),
             step("Echo in position. Press E at the blue relay.", {signal("echo_plate")}),
             step("Watch the replay. Only an Echo can hold the purple plate.", {echo()}),
             fallback("Stand on the lower purple plate; press R so an Echo can hold it.")}));
        result.push_back(training(
            room(7, "Hazard Calibration")
                .addSwitch({"laser_relay", {12, 8}, false, 18.f})
                .addLaserBarrier({"laser_signal",
                                  {{15, 7}, {15, 8}, {15, 9}},
                                  LaserMode::SignalControlled,
                                  {LogicType::Direct, {{"laser_relay", false}}}})
                .addVerticalWall(19, 1, 6)
                .addVerticalWall(19, 10, 16)
                .addLaserBarrier(
                    {"laser_cycle", {{19, 7}, {19, 8}, {19, 9}}, LaserMode::Periodic, {}, 120, 240, 0})
                .buildValidated(),
            7, "Hazard Calibration",
            "E disables the first beam. Wait for green on the second beam; amber warns of activation.",
            {"Press E to disable the first laser.", "Cross the second beam when inactive."},
            {step("Both beams crossed. Reach the exit.", {area(20, 1, 11, 16)}),
             step("Wait in the gap. Cross on green. Amber means the beam is returning.", {area(16, 1, 3, 16)}),
             step("First beam disabled. Cross it and stop before the second beam.", {signal("laser_relay")}),
             fallback("Move to the blue relay; press E to disable the first laser.")}));
        result.push_back(training(
            createAnalysisLab(), 8, "Temporal Analysis",
            "Approach a device, F to inspect, SPACE to freeze or resume. F closes the panel.",
            {"Practice: F near a device, SPACE freeze.", "R at spawn; E at relay; cross safe beams."},
            {step("Exit ahead. Inspection practice is not required to extract.", {area(20, 1, 11, 16)}),
             step("Wait for the second beam to turn off, then cross.", {area(16, 1, 3, 16)}),
             step("Analysis practiced. F closes the panel; cross the gate and wait at the beam.",
                  {C::atLeast(K::AnalysisUsed, 1), signal("analysis_relay")}),
             step("F inspects. SPACE pauses the clock. F closes and resumes play.", {signal("analysis_relay")}),
             step("Move to the blue timed relay. Press E, then practice F / SPACE.", {echo()}),
             fallback("You start on the purple plate. Wait 2-3 seconds, then press R.")}));
        result.push_back(
            training(createSequenceLab(), 9, "Sequence Lock",
                     "F inspects the sequence. Record R01, then activate R03 and R02 in order.",
                     {"Record E at R01; press R.", "After R01 lights, E at R03, then R02."},
                     {step("Sequence accepted. Cross to the exit.", {signal("sequence_lock")}),
                      step("R03 is on. Check the order with F before using R02.",
                           {signal("sequence_a"), signal("sequence_c")}),
                      step("R01 accepted. Press E at R03 (middle relay).", {signal("sequence_a")}),
                      step("Wait for Echo to activate R01. Then E at R03, then R02.", {echo()}),
                      fallback("Walk to leftmost purple R01, press E to record the input, then R.")}));
        auto cargo = createCrateLab();
        cargo.temporalRules.maxEchoes = 1;
        result.push_back(training(
            std::move(cargo), 10, "Cargo Calibration",
            "Record an Echo on the lower plate. Push cargo onto the weight plate; walk around the crate.",
            {"Record on the lower plate; press R.", "Push the crate onto the weight plate."},
            {step("Cargo authorized. Walk around the crate and cross the gate.",
                  {signal("weight"), signal("echo_hold")}),
             step("Weight registered. Check that the Echo is still on its plate.", {signal("weight")}),
             step("Push the crate right onto the weight plate; walk around it after.", {echo()}),
             fallback("Move down to the purple plate and press R to leave an Echo.")}));
        result.push_back(training(
            createMovingBarrierLab(), 11, "Moving Barrier",
            "Record E at the Echo relay; activate the player relay. Observe moving barriers before crossing.",
            {"Record E at purple relay; press R.", "E at blue relay; avoid moving barriers."},
            {step("Both relays active. Watch the moving barriers and cross when clear.",
                  {signal("mobile_echo"), signal("mobile_player")}),
             step("Blue relay ready. Check when the purple relay receives E.", {signal("mobile_player")}),
             step("Press E at the blue relay. Watch for the recorded E.", {echo()}),
             fallback("Go to the upper purple relay. Press E to record, then press R.")}));
        auto oneWay = createOneWayLab();
        oneWay.walls.erase(std::remove_if(oneWay.walls.begin(), oneWay.walls.end(),
                                          [](auto p){ return p.x == 15 && p.y >= 12 && p.y <= 14; }),
                           oneWay.walls.end());
        oneWay.passageGates.push_back({"return_passage", {{15, 12}, {15, 13}, {15, 14}}, PassageKind::Left});
        result.push_back(
            training(std::move(oneWay), 12, "One-way Gate",
                     "Cross the right arrow. Reverse travel is blocked; use the lower left arrow to return.",
                     {"Record on lower purple plate; press R.", "Cross right arrow; lower lane returns."},
                     {step("Exit ahead. Walk to extraction.", {area(20, 1, 11, 16)}),
                      step("Right arrow blocks return. Use the lower left-arrow lane to go back if needed.",
                           {area(16, 1, 3, 16)}),
                      step("Cross with the upper arrow. Check the Echo plate before leaving.", {echo()}),
                      fallback("Move down to the purple plate, then press R.")}));
        result.push_back(
            training(createTemporalGateLab(), 13, "Temporal Barrier",
                     "Record movement into the Echo-only passage, then rewind and use the player-only lane.",
                     {"Hold D against purple gate for 4s; R.", "Take the lower cyan player-only lane."},
                     {step("Remote plate active. Take the lower gate to the exit.", {signal("echo_remote")}),
                      step("Watch your Echo move past the purple barrier. Use the cyan lane.", {echo()}),
                      fallback("Hold D from spawn for 4 seconds even when blocked; then press R.")}));
        result.push_back(training(
            createSignalLogicLab(), 14, "Composite Signals",
            "Inspect with F. XOR needs one input; NOT inverts; quorum needs two signals.",
            {"Record on lower purple plate; press R.", "E at left relay only; right relay OFF."},
            {step("Authorization ready. Cross to extraction.", {signal("AUTH LATCH"), signal("EXCLUSIVE")}),
             step("Compare XOR and NOT B with F. Turn B off and compare again.", {signal("b")}),
             step("Turn on the left relay only. Echo plus left relay meet quorum (2).", {echo()}),
             fallback("Move down to purple plate, press R. Then activate only the left relay.")}));
        result.push_back(training(
            createIntegratedLab(), 15, "Integrated Exercise",
            "Optional evaluation: combine cargo, ordered relays and the two temporal lanes.",
            {"Record 4s right; R; take lower lane.", "Push cargo onto plate, then E at relay."},
            {step("Cargo and Echo authorized. Cross the cyan, arrow and laser gates.",
                  {signal("CARGO AUTH"), signal("echo_remote")}),
             step("Cargo on plate. Walk around it and press E at the timed relay.", {signal("weight")}),
             step("Remote lane occupied. Line up behind the crate on the lower lane.", {signal("echo_remote")}),
             step("Move down. Push cargo right onto the weight plate.", {echo()}),
             fallback("Hold D from spawn for 4 seconds against purple gate; press R.")}));
        return result;
    }
} // namespace LevelDefinitions
