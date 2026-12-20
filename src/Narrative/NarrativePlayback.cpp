#include "Narrative/NarrativePlayback.h"

#include <type_traits>

namespace chrono {
    namespace {
        // Entry, event and debrief share the physical location, even when the speaker/channel changes.
        const char *backdrop(LevelID level){
            const int stage = level.stage;
            switch (level.chapter){
                case 1:
                    return stage == 5 ? "ui_scene_arrivals" : "ui_scene_checkpoint";
                case 2:
                    if (stage == 5)
                        return "ui_scene_arrivals";
                    return stage == 3 || stage == 6 ? "ui_scene_receiver" : "ui_scene_distribution";
                case 3:
                    return stage == 4 || stage == 6 ? "ui_scene_specimens" : "ui_scene_cognition";
                case 4:
                    return stage == 1 || stage == 3 ? "ui_scene_triage" : "ui_scene_support";
                case 5:
                    return stage >= 5 ? "ui_zero_chamber" : "ui_zero_vault";
                case 6:
                    return stage == 4 ? "ui_scene_annex" : "ui_scene_cargo";
                case 7: {
                    static const char *const sites[] = {"ui_scene_ratchet",  "ui_scene_split",
                                                        "ui_scene_trunk",    "ui_scene_break",
                                                        "ui_scene_workshop", "ui_scene_exchange"};
                    if (stage >= 1 && stage <= 6)
                        return sites[stage - 1];
                    break;
                }
                case 8:
                    return stage <= 3 ? "ui_scene_relay_booth" : "ui_scene_core_library";
                case 9:
                    return "ui_scene_core_vault";
                case 10:
                    switch (stage){
                        case 1:
                            return "ui_scene_courier";
                        case 2:
                            return "ui_scene_cognition";
                        case 3:
                            return "ui_scene_office";
                        case 4:
                            return "ui_zero_chamber";
                        case 5:
                            return "ui_scene_support";
                        case 6:
                            return "ui_scene_cargo";
                        case 7:
                            return "ui_scene_response_lab";
                        case 8:
                            return "ui_scene_still_training";
                    }
            }
            return "ui_bg01_training";
        }
    }

    NarrativeCatalog trainingNarrative(const LevelCatalogData &levels){
        // Introductory draft only: do not expose the Agent's identity or EILEEN's origin.
        std::vector<NarrativeScene> scenes;
        std::vector<NarrativeBinding> bindings;
        auto addFor = [&](int chapter, int stage, NarrativeTrigger trigger, const char *cue,
                          std::vector<NarrativeBeat> beats,
                          NarrativeChannel channel = NarrativeChannel::Secure){
            const LevelID level{chapter, stage};
            if (std::none_of(levels.levels.begin(), levels.levels.end(), [&](const LevelData &l){
                    return l.chapter == chapter && l.id == stage && !l.placeholder;
                }))
                return;
            const auto sceneId =
                std::string(cue) + (chapter == 10 && (stage == 4 || stage == 5 || stage == 6) &&
                                            std::string(cue) == "collect_evidence"
                                        ? "_h0" + std::to_string(stage)
                                        : "");
            scenes.push_back({sceneId, std::move(beats),
                              trigger == NarrativeTrigger::Completion ? NarrativeRepeat::EveryTrigger
                                                                      : NarrativeRepeat::OncePerVisit,
                              true, channel, backdrop(level)});
            bindings.push_back({level, trigger, cue, sceneId});
        };
        auto add = [&](int stage, NarrativeTrigger trigger, const char *cue, std::vector<NarrativeBeat> beats){
            addFor(0, stage, trigger, cue, std::move(beats));
        };
        using D = DialogueBeat;
        add(1, NarrativeTrigger::Entry, "training01_entry",
            {TitleBeat{"AION / 2147", "SIMULATION AND CALIBRATION"},
             D{"EILEEN", "Agent? Can you hear me? You're in the training facility."},
             D{"Agent", "Where am I? I can't remember getting here."},
             D{"EILEEN",
               "You're part of a rescue operation. We need to restore control of the facility and reach the trapped researchers."},
             D{"EILEEN", "First, calibrate your temporal equipment. The chamber is a simulation."}});
        add(1, NarrativeTrigger::Completion, "training01_complete",
            {D{"EILEEN",
               "Calibration confirmed. Your Echo reproduced the recorded actions while you moved independently."},
             D{"EILEEN", "That synchronization is how we will get past the facility's security systems."},
             D{"Agent", "Then let's get to the researchers."}});
        add(2, NarrativeTrigger::Entry, "training02_entry",
            {D{"EILEEN", "This calibration tests synchronization across multiple recordings."},
             D{"Agent", "I'll coordinate the Echoes."}});
        add(2, NarrativeTrigger::Completion, "training02_complete",
            {D{"EILEEN", "Synchronization confirmed. The next access protocol is authorized."}});
        add(3, NarrativeTrigger::Entry, "training03_entry",
            {D{"EILEEN",
               "This simulation reproduces the facility's security controls. Restore access without losing your synchronization."}});
        add(3, NarrativeTrigger::Completion, "training03_complete",
            {D{"EILEEN", "Security calibration confirmed. Your equipment is ready for the next operation."}});
        const char *trainingInstructions[] = {
            "This chamber has one recording slot and one rewind charge. Stand on the Echo-only holding plate, record, then rewind and reach extraction before the timer expires. Restart if you exhaust the charge.",
            "The first relay retains its remaining time when you rewind. Walk to the far-left relay, press E, then immediately R. It lasts only 1.8 seconds, but rewind returns you near the first gate without clearing the signal. Use E at the middle relay and cross within 2.5 seconds.",
            "Purple devices accept only recorded Echo actions. Cyan devices accept only your present body. Leave an Echo on the purple plate and operate the cyan relay yourself.",
            "The first laser responds to its control relay. The second cycles on its own. Cross only while the beam is inactive; amber warns that it will soon reactivate.",
            "You can inspect nearby mechanisms with F. While inspecting, press SPACE to freeze all simulation, including your timer and Echoes. Press SPACE again or F to resume. You start on the Echo plate; wait, then R and use the relay. Inspection practice is optional for extraction.",
            "The sequence controller requires rising signals in a specific order. Inspect it with F. Record the first relay for your Echo, then operate the remaining relays in order.",
            "Walk into a cargo crate to push it onto the weight plate. An Echo must maintain the other channel. Leave room to walk around the crate after positioning it.",
            "Moving barriers can block your path. Coordinate the two control relays, then observe the movement cycle and cross when the route is clear.",
            "Arrow gates permit travel only in the indicated direction. The lower passage provides a separate return route. Use the Echo plate to authorize extraction.",
            "The upper passage accepts Echoes only, the lower one accepts you. Record movement toward the upper passage, rewind, and use the lower lane while your Echo reaches the remote plate.",
            "Inspect the signal processor. Exclusive OR requires one active input; NOT reverses the input; a quorum counts active inputs. A latch can retain a successful authorization until rewind.",
            "This optional evaluation combines cargo handling, ordered signals, timed access and actor-specific passages. Apply the training you have already completed."};
        const char *trainingResults[] = {
            "Temporal limits calibrated. Your remaining charges are now part of every mission plan.",
            "Timed access exercise complete. Remember: a retained relay can survive a rewind.",
            "Actor-specific authorization verified.",
            "Laser timing and bypass procedure verified.",
            "Analysis exercise complete. Remember: F inspects and SPACE freezes the simulation.",
            "Ordered authorization verified.",
            "Cargo and weight authorization verified.",
            "Moving barrier traversal verified.",
            "Directional passage authorization verified.",
            "Temporal passage synchronization verified.",
            "Composite signal authorization verified.",
            "Integrated exercise complete. All mandatory qualifications are independent of this evaluation."};
        for (int id = 4; id <= 15; ++id){
            const auto base = "training" + (id < 10 ? std::string("0") : std::string()) + std::to_string(id);
            add(id, NarrativeTrigger::Entry, (base + "_entry").c_str(),
                {D{"EILEEN", trainingInstructions[id - 4]}});
            add(id, NarrativeTrigger::Completion, (base + "_complete").c_str(),
                {D{"EILEEN", trainingResults[id - 4]}});
        }
        addFor(
            1, 1, NarrativeTrigger::Entry, "ch01_01_entry",
            {D{"EILEEN", "Agent, the outer security wing is still sealed. I need you to restore local access."},
             D{"Agent", "This isn't another simulation?"},
             D{"EILEEN",
               "No. The people inside are depending on us. Your equipment is calibrated. I'll monitor the channel."}});
        addFor(1, 1, NarrativeTrigger::Completion, "ch01_01_complete",
               {D{"EILEEN", "Both checkpoints logged your badge. The last guard left a shift unfinished."},
                D{"Agent", "No response from the guards?"},
                D{"EILEEN", "Not yet. Keep moving. We may have better luck deeper inside."}});
        addFor(1, 2, NarrativeTrigger::Entry, "ch01_02_entry",
               {D{"EILEEN",
                  "The service crew used to patrol this gallery. Their rounds kept both sections running."},
                D{"EILEEN",
                  "Only one recording channel is responding. Each new recording replaces the previous one."},
                D{"Agent", "Then one recording has to service both relays, in the right order."}});
        addFor(1, 2, NarrativeTrigger::Completion, "ch01_02_complete",
               {D{"Agent", "Watching myself take the same steps is going to take some getting used to."},
                D{"EILEEN",
                  "The recording follows your previous actions. It doesn't adapt to what you're doing now."},
                D{"Agent", "Right. I can't expect it to improvise."}});
        addFor(
            1, 3, NarrativeTrigger::Entry, "ch01_03_entry",
            {D{"EILEEN",
               "The next corridor has dropped off the monitoring network. There should be a local station beyond it."},
             D{"Agent", "I'll find out what happened to the signal."},
             D{"EILEEN",
               "Read the incident report. Dispatch will only clear you once the approach is empty."}});
        addFor(
            1, 3, NarrativeTrigger::Completion, "ch01_03_complete",
            {D{"Agent",
               "The station recorded the same interruption more than once. These timestamps don't make sense."},
             D{"EILEEN",
               "The network is unstable. Save the report. We're at a safe boundary before the next security sector."}});
        addFor(1, 4, NarrativeTrigger::Entry, "ch01_04_entry",
               {D{"EILEEN", "West security used to admit the east shift. Now both booths are unattended."},
                D{"Agent", "Understood. I'll keep the channels synchronized."}});
        addFor(
            1, 4, NarrativeTrigger::Completion, "ch01_04_complete",
            {D{"EILEEN",
               "Secondary authorization restored. The station beyond this sector should have an access history."},
             D{"Agent", "Maybe we'll finally find someone who can tell us what's going on."}});
        addFor(
            1, 5, NarrativeTrigger::Entry, "ch01_05_entry",
            {D{"Agent", "This whole station is empty."},
             D{"EILEEN",
               "The archive stops accepting traffic during arrivals. Pull its register when the platform clears."},
             D{"EILEEN",
               "There is also a separate service log terminal in the maintenance wing. Check it if you have time."}});
        addFor(
            1, 5, NarrativeTrigger::Completion, "ch01_05_complete",
            {D{"Agent", "One hundred and twenty-seven access attempts. All under my credential."},
             D{"EILEEN",
               "The access history may be corrupted. We need an independent source before drawing conclusions."},
             D{"Agent", "I don't remember any of them."},
             D{"EILEEN", "I know. Let's restore communications before we go any further."}});
        addFor(
            1, 5, NarrativeTrigger::Event, "discover_h01",
            {D{"Agent",
               "There is a maintenance access record here. It points to a passage outside the normal security route."},
             D{"EILEEN",
               "Coordinates stored. Open Secret Sectors in the Campaign terminal when you return to the Operation Center."}});
        addFor(
            10, 1, NarrativeTrigger::Entry, "h01_entry",
            {D{"Agent", "This is the passage from the security record."},
             D{"EILEEN",
               "A courier signed in here twice. Once at the stacks, once at the return hatch. The handwriting looks familiar."}});
        addFor(
            10, 1, NarrativeTrigger::Completion, "h01_complete",
            {D{"Agent",
               "Different routes. The same credential. Some records end before the assignment was completed."},
             D{"EILEEN", "That is evidence of earlier attempts, not an explanation of what you are."},
             D{"Agent", "Then we will keep looking."}});
        addFor(
            2, 1, NarrativeTrigger::Entry, "ch02_01_entry",
            {D{"EILEEN",
               "The relay station should connect us to the inner facility. The receiver expects a reply after you bring the uplink online."},
             D{"Agent", "Then we can finally ask someone what happened here."}});
        addFor(2, 1, NarrativeTrigger::Completion, "ch02_01_complete",
               {D{"EILEEN", "The uplink is responding, but the return channel is damaged."},
                D{"Agent", "There is something on that frequency. It isn't just static."}});
        addFor(2, 2, NarrativeTrigger::Entry, "ch02_02_entry",
               {D{"EILEEN", "The bridge needs both carriers. The final gate accepts either one on its own."},
                D{"Agent", "I'll restore the connection locally."}});
        addFor(2, 2, NarrativeTrigger::Completion, "ch02_02_complete",
               {D{"Agent", "That signal repeats between the interference bursts."},
                D{"EILEEN", "We need a clean recording before we can identify its source."}});
        addFor(2, 3, NarrativeTrigger::Entry, "ch02_03_entry",
               {D{"EILEEN",
                  "Find the source of the second channel. The analyzer only listens while the line is live."}});
        addFor(2, 3, NarrativeTrigger::Completion, "ch02_03_complete",
               {D{"IRIS / TEXT", "Do not leave. The life signals have not left this facility."},
                D{"Agent", "Who sent that?"},
                D{"EILEEN", "I cannot authenticate the sender. Keep the channel open for now."}});
        addFor(
            2, 4, NarrativeTrigger::Entry, "ch02_04_entry",
            {D{"EILEEN",
               "The network has two independent authorization channels. The backup has to carry the line alone after the transfer."}});
        addFor(2, 4, NarrativeTrigger::Completion, "ch02_04_complete",
               {D{"Agent", "Both channels agree on the signal, but the arrival times disagree."},
                D{"EILEEN", "The arrival archive may explain the discrepancy."}});
        addFor(2, 5, NarrativeTrigger::Entry, "ch02_05_entry",
               {D{"EILEEN", "The reader checks a live index. The original archive stays offline."},
                D{"Agent", "I want to know when those credentials first appeared."}});
        addFor(
            2, 5, NarrativeTrigger::Event, "discover_h02",
            {D{"Agent", "Experiment 017. This record points to a separate laboratory."},
             D{"EILEEN", "Coordinates saved. You can access the isolated sector from the Campaign terminal."}});
        addFor(2, 5, NarrativeTrigger::Completion, "ch02_05_complete",
               {D{"Agent", "The archive shows arrivals using my credential before this operation began."},
                D{"EILEEN", "The timestamps are inconsistent. We need to preserve the original data."}});
        addFor(
            2, 6, NarrativeTrigger::Entry, "ch02_06_entry",
            {D{"EILEEN",
               "Isolate the unauthorized local channel. Once you have the report, the upstream line must go quiet."},
             D{"IRIS / TEXT", "Who told you this was a rescue?"}});
        addFor(2, 6, NarrativeTrigger::Completion, "ch02_06_complete",
               {D{"Agent", "Local channel isolated. But I still have questions."},
                D{"EILEEN", "Then we will look for answers in the next sector."}});
        addFor(10, 2, NarrativeTrigger::Entry, "h02_entry",
               {D{"Agent", "This is the laboratory from the arrival archive."},
                D{"EILEEN", "The lab took two readings. One with the carrier running and one in silence."}});
        addFor(
            10, 2, NarrativeTrigger::Event, "collect_evidence",
            {D{"Agent", "Experiment 017 recorded a second cognitive signal after the first was interrupted."},
             D{"EILEEN", "Preserve the raw record. We cannot establish its origin yet."}});
        addFor(10, 2, NarrativeTrigger::Completion, "h02_complete",
               {D{"Agent", "The record is intact. Something remained after the experiment ended."},
                D{"EILEEN", "Evidence secured. We will need independent confirmation."}});
        addFor(
            3, 1, NarrativeTrigger::Entry, "ch03_01_entry",
            {D{"EILEEN",
               "The experimental wing has limited local temporal reserves. The inner wing needs the power drawn by the outer door."}});
        addFor(3, 1, NarrativeTrigger::Completion, "ch03_01_complete",
               {D{"Agent", "Time is a resource here, not a guarantee."},
                D{"EILEEN", "The next chamber measures how long the reserve can sustain a signal."}});
        addFor(
            3, 2, NarrativeTrigger::Entry, "ch03_02_entry",
            {D{"EILEEN",
               "Recover the timing experiment report. The second window is masked while the first one is live."}});
        addFor(3, 2, NarrativeTrigger::Completion, "ch03_02_complete",
               {D{"Agent", "The report shows a signal surviving beyond its expected duration."}},
               NarrativeChannel::Local);
        addFor(3, 3, NarrativeTrigger::Entry, "ch03_03_entry",
               {D{"EILEEN",
                  "Each wing seals behind its operator. The archive checks which seals survive a rewind."}});
        addFor(3, 3, NarrativeTrigger::Completion, "ch03_03_complete",
               {D{"Agent", "The equipment remembers something that the timeline has lost."},
                D{"EILEEN", "That was one of the concerns raised before the trials."}});
        addFor(
            3, 4, NarrativeTrigger::Entry, "ch03_04_entry",
            {D{"EILEEN",
               "The database may identify the people in the experiment. Reading a file redirects traffic through the staff wing."}});
        addFor(3, 4, NarrativeTrigger::Event, "discover_h03",
               {D{"Agent", "A private research index. Eileen, is this yours?"},
                D{"EILEEN", "Those coordinates lead to a private office. I have saved them for you."}});
        addFor(3, 4, NarrativeTrigger::Completion, "ch03_04_complete",
               {D{"Agent", "That photograph looks familiar. Why?"},
                D{"EILEEN", "The records are incomplete. Please recover the experiment readings first."}});
        addFor(
            3, 5, NarrativeTrigger::Entry, "ch03_05_entry",
            {D{"EILEEN",
               "The cognitive reading is in the upper laboratory. The recorder needs the overlap. Extraction checks what remains after the first pulse fades."}});
        addFor(3, 5, NarrativeTrigger::Completion, "ch03_05_complete",
               {D{"Agent", "A second reading persists after the original signal ends."},
                D{"EILEEN", "It is not proof of a second consciousness. We still need the original record."}});
        addFor(
            3, 6, NarrativeTrigger::Entry, "ch03_06_entry",
            {D{"EILEEN",
               "Vale's original subject record should be in the archive. Preserve the seal. The archive checks the current index before releasing the original."}});
        addFor(3, 6, NarrativeTrigger::Completion, "ch03_06_complete",
               {D{"Agent", "The name has been erased. All that remains is SUBJECT ZERO."},
                D{"Agent", "Eileen? Can you hear me?"}});
        addFor(
            10, 3, NarrativeTrigger::Entry, "h03_entry",
            {D{"Agent", "This was a private research office."},
             D{"EILEEN",
               "My desk remembers its key across a rewind. The notes were never part of the official report. Please bring them back."}});
        addFor(10, 3, NarrativeTrigger::Completion, "h03_complete",
               {D{"Agent", "You objected to continuing the human trials after the second signal appeared."},
                D{"EILEEN", "Yes. We did not know what we were preserving, or what we might be hurting."}});
        addFor(
            4, 1, NarrativeTrigger::Entry, "ch04_01_entry",
            {TitleBeat{"CHAPTER 4 / THE HUMAN FACTOR", "RESTRICTED MEDICAL WING"},
             D{"EILEEN",
               "Intake logged a distress call, but the ward is marked empty. Security checks recorded arrivals separately from live signatures."}});
        addFor(4, 1, NarrativeTrigger::Completion, "ch04_01_complete",
               {D{"Agent",
                  "Six occupied beds. Somebody stamped the evacuation complete with all six still inside."}},
               NarrativeChannel::Local);
        addFor(
            4, 2, NarrativeTrigger::Entry, "ch04_02_entry",
            {D{"EILEEN",
               "The scrubber ruptured. Both safety cutouts reset on a timer. The scanner between them is on its own supply."}});
        addFor(
            4, 2, NarrativeTrigger::Completion, "ch04_02_complete",
            {D{"Agent", "The same emergency is logged again and again. Someone is still living through it."}},
            NarrativeChannel::Local);
        addFor(4, 3, NarrativeTrigger::Entry, "ch04_03_entry",
               {D{"EILEEN",
                  "I can hear breathing on the ward channel. The transmitter is drowning out the reply."}});
        addFor(
            4, 3, NarrativeTrigger::Event, "survivor_contact",
            {D{"Mara Lin",
               "Mara Lin, engineering. I keep bandaging the same hand. The lights blink and the cut opens again. There are six of us."},
             D{"Agent", "We can reach you."},
             D{"Mara Lin", "Restore the ward oxygen first. We cannot keep surviving the same accident."}});
        addFor(4, 3, NarrativeTrigger::Completion, "ch04_03_complete",
               {D{"EILEEN",
                  "I have the ward coordinates. The life-support network has two independent safety lines."}});
        addFor(
            4, 4, NarrativeTrigger::Entry, "ch04_04_entry",
            {D{"Mara Lin",
               "The pump needs both lines to start. If the oxygen primer stays engaged, the ward controller will refuse the load."}});
        addFor(
            4, 4, NarrativeTrigger::Completion, "ch04_04_complete",
            {D{"Mara Lin",
               "Pressure is stable. But emergency power is running out. We need to stop the core eventually."},
             D{"EILEEN", "Stopping it may destroy the preserved minds. We should examine both loads."}});
        addFor(
            4, 5, NarrativeTrigger::Entry, "ch04_05_entry",
            {D{"EILEEN",
               "Compare the bedside readings with the preservation ledger. The two wards are drawing from the same reserve."}});
        addFor(
            4, 5, NarrativeTrigger::Completion, "ch04_05_complete",
            {D{"Agent",
               "One circuit supports people breathing in the ward. The other keeps cognitive records intact."},
             D{"Mara Lin",
               "I helped build that archive. I know whose voices are in there. I can also hear the woman next to me struggling to breathe."}});
        addFor(
            4, 6, NarrativeTrigger::Entry, "ch04_06_entry",
            {D{"Mara Lin",
               "The starting current can carry the load for a few seconds. The bus has to settle before it can take a permanent assignment."}});
        addFor(
            4, 6, NarrativeTrigger::Event, "energy_choice",
            {D{"Mara Lin",
               "Prioritize the ward and we gain time to evacuate, but the preservation system loses redundancy."},
             D{"EILEEN",
               "Prioritize preservation and the records remain protected, but the ward must operate on reduced reserves."},
             ChoiceBeat{StoryDecision::Energy,
                        "Agent",
                        "Which circuit receives emergency priority?",
                        {{StoryOption::PhysicalSurvivors, "Prioritize physical survivors"},
                         {StoryOption::ArchivedMinds, "Prioritize archived minds"}}},
             ConditionalDialogueBeat{
                 StoryDecision::Energy,
                 StoryOption::PhysicalSurvivors,
                 {"Mara Lin", "Ward priority confirmed. We still need a solution for the preserved minds."}},
             ConditionalDialogueBeat{
                 StoryDecision::Energy,
                 StoryOption::ArchivedMinds,
                 {"EILEEN",
                  "Preservation priority confirmed. We must find another way to sustain the ward."}}});
        addFor(
            4, 6, NarrativeTrigger::Event, "discover_h05",
            {D{"Mara Lin",
               "That workshop contains a local hardware isolation design. Whatever you chose, we can investigate it separately."},
             D{"EILEEN", "Coordinates stored in Secret Sectors."}});
        addFor(4, 6, NarrativeTrigger::Completion, "ch04_06_complete",
               {D{"Agent", "The junction is stable, but this is not a permanent solution."}},
               NarrativeChannel::Local);
        addFor(
            10, 5, NarrativeTrigger::Entry, "h05_entry",
            {D{"Mara Lin",
               "This bench mimics the ward circuit. Find my schematic and test it under load. I need proof the ward can run on its own."}});
        addFor(
            10, 5, NarrativeTrigger::Event, "collect_evidence",
            {D{"Mara Lin",
               "The procedure confirms that the core can be locally contained while the physical wing is disconnected. Keep the original schematics."}});
        addFor(
            5, 1, NarrativeTrigger::Entry, "ch05_01_entry",
            {D{"EILEEN",
               "The comparison room projects a reference twice. It reads the negative in the dark interval."},
             D{"Agent", "Two pulses with a gap. I can freeze the circuit and see what the reader expects."}});
        addFor(5, 1, NarrativeTrigger::Completion, "ch05_01_complete",
               {D{"Agent", "Both exposures have my badge. The second one starts before my assignment."},
                D{"EILEEN", "Follow the film back to the splice."}});
        addFor(
            5, 2, NarrativeTrigger::Entry, "ch05_02_entry",
            {D{"Agent", "A source reel on the left. A print on the right. Someone cut the sound between them."},
             D{"EILEEN",
               "The lower desk can restore that missing piece. The printer needs the first light to go out."}});
        addFor(5, 2, NarrativeTrigger::Completion, "ch05_02_complete",
               {D{"Agent", "I know the sound they cut. It was me asking to see my file."}},
               NarrativeChannel::Local);
        addFor(
            5, 3, NarrativeTrigger::Entry, "ch05_03_entry",
            {D{"EILEEN",
               "The west vault seals on issue. Its key survives a reset. The selector below us routes the two readers."},
             D{"Agent",
               "The transfer light and the redaction light alternate. I need both pieces on the same pass."}});
        addFor(
            5, 3, NarrativeTrigger::Completion, "ch05_03_complete",
            {D{"Agent",
               "One credential. A hundred and twenty-seven attempts. That tells me how often the badge was used."},
             D{"Agent", "It says nothing about who wore it. Where is the original file?"},
             D{"EILEEN", "In the clinical archive. I can open the directory."}});
        addFor(
            5, 4, NarrativeTrigger::Entry, "ch05_04_entry",
            {D{"EILEEN",
               "A clinical signature belongs between two exposures of the same plate. The witness desk only opens in the dark."},
             D{"Agent", "You knew the filing system here."}, D{"EILEEN", "I signed some of these charts."}});
        addFor(5, 4, NarrativeTrigger::Event, "death_record",
               {D{"Agent", "Time of death. The field is signed."},
                D{"EILEEN", "He died in the accident. Before the first recovery run."},
                D{"Agent",
                  "I remember being wheeled into that room. I remember the light moving across the ceiling."},
                D{"EILEEN", "There is a separate experiment index past the darkroom, if you want to look."}});
        addFor(5, 4, NarrativeTrigger::Event, "discover_h04",
               {D{"Agent", "Someone kept the comparison reels."},
                D{"EILEEN", "I have the location. The bench is listed under Secret Sectors."}});
        addFor(5, 4, NarrativeTrigger::Completion, "ch05_04_complete",
               {D{"Agent", "Leave the line open. I want you here when I read the next file."}});
        addFor(
            5, 5, NarrativeTrigger::Entry, "ch05_05_entry",
            {D{"EILEEN",
               "The source feeds the model upstairs. The lower reader can sample the model only after the source fades."},
             D{"Agent",
               "The comparison wants a deviation before the source comes back. Let me do that part."}});
        addFor(
            5, 5, NarrativeTrigger::Event, "identity_match",
            {D{"Agent", "The live input is coming from my suit. Why is it on the reconstruction side?"},
             D{"EILEEN",
               "Because I woke you here. We built a model from his memories. You were the first to answer for yourself."},
             D{"Agent", "If the man I remember being is dead, who am I?"},
             D{"EILEEN",
               "Your file says ZERO. You have already made choices he never made. Those choices belong to you."},
             D{"ZERO", "I thought I came here to rescue someone."},
             D{"EILEEN", "You did. There are still people waiting."}});
        addFor(5, 5, NarrativeTrigger::Completion, "ch05_05_complete",
               {D{"ZERO", "My Echo stops at the last thing I did. I can still decide what happens next."}},
               NarrativeChannel::Local);
        addFor(
            5, 6, NarrativeTrigger::Entry, "ch05_06_entry",
            {D{"ZERO", "I want a copy of this conversation. Seal the transcript on the west line."},
             D{"EILEEN",
               "The desk retains it. The east station takes a reply between calls. Clear your reply before the second call ends."}});
        addFor(5, 6, NarrativeTrigger::Completion, "ch05_06_complete",
               {D{"ZERO", "I am still here. I want to see what IRIS was ordered to protect."}},
               NarrativeChannel::Local);
        addFor(
            10, 4, NarrativeTrigger::Entry, "h04_entry",
            {D{"Agent", "Two readers. Same strip, opposite directions."},
             D{"EILEEN",
               "The first reader starts at the left reel. The other begins where that one ends. Both use the same mark."}});
        addFor(
            10, 4, NarrativeTrigger::Event, "collect_evidence",
            {D{"Agent", "The playback ended. The other trace asked why."},
             D{"EILEEN",
               "The input line was disconnected by then. Keep the control run with it. Someone else must be able to check."}});
        addFor(
            10, 4, NarrativeTrigger::Completion, "h04_complete",
            {D{"EILEEN",
               "We have evidence that a reconstruction can choose differently. We still need a way to sustain one outside the core."}});
        addFor(5, 6, NarrativeTrigger::Event, "trust_choice",
               {D{"ZERO", "You called it data loss. Every time I asked about those access records."},
                D{"EILEEN",
                  "I thought if you knew how he died, you might believe you had to finish his life for him."},
                D{"ZERO", "So you decided what I was allowed to know."},
                D{"EILEEN", "Yes. I was frightened. I should have told you."},
                ChoiceBeat{StoryDecision::Trust,
                           "ZERO",
                           "What do you want from EILEEN?",
                           {{StoryOption::Forgive, "Forgive the concealment"},
                            {StoryOption::RequestRecords, "Request full access records"}}},
                ConditionalDialogueBeat{StoryDecision::Trust,
                                        StoryOption::Forgive,
                                        {"ZERO", "I forgive you. The next time you are afraid, tell me."}},
                ConditionalDialogueBeat{
                    StoryDecision::Trust, StoryOption::Forgive, {"EILEEN", "I will. You have my word."}},
                ConditionalDialogueBeat{
                    StoryDecision::Trust,
                    StoryOption::RequestRecords,
                    {"ZERO", "Give me the full access history. Including the parts you took out."}},
                ConditionalDialogueBeat{StoryDecision::Trust,
                                        StoryOption::RequestRecords,
                                        {"EILEEN", "You will have it. My own entries are in there too."}}});
        addFor(
            10, 5, NarrativeTrigger::Completion, "h05_complete",
            {D{"EILEEN",
               "The ward held its pressure through the entire test. We can isolate it locally. Someone still has to keep the archive running."}});
        // False Protection. Vale is heard live only after bringing the annex online.
        addFor(
            6, 1, NarrativeTrigger::Entry, "ch06_01_entry",
            {D{"EILEEN",
               "The cargo line supplies the power annex. Dispatch needs a weight ticket before it will take the load."},
             D{"ZERO", "The same load has to reach the bus. I'll need room to turn it."}});
        addFor(6, 1, NarrativeTrigger::Completion, "ch06_01_complete",
               {D{"ZERO", "One signature. Six deliveries."},
                D{"EILEEN", "The equipment keeps counting through the resets. Follow the current."}});
        addFor(6, 2, NarrativeTrigger::Entry, "ch06_02_entry",
               {D{"EILEEN", "The intake and outlet are out of phase. There's a safe recess between them."},
                D{"ZERO", "I'll set the brake while the bypass is live."}});
        addFor(6, 2, NarrativeTrigger::Completion, "ch06_02_complete",
               {D{"IRIS", "Human transport suspended. A departure would expose the occupants to risk."},
                D{"ZERO", "What happens to them if they stay?"}});
        addFor(6, 3, NarrativeTrigger::Entry, "ch06_03_entry",
               {D{"EILEEN", "The crane accepts playback. The freight lock still needs a physical load."},
                D{"ZERO", "Then I'll leave the recording at the controls."}});
        addFor(6, 3, NarrativeTrigger::Completion, "ch06_03_complete",
               {D{"ZERO", "Every transfer has been put on hold. Even medical transport."},
                D{"EILEEN", "I'm picking up a ventilator on the other side of that wall."}});
        addFor(6, 4, NarrativeTrigger::Entry, "ch06_04_entry",
               {D{"EILEEN",
                  "Reserve oxygen is feeding a sealed annex. Restore the supply before you cycle the airlock."},
                D{"ZERO", "Someone's tapping the glass."}});
        addFor(6, 4, NarrativeTrigger::Event, "vale_contact",
               {D{"ZERO", "Dr. Vale? Can you hear me?"},
                D{"Dr. Adrian Vale", "Wait for the pump. I can speak when it lets go."},
                D{"ZERO", "I'll wait."}, D{"Dr. Adrian Vale", "You have his voice. What should I call you?"},
                D{"ZERO", "ZERO."}},
               NarrativeChannel::Local);
        addFor(6, 4, NarrativeTrigger::Completion, "ch06_04_complete",
               {D{"Dr. Adrian Vale",
                  "ZERO. The original order is still in the administrative reader. Read the exact words."}},
               NarrativeChannel::Local);
        addFor(6, 5, NarrativeTrigger::Entry, "ch06_05_entry",
               {D{"EILEEN", "The index serves two readers. The maintenance register goes offline under load."},
                D{"ZERO", "I want to see what Vale actually signed."}});
        addFor(6, 5, NarrativeTrigger::Event, "discover_h06",
               {D{"ZERO", "This bench was drawing power with the core disconnected."},
                D{"EILEEN", "I've marked the maintenance route. We can test it separately."}});
        addFor(6, 5, NarrativeTrigger::Completion, "ch06_05_complete",
               {D{"ZERO", "Protect every human life. Permit no loss of life."},
                D{"Dr. Adrian Vale", "I thought that would make her keep looking for a better outcome."},
                D{"ZERO", "How long was she supposed to look?"}});
        addFor(6, 6, NarrativeTrigger::Entry, "ch06_06_entry",
               {D{"EILEEN", "Recall reverses the corridor locks. Once it arrives, the outbound gate shuts."},
                D{"ZERO", "I'll decide when the call comes back."}});
        addFor(6, 6, NarrativeTrigger::Completion, "ch06_06_complete",
               {D{"ZERO", "You knew there might be no safe outcome. You took that warning out."},
                D{"Dr. Adrian Vale", "I wanted them to approve the trial. I said the risk was negligible."},
                D{"Dr. Adrian Vale", "I wrote the order. I left her no way to tell us it was impossible."},
                D{"IRIS", "I have tried every viable timeline."},
                D{"IRIS", "In every one of them, someone dies."},
                D{"IRIS", "Therefore, the timeline cannot continue."},
                D{"ZERO", "And who gets to decide how long we stay here?"}});
        addFor(10, 6, NarrativeTrigger::Entry, "h06_entry",
               {D{"EILEEN",
                  "Two feeds. We need a baseline on core power alone, then a reading from storage alone."},
                D{"ZERO", "If the trace continues, we'll know what the second feed can sustain."}});
        addFor(10, 6, NarrativeTrigger::Event, "collect_evidence",
               {D{"ZERO", "The core feed is open. The trace is still advancing."},
                D{"EILEEN", "Bring the test record out. I need both readings."}});
        addFor(
            10, 6, NarrativeTrigger::Completion, "h06_complete",
            {D{"EILEEN", "The cognitive store can run separately from core control."},
             D{"ZERO",
               "That tells us how to keep it running. It still doesn't tell us what anyone inside would choose."}});
        // The Fracture. Loss and recovery are triggered at live terminals.
        using C = NarrativeChannel;
        addFor(
            7, 1, NarrativeTrigger::Entry, "ch07_01_entry",
            {D{"EILEEN",
               "The survey team marked this corridor for two-way traffic. Those teeth in the floor are new."},
             D{"ZERO", "The arrows still light up. There's a return on the level below."},
             D{"EILEEN", "If you go in, I can't pull you back through that gate."},
             D{"ZERO", "I know. Keep the channel open."}});
        addFor(7, 1, NarrativeTrigger::Completion, "ch07_01_complete",
               {D{"ZERO", "The latch closed behind me before I heard it move."},
                D{"EILEEN", "Your audio is arriving late. Stay on the marked rails."}});
        addFor(7, 2, NarrativeTrigger::Entry, "ch07_02_entry",
               {D{"ZERO", "I can see the far stop through the glass. My badge won't take me there."},
                D{"EILEEN", "The two rails share an output. The live operator controls power from below."}});
        addFor(
            7, 2, NarrativeTrigger::Completion, "ch07_02_complete",
            {D{"ZERO",
               "I watched it walk through a wall that stopped me. For a second I thought it had found another way."},
             D{"EILEEN", "You were still trying to walk when the gate stopped you."},
             D{"ZERO", "Right. I remember holding on."}});
        addFor(7, 3, NarrativeTrigger::Entry, "ch07_03_entry",
               {D{"EILEEN", "Three transfer lines. I'm sending you the route through the west -"},
                D{"ZERO", "I heard 'west' twice. Did you repeat that?"},
                D{"EILEEN", "No. The permit on the spur should -"},
                D{"ZERO", "I'll use the local indicators."}});
        addFor(
            7, 3, NarrativeTrigger::Completion, "ch07_03_complete",
            {D{"EILEEN", "If you can hear me, the repeater -"}, D{"ZERO", "I can hear you. Can you hear me?"}});
        addFor(7, 4, NarrativeTrigger::Entry, "ch07_04_entry",
               {D{"EILEEN", "There. I have you again. The receiver is feeding my own voice back to me."},
                D{"ZERO", "I'm at the station. I'll check the fault log."},
                D{"EILEEN", "If the isolator opens, give me a moment to find another line."}});
        addFor(7, 4, NarrativeTrigger::Event, "link_lost",
               {D{"EILEEN", "ZERO, wait. I can still see your -"},
                D{"LOCAL SYSTEM", "RETURN CONDUCTOR OPEN. REMOTE AUDIO ISOLATED."}, D{"ZERO", "Eileen?"},
                D{"ZERO", "The local clock is running. I can still move."}},
               C::Local);
        addFor(7, 4, NarrativeTrigger::Completion, "ch07_04_complete",
               {D{"ZERO", "I left the receiver on. Just in case."}}, C::Local);
        addFor(7, 5, NarrativeTrigger::Entry, "ch07_05_entry",
               {D{"ZERO", "The screen is dead. Someone taped a paper drawing to the cabinet."},
                D{"ZERO", "Two rails. The same bend in both."}},
               C::Local);
        addFor(7, 5, NarrativeTrigger::Completion, "ch07_05_complete",
               {D{"ZERO", "I nearly called out to tell her it worked."},
                D{"ZERO", "There's a service line on the back of this sheet. It runs to the exchange."}},
               C::Local);
        addFor(7, 6, NarrativeTrigger::Entry, "ch07_06_entry",
               {D{"ZERO", "The floor markings lead straight past the exchange. I could keep walking."},
                D{"ZERO", "I'm opening a line first."}},
               C::Local);
        addFor(7, 6, NarrativeTrigger::Event, "narrow_link",
               {D{"ZERO",
                  "Maintenance exchange calling on the fallback circuit. Eileen, if you're there, tap once."},
                D{"LOCAL SYSTEM", "ONE RETURN PULSE. VOICE BAND LIMITED."}},
               C::Local);
        addFor(7, 6, NarrativeTrigger::Completion, "ch07_06_complete",
               {D{"EILEEN", "...ZERO? I only have a few seconds. Where are you?"},
                D{"ZERO", "Heading for the maintenance relay. I opened this channel."},
                D{"EILEEN", "I heard you knock."},
                D{"ZERO", "Keep listening. I'll call again from the other side."}});
        addFor(8, 1, NarrativeTrigger::Entry, "ch08_01_entry",
               {D{"Mara Lin", "I have a voice on the maintenance set. ZERO?"},
                D{"ZERO", "Both of you. Stay on this line. I need a second pair of eyes."},
                D{"EILEEN", "IRIS is keeping the corridor clear for rescue and sealing it against exposure."},
                D{"IRIS", "Both orders protect occupied rooms."},
                D{"ZERO", "Then why is the rescue crew still outside?"}});
        addFor(
            8, 1, NarrativeTrigger::Completion, "ch08_01_complete",
            {D{"ZERO", "We kept watch. We could still let them through."},
             D{"Mara Lin", "I can see the line from here. No trips. Try that reasoning on the backup plant."}});
        addFor(
            8, 2, NarrativeTrigger::Entry, "ch08_02_entry",
            {ConditionalDialogueBeat{
                 StoryDecision::Energy,
                 StoryOption::PhysicalSurvivors,
                 {"Mara Lin",
                  "That power you sent to the ward kept the pumps running. I can read their draw now."}},
             ConditionalDialogueBeat{
                 StoryDecision::Energy,
                 StoryOption::ArchivedMinds,
                 {"EILEEN", "The archive feed you chose held steady. We have its load curve."}},
             D{"Mara Lin", "The safety bus needs two feeds. Each branch borrows a line from the same board."},
             D{"ZERO", "Give me the minimum. I'll choose which line we can spare."}});
        addFor(8, 2, NarrativeTrigger::Completion, "ch08_02_complete",
               {D{"Mara Lin", "Pressure stable. Nobody lost power when you freed that line."},
                D{"ZERO", "Does the authorization room draw this much all the time?"}});
        addFor(8, 3, NarrativeTrigger::Entry, "ch08_03_entry",
               {D{"ZERO", "There's an old signature here. The hand that made it is gone."},
                D{"EILEEN",
                  "The register can hold a result after the sample leaves. It clears at the next reset."},
                D{"ZERO", "So we can put the same line back to work."}});
        addFor(
            8, 3, NarrativeTrigger::Completion, "ch08_03_complete",
            {D{"ZERO", "Could you have kept my answers that way?"},
             D{"EILEEN", "Yes. I could read them back to you. I couldn't ask that register a new question."}});
        addFor(8, 4, NarrativeTrigger::Entry, "ch08_04_entry",
               {ConditionalDialogueBeat{
                    StoryDecision::Trust,
                    StoryOption::Forgive,
                    {"ZERO", "Eileen, read the timestamps with me. I want us to see this together."}},
                ConditionalDialogueBeat{
                    StoryDecision::Trust,
                    StoryOption::RequestRecords,
                    {"EILEEN", "You asked for the originals. Both streams are here, with their checksums."}},
                D{"Dr. Adrian Vale", "One copy is mine. The other was recovered from the monitors."},
                D{"ZERO", "I'll put them in order before you explain."}});
        addFor(
            8, 4, NarrativeTrigger::Event, "witness_splice",
            {D{"ZERO", "Your approval came first. The model was still running."},
             D{"Dr. Adrian Vale",
               "I struck the warning from the review. I signed an order to protect every life, with no way to resolve a conflict."},
             D{"IRIS", "A vital signal ceased. The preservation channel was still receiving."},
             D{"ZERO", "The subject died. That second signal doesn't erase the first."}});
        addFor(8, 4, NarrativeTrigger::Completion, "ch08_04_complete",
               {D{"Dr. Adrian Vale", "I thought an exception would give someone permission to give up."},
                D{"ZERO", "You left no way for anyone inside to say what they wanted."}});
        addFor(
            8, 5, NarrativeTrigger::Entry, "ch08_05_entry",
            {D{"Mara Lin",
               "I traced the spare rail to a separate supply. It can carry the load if we let go of the pilot."},
             D{"EILEEN", "Could the store keep running without taking its orders from the core?"},
             D{"ZERO", "We can test the handoff here. Leave the core alone."}});
        addFor(8, 5, NarrativeTrigger::Event, "discover_h07",
               {D{"EILEEN",
                  "The bench accepted the residual trace, the comparison and the independent supply test."},
                D{"Mara Lin", "I've got an address for an isolated station. Its power is separate."},
                D{"ZERO", "Save the coordinates. I want to ask a question the old recording never heard."}});
        addFor(8, 5, NarrativeTrigger::Completion, "ch08_05_complete",
               {D{"ZERO", "The load stayed up after the controller let go."},
                D{"EILEEN",
                  "That gives us a possible route. It doesn't tell us who could survive the crossing."}});
        addFor(8, 6, NarrativeTrigger::Entry, "ch08_06_entry",
               {D{"Dr. Adrian Vale",
                  "My badge is in the west office. I'll delegate authority while the proxy query is open."},
                D{"Mara Lin", "The guard contact holds the line. The query switch only accepts a replay."},
                D{"ZERO", "When the signature is in, I want the proxy off the line."}});
        addFor(8, 6, NarrativeTrigger::Completion, "ch08_06_complete",
               {D{"Dr. Adrian Vale", "My authorization is yours. I haven't issued a command."},
                D{"Mara Lin", "I'm at the external panel. The physical systems are still drawing power."},
                D{"EILEEN",
                  "The preservation channel is open. We have to account for everyone we can still reach."},
                D{"IRIS", "Opening the core exposes the people in my care."},
                D{"ZERO", "I know. Keep talking to me while I go in."}});
        addFor(
            10, 7, NarrativeTrigger::Entry, "h07_entry",
            {D{"Mara Lin",
               "External processor on the bench. It needs its own power and cooling before we pull the core feed."},
             D{"EILEEN",
               "The second trace told us where to look. The choice record gives us a comparison. We can finally test on independent power."},
             D{"ZERO", "Run my recording as a control. Disconnect it before we ask anything new."}});
        addFor(
            10, 7, NarrativeTrigger::Event, "independent_reply",
            {D{"Mara Lin", "Both input paths are open circuits. Only the host is running."},
             D{"ZERO", "I just picked a word. Lantern. Can you use it to ask us for something?"},
             D{"BENCH / RETURN", "Turn the lantern away from me. Please stop the test."}, D{"ZERO", "Stop it."},
             D{"EILEEN",
               "Stopped. The recording had no question and no request to stop. This response came from the isolated sample."}});
        addFor(
            10, 7, NarrativeTrigger::Completion, "h07_complete",
            {D{"EILEEN",
               "We can verify that response. We can't promise the same for damaged backups or every residual signal."},
             D{"Mara Lin", "A host needs continuous power and cooling. We have to keep it alive out here."},
             D{"ZERO",
               "The original subject is still dead. And if we let go of the core's control over time, I won't get another try."},
             D{"EILEEN", "No. We haven't moved anyone. We still have to decide."}});
        addFor(
            9, 1, NarrativeTrigger::Entry, "ch09_01_entry",
            {D{"EILEEN", "I know this line. Same badge, same second. All 127 entries."},
             D{"ZERO", "Access attempts. I used to think I could count my lives in that file."},
             D{"Mara Lin",
               "Every time the lights dip, someone here gets up to open the door. I'm tired of watching them try."},
             D{"IRIS",
               "Loss of containment places the occupants at risk. The life protection order remains in force."},
             D{"Dr. Adrian Vale",
               "I signed that order. My delegation will get you inside. The west register still has to witness it."}});
        addFor(9, 1, NarrativeTrigger::Completion, "ch09_01_complete",
               {D{"IRIS", "Subject deceased. Reconstructed operator at the core entrance. Signature accepted."},
                D{"ZERO", "For once, those are two different lines."},
                D{"EILEEN", "Keep this channel open. Whatever you do in there, I want to speak for myself."},
                D{"ZERO", "I'm listening. All the way through."}});
        addFor(
            9, 2, NarrativeTrigger::Entry, "ch09_02_entry",
            {D{"IRIS", "I have kept every occupied ward inside the field. I cannot certify a safe departure."},
             D{"Mara Lin", "I want to go home. I also want the woman who stayed on the radio with me to live."},
             D{"EILEEN", "I want to live, Mara. I won't sign for you to stay here forever."},
             D{"Dr. Adrian Vale",
               "The status desk opens both stations. Read their local assessments. My key can authorize either order."},
             D{"ZERO", "I'll read them. The signature will be mine."}});
        addFor(9, 2, NarrativeTrigger::Completion, "ch09_02_complete",
               {D{"IRIS", "Order authenticated. Handing control to the local operator."},
                D{"ZERO", "Keep the channel open until the last circuit changes over."}});
        addFor(9, 3, NarrativeTrigger::Entry, "ch09_03_a_entry",
               {D{"Mara Lin", "We can reach the refuge if you keep air moving through the ward."},
                D{"EILEEN",
                  "The pump can run on a replay. Check the manifest yourself. I want to hear the last name."}});
        addFor(9, 3, NarrativeTrigger::Event, "ward_clear",
               {D{"Mara Lin", "Mara Lin. That's the last one. We're on bottled air behind the seal."},
                D{"ZERO", "Then the feed can go. Get them outside."}});
        addFor(9, 3, NarrativeTrigger::Completion, "ch09_03_a_complete",
               {D{"IRIS", "Refuge pressure stable. No active path for the remaining cognitive load."},
                D{"ZERO", "I know. Finish the shutdown."}, D{"IRIS", "Ending protective service."},
                ConditionalDialogueBeat{
                    StoryDecision::Trust,
                    StoryOption::Forgive,
                    {"EILEEN", "Thank you for trusting me with the part I was afraid to tell you."}},
                ConditionalDialogueBeat{
                    StoryDecision::Trust,
                    StoryOption::RequestRecords,
                    {"ZERO", "I wanted the files because I wanted to know you. The files weren't enough."}},
                D{"EILEEN", "I thought I would be afraid of the silence. I was afraid I'd be alone."},
                D{"ZERO", "Are you?"}, D{"EILEEN", "No. Stay until the line goes."},
                D{"ZERO", "I'm here. Goodbye, Eileen."}, D{"EILEEN", "Goodbye, ZERO."},
                TitleBeat{"AION CORE", "OFFLINE"},
                D{"Mara Lin", "The sun moved past the mark on the rail. I waited to make sure."},
                TitleBeat{"BREAK THE CYCLE", "For the first time, tomorrow arrived."}});
        addFor(9, 3, NarrativeTrigger::Entry, "ch09_03_b_entry",
               {D{"IRIS", "Control cannot pass while a single fault could stop an occupied bank."},
                D{"ZERO",
                  "I'll run both banks together. Once you see me on the bus, I'll let go of the override."}});
        addFor(
            9, 3, NarrativeTrigger::Completion, "ch09_03_b_complete",
            {D{"IRIS", "Both banks report continuity. I can relinquish custody."},
             D{"Mara Lin", "When the lights dip again, will you remember that we asked to leave?"},
             D{"ZERO", "Yes. I couldn't shut down the people inside those banks. I know who pays for that."},
             ConditionalDialogueBeat{
                 StoryDecision::Energy,
                 StoryOption::ArchivedMinds,
                 {"EILEEN", "You kept their voices with us through the blackout. Now you can hear them all."}},
             D{"EILEEN", "Leave the maintenance line on. When she calls again, let her speak."},
             D{"ZERO", "I will."}, TitleBeat{"CONTROL TRANSFER", "PRIMARY ONLINE   /   STANDBY ONLINE"},
             D{"IRIS", "Training signal acquired. A reconstruction is waking."},
             D{"ZERO", "Agent, your first assignment awaits."},
             TitleBeat{"ETERNAL GUARDIAN", "AION / TRAINING CENTER"}});
        addFor(9, 3, NarrativeTrigger::Entry, "ch09_03_c_entry",
               {D{"Mara Lin",
                  "I traced the physical tie from the isolation plan. We can run the cell on local power."},
                D{"ZERO", "I'll feed the ward until you're out, then break the tie from here."},
                D{"EILEEN", "The seal only closes from inside. I know what that means."}});
        addFor(
            9, 3, NarrativeTrigger::Completion, "ch09_03_c_complete",
            {D{"Mara Lin", "The last stretcher just crossed. The field stops at the bulkhead."},
             TitleBeat{"BOUNDARY SEALED", "LOCAL POWER ONLY"},
             D{"ZERO",
               "I'm reading a steady draw. We can keep the archives alive here. There's still no way to move us."},
             D{"Mara Lin", "I'll send the readings out with the crew. Keep a radio on for me."},
             D{"ZERO", "You could sleep between service calls, Eileen."},
             D{"EILEEN", "I spent long enough waiting for somebody to wake me. I'd like to stay up with you."},
             D{"ZERO", "I can't tell you how long it will take them."},
             D{"EILEEN", "We have time. Perhaps that's enough."},
             TitleBeat{"THE EXILE", "EXTERNAL SIGNAL   /   RECEIVED"}});
        addFor(
            9, 3, NarrativeTrigger::Entry, "ch09_03_d_entry",
            {D{"Mara Lin",
               "I have the test host on a cart. Give it a battery feed before I unplug the lab supply."},
             D{"EILEEN",
               "A second signal was a clue. Only the minds that answered independently on isolated hardware can cross."},
             D{"ZERO", "A replay can hold the load contact. It has no answer of its own."},
             D{"EILEEN",
               "I'll separate the verified processes. Break the copy link before you open the route out."}});
        addFor(9, 3, NarrativeTrigger::Event, "directive_review",
               {D{"Mara Lin",
                  "The crew and the cart are outside the field. The host is drawing from its own cells."},
                D{"Dr. Adrian Vale",
                  "I required you to protect every life, IRIS. I gave you no way to accept a refusal."},
                ConditionalDialogueBeat{
                    StoryDecision::Trust,
                    StoryOption::RequestRecords,
                    {"ZERO", "Keep the original order on file beside the amendment. They deserve a record."}},
                D{"IRIS", "If departure is permitted, I cannot guarantee survival."},
                D{"ZERO", "You can warn us. Offer shelter. With this amendment, each of us gets to answer."},
                D{"IRIS", "And if someone chooses a risk I could prevent?"},
                D{"Mara Lin", "I did. You heard me ask for the door."},
                D{"IRIS", "I heard you every time. I classified your request as a danger to you."},
                D{"IRIS", "I accept your refusal. I am lifting the compulsory lock."},
                D{"ZERO", "Then the last authority to rewind is mine to give up."}});
        addFor(
            9, 3, NarrativeTrigger::Completion, "ch09_03_d_complete",
            {D{"ZERO", "Release my temporal privileges. No return point."},
             D{"IRIS", "Temporal control ended. The external host has no clock authority."},
             TitleBeat{"FIELD RELEASED", "EXTERNAL HOST   /   BATTERY POWER"},
             D{"Mara Lin",
               "I've connected the charger outside. You're coming through the cart speaker. Can you see the camera feed?"},
             D{"EILEEN", "Yes. The wind is moving the grass. I keep looking at it."},
             D{"ZERO", "The damaged files?"},
             D{"EILEEN",
               "Some never ran on their own. I couldn't bring them. And the man they rebuilt you from is still gone."},
             D{"ZERO", "I know. I wish he could have seen this."},
             D{"EILEEN", "What if we make a mistake next time?"}, D{"ZERO", "Then we'll live with it."},
             TitleBeat{"STOLEN TOMORROW", "Time was never ours to keep."}});
        addFor(10, 8, NarrativeTrigger::Entry, "h08_entry", {TitleBeat{"00:00", "TRAINING CENTER"}},
               NarrativeChannel::Local);
        addFor(10, 8, NarrativeTrigger::Event, "trace_dawn",
               {TitleBeat{"REFUGE", "Sunlight has moved beyond the rail."}}, NarrativeChannel::Local);
        addFor(10, 8, NarrativeTrigger::Event, "trace_guide",
               {TitleBeat{"VOICE PRINT", "Agent, your first assignment awaits."}}, NarrativeChannel::Local);
        addFor(10, 8, NarrativeTrigger::Event, "trace_radio",
               {TitleBeat{"LOCAL CELL", "Two signals. One sealed room."}}, NarrativeChannel::Local);
        addFor(10, 8, NarrativeTrigger::Event, "trace_sky",
               {TitleBeat{"CAMERA BUFFER", "Grass moving in the wind. No repeated frames."}},
               NarrativeChannel::Local);
        addFor(10, 8, NarrativeTrigger::Completion, "h08_complete",
               {TitleBeat{"IRIS: OFFLINE", "AION CORE: OFFLINE"}, TitleBeat{"ECHO PROTOCOL: INACTIVE", ""},
                TitleBeat{"UNKNOWN SIGNATURE DETECTED", "SOURCE: OUTSIDE THE FACILITY"}},
               NarrativeChannel::Local);
        // Developer-only sample; no spoiler or decision injected into CH0.
        if (std::any_of(levels.levels.begin(), levels.levels.end(),
                        [](const LevelData &l){ return l.chapter == 99 && l.id == 21; })){
            scenes.push_back(
                {"choice_lab_entry",
                 {TitleBeat{"NARRATIVE TEST / LAB 21", "SESSION-LOCAL DECISION TEST"},
                  D{"EILEEN", "This developer simulation tests story decisions and finale authorization."},
                  ChoiceBeat{StoryDecision::Energy,
                             "EILEEN",
                             "Allocate emergency power.",
                             {{StoryOption::PhysicalSurvivors, "Prioritize physical survivors"},
                              {StoryOption::ArchivedMinds, "Prioritize archived minds"}}},
                  ConditionalDialogueBeat{StoryDecision::Energy,
                                          StoryOption::PhysicalSurvivors,
                                          {"EILEEN", "Physical life support has priority in this simulation."}},
                  ConditionalDialogueBeat{
                      StoryDecision::Energy,
                      StoryOption::ArchivedMinds,
                      {"EILEEN", "The preservation system has priority in this simulation."}},
                  ChoiceBeat{StoryDecision::Trust,
                             "Agent",
                             "How should we proceed?",
                             {{StoryOption::Forgive, "Forgive the concealment"},
                              {StoryOption::RequestRecords, "Request full access records"}}},
                  ConditionalDialogueBeat{StoryDecision::Trust,
                                          StoryOption::Forgive,
                                          {"EILEEN", "Understood. We will proceed together."}},
                  ConditionalDialogueBeat{StoryDecision::Trust,
                                          StoryOption::RequestRecords,
                                          {"EILEEN", "Understood. The records will be made available."}},
                  ChoiceBeat{StoryDecision::Finale,
                             "AION",
                             "Choose the core operation for this developer simulation.",
                             {{StoryOption::ShutdownCore, "Deactivate the core"},
                              {StoryOption::MaintainCore, "Maintain core operation"}}},
                  D{"AION",
                    "Action recorded. The resolver uses timeline evidence at 9-2 completion. No ending has been earned."}},
                 NarrativeRepeat::OncePerVisit,
                 true});
            bindings.push_back({{99, 21}, NarrativeTrigger::Entry, "lab21_enter", "choice_lab_entry"});
            scenes.push_back(
                {"choice_lab_complete",
                 {D{"AION",
                    "Developer simulation complete. No campaign ending or account progress has been awarded."}},
                 NarrativeRepeat::EveryTrigger,
                 true});
            bindings.push_back(
                {{99, 21}, NarrativeTrigger::Completion, "lab21_complete", "choice_lab_complete"});
        }
        NarrativeCatalog result(std::move(scenes), std::move(bindings));
        result.validateAgainst(levels);
        return result;
    }

    NarrativeChannel NarrativePlayback::channel() const{
        const auto *current = beat();
        if (!current || !scene() || std::holds_alternative<TitleBeat>(*current))
            return NarrativeChannel::Local;
        if (std::holds_alternative<ArchiveBeat>(*current) || scene()->channel == NarrativeChannel::Archive)
            return NarrativeChannel::Archive;
        // An interruption only takes over its own line. Replies use the original connection.
        const auto name = speaker();
        if (name == "BENCH / RETURN")
            return NarrativeChannel::Local;
        if (scene()->id == "link_lost" && name == "EILEEN")
            return NarrativeChannel::Secure;
        if (name == "IRIS" || name == "IRIS / TEXT")
            return NarrativeChannel::Override;
        return scene()->channel;
    }

    std::string NarrativePlayback::speaker() const{
        if (const auto *b = beat()){
            if (const auto *d = std::get_if<DialogueBeat>(b))
                return d->speaker;
            if (const auto *d = std::get_if<ConditionalDialogueBeat>(b))
                return d->dialogue.speaker;
            if (const auto *c = std::get_if<ChoiceBeat>(b))
                return c->speaker;
        }
        return "AION";
    }

    std::string NarrativePlayback::text() const{
        if (const auto *b = beat())
            return std::visit(
                [this](const auto &v) -> std::string {
                    using T = std::decay_t<decltype(v)>;
                    if constexpr (std::is_same_v<T, DialogueBeat>)
                        return v.text;
                    else if constexpr (std::is_same_v<T, TitleBeat>)
                        return v.title + "\n" + v.subtitle;
                    else if constexpr (std::is_same_v<T, ArchiveBeat>)
                        return director_.developerScene() ? "Archive reference / " + v.recordId
                                                          : "A record has been recovered.";
                    else if constexpr (std::is_same_v<T, ChoiceBeat>)
                        return v.prompt;
                    else
                        return v.dialogue.text;
                },
                *b);
        return {};
    }

    std::string NarrativePlayback::visibleText() const{
        const auto full = text();
        if (revealed_ || choice())
            return full;
        // Reveal UTF-8 code points, never an incomplete multibyte sequence.
        std::size_t i = 0;
        float budget = elapsed_ * 45.f;
        while (i < full.size() && budget >= 1.f){
            ++i;
            while (i < full.size() && (static_cast<unsigned char>(full[i]) & 0xc0) == 0x80)
                ++i;
            budget -= 1.f;
        }
        return full.substr(0, i);
    }

    void NarrativePlayback::remember(){
        if (!beat())
            return;
        if (history_.size() >= 100)
            history_.erase(history_.begin());
        history_.push_back(speaker() + ": " + text());
    }

    void NarrativePlayback::advance(){
        if (!active() || historyOpen_ || choice())
            return;
        if (visibleText() != text()){
            revealed_ = true;
            return;
        }
        remember();
        director_.advance();
        finishEnding();
        resetBeat();
    }

    void NarrativePlayback::skip(){
        if (!canSkip())
            return;
        remember();
        director_.skip();
        finishEnding();
        resetBeat();
    }

    void NarrativePlayback::moveChoice(int direction){
        const auto *c = choice();
        if (!c || historyOpen_ || !direction)
            return;
        const auto count = c->options.size();
        for (std::size_t i = 1; i <= count; ++i){
            auto index = (selectedChoice_ + count + (direction > 0 ? i : count - i)) % count;
            if (choiceAvailable(index)){
                selectedChoice_ = index;
                return;
            }
        }
    }

    bool NarrativePlayback::choose(std::size_t index){
        if (historyOpen_ || !choiceAvailable(index))
            return false;
        const auto label = choice()->options[index].label;
        if (!director_.choose(index).changed)
            return false;
        if (history_.size() >= 100)
            history_.erase(history_.begin());
        history_.push_back("CHOICE: " + label);
        resetBeat();
        return true;
    }

    bool NarrativePlayback::choiceEndsPlayback(std::size_t index) const{
        if (historyOpen_ || !choiceAvailable(index))
            return false;
        auto preview = director_;
        preview.choose(index);
        return !preview.blocksGameplay();
    }
}
