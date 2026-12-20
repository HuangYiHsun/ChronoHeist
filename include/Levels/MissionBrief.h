#pragma once
#include "LevelData.h"

#include <string>
#include <vector>
#include <sstream>

struct MissionBrief {
        std::string situation;
        std::vector<std::string> objectives;
};

inline std::string temporalConstraintLine(const LevelData &level){
    if (level.chapter == 10 && level.id == 8)
        return "FREE EXPLORATION / NO TIMER";
    const auto &rules = level.temporalRules;
    std::ostringstream time;
    time << rules.loopTicks / 60.0;
    return "LOOP " + time.str() + "s / ECHO " + std::to_string(rules.maxEchoes) + " / REWINDS " +
           (rules.maxRewinds ? std::to_string(*rules.maxRewinds) : std::string("UNLIMITED"));
}

// Runtime tasks are the canonical mandatory objectives. Extraction is always required.
inline MissionBrief missionBrief(const LevelData &level){
    MissionBrief result;
    if (level.chapter == 10 && level.id == 8)
        return {"Explore freely. Four traces remain. Leave at any time.", {"Reach the extraction point."}};
    if (level.chapter == 0){
        static constexpr const char *lessons[] = {
            "Record your movement in a safe simulation.",   "Two stations must stay occupied together.",
            "A console responds to a single key press.",    "The clock resets. Spent charges do not.",
            "Some relays remember their remaining time.",   "The scanner separates you from a replay.",
            "Two beams use different safety controls.",     "Inspect a live circuit without losing time.",
            "The controller remembers activation order.",   "Cargo weight and body weight differ.",
            "Moving equipment follows a fixed cycle.",      "The return lane runs in reverse.",
            "Your Echo can cross a restricted lane.",       "Compare live inputs with stored output.",
            "Optional field exercise. Combine your skills."};
        result.situation =
            level.id >= 1 && level.id <= 15 ? lessons[level.id - 1] : "AION temporal calibration exercise.";
        if (level.id == 1)
            result.objectives = {"Move with WASD. Stop on the plate.", "Press R and cross with your Echo."};
        if (level.id == 2)
            result.objectives = {"Record one plate per rewind.", "Let both Echoes hold the gate."};
        if (level.id == 3)
            result.objectives = {"Stand beside the console and press E.", "Watch the gate respond."};
        for (const auto &instruction : level.trainingBrief)
            result.objectives.push_back(instruction);
    } else if (level.chapter == 1){
        switch (level.id){
            case 1:
                result.situation = "Two checkpoints share one guard post.";
                break;
            case 2:
                result.situation = "The service wing has one recording channel.";
                break;
            case 3:
                result.situation = "Dispatch has suspended departures during surveillance.";
                break;
            case 4:
                result.situation = "The west booth controls shift access.";
                break;
            case 5:
                result.situation = "Traffic interrupts archive access.";
                break;
        }
    } else if (level.chapter == 2){
        switch (level.id){
            case 1:
                result.situation = "The uplink needs a call and a separate reply.";
                break;
            case 2:
                result.situation = "Bridge both channels, then isolate one at the final gate.";
                break;
            case 3:
                result.situation = "Capture the live voice before isolating its channel.";
                break;
            case 4:
                result.situation = "Transfer control from primary to backup.";
                break;
            case 5:
                result.situation = "Compare a live index with an offline arrival log.";
                break;
            case 6:
                result.situation = "Log the overlap and clear the upstream carrier.";
                break;
        }
    } else if (level.chapter == 3){
        const char *situations[] = {"Two time reserves share a single supply.",
                                    "The second window needs a quiet first channel.",
                                    "Two sealed wings preserve separate authorizations.",
                                    "Personnel access reverses after a database read.",
                                    "Separate a fading carrier from its residual trace.",
                                    "A retained seal and a live index protect the file."};
        if (level.id >= 1 && level.id <= 6)
            result.situation = situations[level.id - 1];
    } else if (level.chapter == 4){
        const char *situations[] = {"Intake reports an empty ward. A distress call says otherwise.",
                                    "A ruptured scrubber has tripped two timed safety cutouts.",
                                    "A transmission is blocking the triage return channel.",
                                    "The ward pump cannot restart under full pressure.",
                                    "One reserve supplies the ward and the preservation vault.",
                                    "Emergency power is unstable. Both feeds are losing capacity."};
        if (level.id >= 1 && level.id <= 6)
            result.situation = situations[level.id - 1];
    } else if (level.chapter == 5){
        const char *situations[] = {"The reference must go dark and return. F + SPACE pauses inspection.",
                                    "A live splice belongs between recorded reels. F shows the lock order.",
                                    "The key survives R. The selector routes north when off and east when on.",
                                    "Separate two recorded flashes with darkness. Sign between them.",
                                    "The model outlasts its source. A later original can expose a deviation.",
                                    "The transcript survives R. Answer between calls, then clear both lines."};
        if (level.id >= 1 && level.id <= 6)
            result.situation = situations[level.id - 1];
    } else if (level.chapter == 8 && level.id == 1){
        result.situation = "Relay conflict. Dual protection at intake overloads the lower rail.";
    } else if (level.chapter == 8 && level.id == 2){
        result.situation = "Backup plant. Two feeds carry the load. Each branch needs a spare line.";
    } else if (level.chapter == 8 && level.id == 3){
        result.situation = "Stamp a sample. The stamp lasts until R. The live arm blocks dispatch.";
    } else if (level.chapter == 8 && level.id == 4){
        result.situation = "Rebuild the incident order. The west report survives a rewind.";
    } else if (level.chapter == 8 && level.id == 5){
        result.situation = "Certify a two-feed route. Proof lasts until R. Drive must yield.";
    } else if (level.chapter == 8 && level.id == 6){
        result.situation = "The badge survives R. Sign a live query. The seal holds until R.";
    } else if (level.chapter == 10 && level.id == 7){
        result.situation = "Capture a reference, then test the host alone. Trace lasts until R.";
    } else if (level.chapter == 9 && level.id == 1){
        result.situation = "The west log survives R. Isolate the signing desk on reserve power.";
    } else if (level.chapter == 9 && level.id == 2){
        result.situation = "Review the core. West releases the loop. East keeps the core running.";
    } else if (level.chapter == 9 && level.id == 3){
        const auto &cue = level.transition.entryCue;
        result.situation = cue == "ch09_03_a_entry"   ? "Keep air moving until the refuge is sealed."
                           : cue == "ch09_03_b_entry" ? "Both banks need continuous support during handover."
                           : cue == "ch09_03_c_entry"
                               ? "Separate the ward from the powered cell before sealing it."
                               : "Move verified minds off the loop.";
    } else if (level.chapter == 7){
        static const char *const lines[] = {
            "Quarantine: the west recorder reverses entry power to the return.",
            "Isolation: the live feed powers the copy rail. The far stop stores contact.",
            "Transfer: north feeds the spur and west buffer. Dispatch needs north clear.",
            "Comms: a damaged return line needs the staff filter's backup contact.",
            "Offline shop: the upper drawing and lower mirror share a west stop.",
            "Exchange: ground on the south rail lets the east carrier reach its dock."};
        if (level.id >= 1 && level.id <= 6)
            result.situation = lines[level.id - 1];
    } else if (level.chapter == 6){
        static const char *const lines[] = {
            "Weigh the load before routing it to the bus.",
            "The brake must catch within one bypass cycle.",
            "The crane lifts on playback. Dispatch accepts a load after release.",
            "Charge the reserve before disconnecting the oxygen feed.",
            "The index aligns the loaded reader. Isolation permits a local read.",
            "Recall closes freight access. The return arm waits for a cleared call."};
        if (level.id >= 1 && level.id <= 6)
            result.situation = lines[level.id - 1];
    } else if (level.chapter == 10)
        result.situation = level.id == 6   ? "Test each feed in isolation."
                           : level.id == 4 ? "Compare the same three signals in both directions."
                           : level.id == 5 ? "Test whether the ward can survive a local disconnect."
                           : level.id == 3 ? "The desk key survives a reset. The notes do not."
                           : level.id == 1 ? "The courier never checked out of the sealed stacks."
                                           : "Compare a live sample with its quiet baseline.";
    if (result.situation.empty())
        result.situation = "Sector operation.";
    for (const auto &objective : level.runtime.objectives)
        result.objectives.push_back(objective.text);
    result.objectives.push_back("Reach the extraction point.");
    return result;
}

// Word wrapping keeps objective text readable instead of shrinking long sentences.
inline std::vector<std::string> missionBriefLines(const std::string &text, std::size_t maxColumns){
    std::vector<std::string> lines;
    std::istringstream words(text);
    std::string line, word;
    while (words >> word){
        if (!line.empty() && line.size() + 1 + word.size() > maxColumns){
            lines.push_back(line);
            line.clear();
        }
        if (!line.empty())
            line += ' ';
        line += word;
    }
    if (!line.empty())
        lines.push_back(line);
    return lines;
}
