#pragma once

#include "Trigger.h"
#include "Mechanism.h"
#include "SignalRegistry.h"
#include "MechanismData.h"

#include <memory>
#include <vector>
#include <optional>
#include <cstddef>
#include <functional>
#include <utility>

struct LevelData;

using InspectionCandidates = std::vector<std::pair<float, MechanismID>>;

struct SignalVisualInput {
        MechanismID source;
        SignalVisualKind kind;
        bool rawActive;
        bool inverted;

        bool isSatisfied() const{
            return rawActive != inverted;
        }
};

inline std::string signalRequirementLabel(const SignalVisualInput &input){
    const char *type = input.kind == SignalVisualKind::DataAuthorization ? "DATA"
                       : input.kind == SignalVisualKind::PressurePlate   ? "PLATE"
                       : input.kind == SignalVisualKind::Switch          ? "RELAY"
                       : input.kind == SignalVisualKind::TimedSwitch     ? "TIMED RELAY"
                       : input.kind == SignalVisualKind::SequenceLock    ? "SEQUENCE"
                                                                         : "SIGNAL";
    return std::string(type) + (input.inverted ? " / OFF" : " / ON");
}

struct MechanismVisualState {
        LogicType logic;
        std::vector<SignalVisualInput> inputs;
        bool requestedActive;
        bool actualActive;
        std::size_t threshold = 1;
};

// An XOR input is a reading, not a separately required truth value.
inline std::string inspectionInputLabel(const SignalVisualInput &input, LogicType logic){
    auto label = signalRequirementLabel(input);
    if (logic != LogicType::Xor)
        return label;
    label.resize(label.find(" / "));
    return label;
}

inline const char *inspectionInputState(const SignalVisualInput &input, LogicType logic){
    if (logic == LogicType::Xor)
        return input.rawActive ? "ON" : "OFF";
    return input.isSatisfied() ? "VERIFIED" : "PENDING";
}

class MechanismManager {
    public:
        MechanismManager() = default;

        // Lifecycle

        void loadLevel(const LevelData &data);

        void clear();

        void reset(ResetReason reason = ResetReason::LevelRestart);

        // Simulation

        void updateTriggers(const ActorContext &actors);

        void applyInteractions(const std::vector<chrono::FloatRect> &actors);

        void applyInteractions(const std::vector<chrono::FloatRect> &actors, const ActorContext &currentActors);

        void applyActorInteractions(const std::vector<InteractionActor> &actors,
                                    const ActorContext &currentActors);

        void advanceTick();

        void evaluateSignals();

        // Collision and Object Visitation

        bool intersectsActiveLaser(const chrono::FloatRect &bounds) const;
        bool blocksEchoMovement(const chrono::FloatRect &before, const chrono::FloatRect &after) const;

        bool isBlocked(const chrono::FloatRect &bounds) const;

        // Visit in the original draw order: triggers, then controlled mechanisms.
        void visitObjects(const std::function<void(const GameObject &)> &visitor) const;

        // Object Queries

        const Trigger *findTrigger(const MechanismID &id) const;

        const Mechanism *findMechanism(const MechanismID &id) const;

        bool getSignal(const MechanismID &id) const;

        // Last evaluated control request, before collision safety overrides.
        // Unknown or non-controlled IDs return nullopt.
        std::optional<bool> getRequestedActive(const MechanismID &id) const;
        // Stable player-facing equipment names; internal IDs remain unchanged.
        std::string getDisplayName(const MechanismID &id) const;
        // Compact world labels use the same stable category numbering.
        std::string getShortDisplayName(const MechanismID &id) const;
        // For lasers, requestedActive is emitter enable (inverse of bypass); actualActive is beam state.
        std::optional<MechanismVisualState> getVisualState(const MechanismID &id) const;

        std::optional<chrono::Vec2f> getNearbyInteractionPosition(const chrono::FloatRect &actorBounds) const;

        std::optional<MechanismID> nearbyInteractionID(const chrono::FloatRect &actorBounds) const;

        // Read-only proximity query; optionally restrict to an already selected door.
        std::optional<MechanismID>
        getNearbyDoor(const chrono::FloatRect &actorBounds, float range,
                      const std::optional<MechanismID> &selected = std::nullopt) const;

        // Read-only inspection supports doors, lasers, switches, timed relays and locks,
        // regardless of interaction permissions.
        std::vector<chrono::FloatRect> getInspectionBounds(const MechanismID &id) const;
        std::optional<MechanismID>
        getNearbyInspectable(const chrono::FloatRect &actorBounds, float range,
                             const std::optional<MechanismID> &selected = std::nullopt,
                             InspectionCandidates *nearby = nullptr) const;

        // Legacy query name retained for existing callers.
        std::optional<chrono::Vec2f> getNearbySwitchPosition(const chrono::FloatRect &actorBounds) const;

        // Status

        bool areAllDoorsOpen() const;

        std::size_t getPlateCount() const;

        std::size_t getActivePlateCount() const;

        std::size_t getTriggerCount() const;

        std::size_t getMechanismCount() const;

        const SignalRegistry &getSignalRegistry() const;

    private:
        std::string deviceDisplayName(const MechanismID &id, bool compact) const;
        // Runtime Objects

        std::vector<std::unique_ptr<Trigger>> triggers_;

        struct ControlledMechanism {
                std::unique_ptr<Mechanism> object;

                LogicCondition condition;
                bool requestedActive = false;
                bool effectiveActive = false;
        };

        std::vector<ControlledMechanism> mechanisms_;

        SignalRegistry registry_;
        std::vector<SignalModuleData> signalModules_;
        void evaluateModules(bool sampleLatches);
        std::optional<ActorContext> lastActors_;

        struct InteractionSelection {
                const Trigger *trigger;
                InteractionTarget target;
        };

        std::optional<InteractionSelection> nearestInteraction(const InteractionActor &actor) const;

        // Loading Helpers

        void buildObjects(const LevelData &data);

        void addTrigger(std::unique_ptr<Trigger> trigger);

        void addMechanism(std::unique_ptr<Mechanism> mechanism, const LogicCondition &condition);

        void validateConditions() const;

        void synchronizeSignals();
        void dispatchInteractions(const std::vector<InteractionActor> &actors);
};
