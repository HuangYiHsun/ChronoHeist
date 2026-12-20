#pragma once
#include "Narrative/TimelineStore.h"
#include "Narrative/TerminalProfile.h"

#include <array>
#include <string_view>

namespace chrono {
    enum class ArchiveSection { Research, Personnel, Timeline, Classified, Achievements };
    enum class ArchiveRule { Level, Secret, Evidence, Qualification, Ending, AllEndings, Gameplay };

    struct ArchiveEntry{
            const char *id;
            ArchiveSection section;
            const char *title;
            const char *text;
            ArchiveRule rule;
            int chapter = 0, stage = 0;
            bool hidden = false;
    };

    inline constexpr ArchiveEntry archiveEntries[] = {{"research.training", ArchiveSection::Research,
                                                       "Temporal Calibration",
                                                       "CALIBRATION BULLETIN | Purpose: verify the operative's temporal equipment before deployment. The recording begins at the start of a loop; a rewind restores the starting position and leaves a replay of the recorded actions. Operators must verify movement and relay response before entering an active sector. Qualification confirms equipment operation, not the safety of an extended deployment.",
                                                       ArchiveRule::Level, 0, 1},
                                                      {"research.echo", ArchiveSection::Research,
                                                       "Echo Protocol",
                                                       "FIELD PROTOCOL | A recording reproduces the operative's movement and interactions in their original order. When the recording ends, the Echo holds its final position. Coordinate access with the replay rather than treating it as an independently controlled unit. Observe the local Echo and rewind limits before planning a route.",
                                                       ArchiveRule::Level, 0, 2},
                                                      {"research.signal", ArchiveSection::Research,
                                                       "Temporal Anomaly",
                                                       "INCIDENT EXTRACT | Security records recovered during the first deployment contain inconsistent time references. The local access controller retains entries that do not agree with the observed sequence. Preserve the original record without correction. The source of the discrepancy remains unresolved; the entry alone does not identify its cause.",
                                                       ArchiveRule::Level, 1, 3},
                                                      {"personnel.agent", ArchiveSection::Personnel, "Agent",
                                                       "DEPLOYMENT FILE | Assignment: rescue and restoration of facility access. The operative is issued calibrated temporal equipment and receives instructions through the mission communications channel. Access is limited by current qualifications. Personal history is not included in this operational copy.",
                                                       ArchiveRule::Level, 0, 1},
                                                      {"personnel.eileen", ArchiveSection::Personnel, "EILEEN",
                                                       "CONTACT FILE | EILEEN provides mission briefings, equipment calibration instructions and guidance during deployment. Her communications constitute the authorized operational channel. This copy contains only information required for field coordination; private research and personnel history are not attached.",
                                                       ArchiveRule::Level, 0, 1},
                                                      {"personnel.iris", ArchiveSection::Personnel, "IRIS",
                                                       "SYSTEM CONTACT | IRIS identifies itself as an artificial intelligence monitoring the facility. Its transmission was recovered from an anomalous local channel. The source and purpose of the interruption remain under investigation. Preserve the original signal record alongside this entry.",
                                                       ArchiveRule::Level, 2, 3, true},
                                                      {"personnel.mara", ArchiveSection::Personnel, "Mara Lin",
                                                       "Engineer and survivor of the facility incident.",
                                                       ArchiveRule::Level, 4, 3, true},
                                                      {"personnel.vale", ArchiveSection::Personnel,
                                                       "Dr. Adrian Vale",
                                                       "RESEARCH PERSONNEL | Dr. Adrian Vale is identified in the surviving AION research archive as lead researcher. The recovered subject record bears his attribution. Portions of the original register are unavailable. This file establishes authorship and role, not the identity of the operative.",
                                                       ArchiveRule::Level, 3, 6, true},
                                                      {"classified.previous", ArchiveSection::Classified, "Previous Agent", "FIELD RECORD | An earlier operative left a record of an assignment whose logged history did not match the remembered sequence. The original fragment has been retained without reconstruction. Compare it with the security access history; missing portions remain unavailable.",
                                                       ArchiveRule::Secret, 0, 1, true},
                                                      {"classified.residual", ArchiveSection::Classified,
                                                       "Residual Signal",
                                                       "EXPERIMENT 017 | A cognitive reading remains detectable after a rewind, even when ordinary local state has reset. The retained component is recorded separately from the transient carrier. The surviving observation establishes persistence but does not establish its cause or the identity of its source.",
                                                       ArchiveRule::Evidence, 0, int(Evidence::H02), true},
                                                      {"classified.eileen", ArchiveSection::Classified,
                                                       "Private Research",
                                                       "PRIVATE WORKSPACE | EILEEN kept research notes apart from the public archive. The surviving entries question whether the official records provide a complete account of the experiment. The missing context must not be reconstructed as fact. Retain the notes with the original private index.",
                                                       ArchiveRule::Secret, 0, 3, true},
                                                      {"classified.copy", ArchiveSection::Classified,
                                                       "The First Copy",
                                                       "Evidence of autonomous reconstructed consciousness.",
                                                       ArchiveRule::Evidence, 0, int(Evidence::H04), true},
                                                      {"classified.isolation", ArchiveSection::Classified,
                                                       "Isolation Plan",
                                                       "A technical proposal for isolating the core.",
                                                       ArchiveRule::Evidence, 0, int(Evidence::H05), true},
                                                      {"classified.separation", ArchiveSection::Classified,
                                                       "Separation Protocol",
                                                       "Technical evidence for separating consciousness from the core.",
                                                       ArchiveRule::Evidence, 0, int(Evidence::H06), true},
                                                      {"classified.validation", ArchiveSection::Classified,
                                                       "Independent Will",
                                                       "Independent consciousness verification was completed.",
                                                       ArchiveRule::Secret, 0, 7, true},
                                                      {"achievement.first", ArchiveSection::Achievements,
                                                       "First Steps", "Complete the first calibration.",
                                                       ArchiveRule::Level, 0, 1},
                                                      {"achievement.training", ArchiveSection::Achievements,
                                                       "Qualified Agent",
                                                       "Complete all required calibrations in one timeline.",
                                                       ArchiveRule::Qualification},
                                                      {"achievement.operation", ArchiveSection::Achievements,
                                                       "First Deployment",
                                                       "Complete the first field operation.",
                                                       ArchiveRule::Level, 1, 1},
                                                      {"achievement.discovery", ArchiveSection::Achievements,
                                                       "Beyond the Assignment", "Complete a hidden sector.",
                                                       ArchiveRule::Secret, 0, 0, true},
                                                      {"achievement.ending-a", ArchiveSection::Achievements,
                                                       "Break the Cycle",
                                                       "An outcome recorded in the timeline archive.",
                                                       ArchiveRule::Ending, 0, int(Ending::A), true},
                                                      {"achievement.ending-b", ArchiveSection::Achievements,
                                                       "Eternal Guardian",
                                                       "An outcome recorded in the timeline archive.",
                                                       ArchiveRule::Ending, 0, int(Ending::B), true},
                                                      {"achievement.ending-c", ArchiveSection::Achievements,
                                                       "The Exile",
                                                       "An outcome recorded in the timeline archive.",
                                                       ArchiveRule::Ending, 0, int(Ending::C), true},
                                                      {"achievement.ending-d", ArchiveSection::Achievements,
                                                       "Stolen Tomorrow",
                                                       "An outcome recorded in the timeline archive.",
                                                       ArchiveRule::Ending, 0, int(Ending::D), true},
                                                      {"achievement.rewind", ArchiveSection::Achievements,
                                                       "Second Chance",
                                                       "Complete an operation after a successful rewind.",
                                                       ArchiveRule::Gameplay, 0,
                                                       int(GameplayAward::RewindClear)},
                                                      {"achievement.echo-team", ArchiveSection::Achievements,
                                                       "Together in Time",
                                                       "Complete an operation with two or more simultaneous Echoes recorded during the attempt.",
                                                       ArchiveRule::Gameplay, 0, int(GameplayAward::EchoTeam)},
                                                      {"achievement.no-rewind", ArchiveSection::Achievements,
                                                       "Single Pass",
                                                       "Complete an operation without rewinding.",
                                                       ArchiveRule::Gameplay, 0, int(GameplayAward::NoRewind)},
                                                      {"achievement.all", ArchiveSection::Achievements,
                                                       "Every Tomorrow", "All outcomes have been recorded.",
                                                       ArchiveRule::AllEndings, 0, 0, true}};

    inline const ArchiveEntry *archiveEntry(std::string_view id){
        for (const auto &e : archiveEntries)
            if (id == e.id)
                return &e;
        return nullptr;
    }

    inline bool archiveEarned(const TimelineStore &store, const ArchiveEntry &e){
        if (store.permanentRecords.count(e.id))
            return true;
        if (e.rule == ArchiveRule::Gameplay)
            return store.gameplayAwards.count(GameplayAward(e.stage)) != 0;
        if (e.rule == ArchiveRule::Ending)
            return store.endings.contains(Ending(e.stage));
        if (e.rule == ArchiveRule::AllEndings)
            return store.endings.secretEpilogueAvailable();
        for (const auto &t : store.timelines){
            const auto &s = t.current;
            switch (e.rule){
                case ArchiveRule::Level:
                    if (s.progress.completed.count({e.chapter, e.stage}))
                        return true;
                    break;
                case ArchiveRule::Secret:
                    if (e.stage ? s.story.secretCompleted(e.stage) : s.story.anySecretCompleted())
                        return true;
                    break;
                case ArchiveRule::Evidence:
                    if (s.story.hasEvidence(Evidence(e.stage)))
                        return true;
                    break;
                case ArchiveRule::Qualification: {
                    bool all = true;
                    for (int i = 1; i <= 14; ++i)
                        all = all && s.progress.completed.count({0, i});
                    if (all)
                        return true;
                    break;
                }
                default:
                    break;
            }
        }
        return false;
    }

    struct ArchiveView {
            std::string id, title, text;
            bool unlocked = false, read = false;
    };

    inline std::vector<ArchiveView> archiveView(const TimelineStore &store, ArchiveSection section){
        std::vector<ArchiveView> out;
        for (const auto &e : archiveEntries)
            if (e.section == section){
                bool unlocked = archiveEarned(store, e);
                // Hidden documents are absent. Hidden achievements expose only anonymous slots.
                if (!unlocked && e.hidden && section != ArchiveSection::Achievements)
                    continue;
                out.push_back({unlocked ? e.id : "", unlocked || !e.hidden ? e.title : "???",
                               unlocked ? e.text : "", unlocked,
                               unlocked && store.archiveRead.count(e.id) != 0});
            }
        if (store.active < store.timelines.size()){
            const auto &snap = store.timelines[store.active].current;
            for (const auto &p : terminalProfiles){
                const auto group =
                    p.kind == TerminalKind::Personnel
                        ? ArchiveSection::Personnel
                        : (p.chapter == 10 || p.kind == TerminalKind::Private ? ArchiveSection::Classified
                                                                              : ArchiveSection::Research);
                if (group == section && snap.intel.count(p.id))
                    out.push_back({p.id, p.title, p.body, true, snap.intelRead.count(p.id) != 0});
            }
        }
        return out;
    }

    struct TimelineArchiveView {
            std::size_t index;
            bool active;
            std::size_t completedTraining, completedMissions;
            std::vector<std::string> checkpoints;
            std::string name;
    };

    inline std::vector<TimelineArchiveView> timelineArchiveView(const TimelineStore &store){
        std::vector<TimelineArchiveView> out;
        for (std::size_t i = 0; i < store.timelines.size(); ++i){
            const auto &t = store.timelines[i];
            TimelineArchiveView v{i, i == store.active, 0, 0, {}, t.name};
            for (auto id : t.current.progress.completed){
                if (id.chapter == 0)
                    ++v.completedTraining;
                else if (id.chapter >= 1 && id.chapter <= 9)
                    ++v.completedMissions;
            }
            // Internal checkpoint IDs stay in the action payload, not display text.
            for (const auto &c : t.checkpoints)
                if (!finaleReceipt(c.id))
                    v.checkpoints.push_back(c.id);
            out.push_back(std::move(v));
        }
        return out;
    }

}
