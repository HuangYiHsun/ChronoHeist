#pragma once
#include "Mechanisms/MechanismData.h"
#include "Levels/InspectionPolicy.h"
class TimedSwitch;
class SequenceLock;
class LaserBarrier;

namespace chrono {
    class AllegroAssetManager;
    Color actorAuthorityColor(ActorFilter filter);
    // Outline follows the visible device housing, not its interaction bounds.
    void drawEchoOnlyOutline(const FloatRect &housing, ActorFilter filter);
    void drawSequenceLock(const SequenceLock &object, AllegroAssetManager &assets, InspectionPolicy policy);
    void drawTimedSwitch(const TimedSwitch &object);
    void drawLaserBarrier(const LaserBarrier &object);
}
