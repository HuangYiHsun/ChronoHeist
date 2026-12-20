#pragma once

#include "LogicCondition.h"
#include "ResetPolicy.h"

#include "Core/Types.h"

#include <vector>
#include <cmath>
#include <limits>

// Determines which actors may activate a plate.
enum class PlateActorFilter { AnyActor, PlayerOnly, EchoOnly };

// Shared filter for existing plates and interactive switches.
using ActorFilter = PlateActorFilter;

// Pressure plate configuration.
struct PressurePlateData {
        MechanismID id;

        chrono::Vec2i tile{0, 0};

        PlateActorFilter actorFilter = PlateActorFilter::AnyActor;
        bool acceptsCrates = false; // Opt-in for ordinary plates.
};

// Interactive switch configuration.
struct SwitchData {
        MechanismID id;

        chrono::Vec2i tile{0, 0};

        bool initiallyActive = false;

        float interactionReach = 18.0f;

        ActorFilter actorFilter = ActorFilter::AnyActor;

        ResetPolicy resetPolicy = ResetPolicy::ResetOnRewind;
        bool dataAuthorization = false; // Terminal data output; same deterministic switch behavior.
};

// Timed relay configuration. Duration is measured in fixed simulation ticks.
struct TimedSwitchData {
        MechanismID id;
        chrono::Vec2i tile{0, 0};
        int durationTicks = 180;
        bool retriggerable = true;
        float interactionReach = 18.0f;
        ActorFilter actorFilter = ActorFilter::AnyActor;
        ResetPolicy resetPolicy = ResetPolicy::ResetOnRewind;
};

inline bool isValidTimedSwitchData(const TimedSwitchData &data){
    return data.durationTicks > 0 && std::isfinite(data.interactionReach) && data.interactionReach >= 0 &&
           (data.actorFilter == ActorFilter::AnyActor || data.actorFilter == ActorFilter::PlayerOnly ||
            data.actorFilter == ActorFilter::EchoOnly) &&
           (data.resetPolicy == ResetPolicy::ResetOnRewind ||
            data.resetPolicy == ResetPolicy::PersistAcrossRewinds);
}

// Ordered rising edges of ordinary trigger signals; output latches until reset.
struct SequenceLockData {
        MechanismID id;
        chrono::Vec2i tile{0, 0};
        std::vector<MechanismID> sequence;
};

inline bool isValidSequenceLockData(const SequenceLockData &data){
    if (data.sequence.size() < 2 || data.sequence.size() > 6)
        return false;
    for (const auto &source : data.sequence)
        if (source.empty() || source == data.id)
            return false;
    return true;
}

// Named virtual signal processors: combinational or set-only latch.
// No physical collision or separate tile; inspect their outputs at consumers.
struct SignalModuleData {
        MechanismID id;
        LogicCondition condition;
        bool latch = false; // Set on fixed tick, clear on rewind/restart.
};

// Laser control signals authorize safe passage (disable the beam).
enum class LaserMode { SignalControlled, Periodic, Hybrid };

struct LaserBarrierData {
        MechanismID id;
        std::vector<chrono::Vec2i> tiles;
        LaserMode mode = LaserMode::SignalControlled;
        LogicCondition condition;
        int activeTicks = 120;
        int inactiveTicks = 120;
        int phaseOffsetTicks = 0;
};

inline bool isValidLaserBarrierData(const LaserBarrierData &data){
    if (data.tiles.empty())
        return false;
    switch (data.mode){
        case LaserMode::SignalControlled:
            return data.phaseOffsetTicks == 0;
        case LaserMode::Periodic:
            if (!data.condition.inputs.empty())
                return false;
            break;
        case LaserMode::Hybrid:
            break;
        default:
            return false;
    }
    return data.activeTicks > 0 && data.inactiveTicks > 0 &&
           data.activeTicks <= std::numeric_limits<int>::max() - data.inactiveTicks &&
           data.phaseOffsetTicks >= 0 && data.phaseOffsetTicks < data.activeTicks + data.inactiveTicks;
}

struct MovableCrateData {
        MechanismID id;
        chrono::Vec2i tile{0, 0};
};
enum class MovingBarrierMode { Periodic, SignalControlled, Hybrid };

struct MovingBarrierData {
        MechanismID id;
        chrono::Vec2i start{0, 0};
        chrono::Vec2i end{0, 0};
        chrono::Vec2i size{1, 1}; // Tile dimensions; axis-aligned translation.
        int travelTicks = 120;    // One-way duration, excluding blocked ticks.
        MovingBarrierMode mode = MovingBarrierMode::Periodic;
        LogicCondition condition;
};

// Static passability rules, independent of signal-controlled doors.
enum class PassageKind { Right, Left, Up, Down, PlayerOnly, EchoOnly };

struct PassageGateData {
        MechanismID id;
        std::vector<chrono::Vec2i> tiles;
        PassageKind kind = PassageKind::Right;
};

inline bool isDirectional(PassageKind kind){
    return kind == PassageKind::Right || kind == PassageKind::Left || kind == PassageKind::Up ||
           kind == PassageKind::Down;
}

inline chrono::Vec2f passageDirection(PassageKind kind){
    switch (kind){
        case PassageKind::Right:
            return {1, 0};
        case PassageKind::Left:
            return {-1, 0};
        case PassageKind::Up:
            return {0, -1};
        case PassageKind::Down:
            return {0, 1};
        default:
            return {};
    }
}
// Preserve the existing door appearance.
enum class DoorStyle { PressurePlate, Switch };

// One logical door may occupy multiple tiles.
struct DoorData {
        MechanismID id;

        std::vector<chrono::Vec2i> tiles;

        LogicCondition condition;

        DoorStyle style = DoorStyle::PressurePlate;
};
