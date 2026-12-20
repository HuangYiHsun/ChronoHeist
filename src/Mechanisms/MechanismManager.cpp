#include "Mechanisms/MechanismManager.h"

#include "Mechanisms/PressurePlate.h"
#include "Mechanisms/Switch.h"
#include "Mechanisms/TimedSwitch.h"
#include "Mechanisms/SequenceLock.h"
#include "Mechanisms/SignalGraph.h"
#include "Mechanisms/Door.h"
#include "Mechanisms/LaserBarrier.h"

#include <set>

#include "LevelData.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace {
    // Geometry Helpers

    chrono::FloatRect tileRect(const chrono::Vec2i &tile, int tileSize){
        const float size = static_cast<float>(tileSize);

        return chrono::FloatRect({static_cast<float>(tile.x) * size, static_cast<float>(tile.y) * size},
                                 {size, size});
    }

    // Map Validation

    void validateTile(const chrono::Vec2i &tile, const LevelData &data, const MechanismID &id){
        if (tile.x < 0 || tile.x >= data.columns || tile.y < 0 || tile.y >= data.rows){
            throw std::invalid_argument("Mechanism tile outside map: " + id);
        }
    }

} // namespace

// Level Loading

void MechanismManager::loadLevel(const LevelData &data){
    if (data.columns <= 0 || data.rows <= 0 || data.tileSize <= 0){
        throw std::invalid_argument("Invalid mechanism map dimensions.");
    }

    // Construct a temporary system first.
    // Preserve the existing system if loading fails.

    MechanismManager next;

    next.buildObjects(data);

    next.validateConditions();

    next.reset();

    *this = std::move(next);
}

// Object Construction

void MechanismManager::buildObjects(const LevelData &data){
    // Pressure Plates

    for (const auto &plate : data.plates){
        validateTile(plate.tile, data, plate.id);

        addTrigger(std::make_unique<PressurePlate>(plate, tileRect(plate.tile, data.tileSize)));
    }

    // Interactive Switches

    for (const auto &sw : data.switches){
        validateTile(sw.tile, data, sw.id);

        addTrigger(std::make_unique<Switch>(sw, tileRect(sw.tile, data.tileSize)));
    }

    // Timed relays share the standard interaction and signal pipeline.
    for (const auto &sw : data.timedSwitches){
        validateTile(sw.tile, data, sw.id);
        addTrigger(std::make_unique<TimedSwitch>(sw, tileRect(sw.tile, data.tileSize)));
    }

    for (const auto &lock : data.sequenceLocks){
        validateTile(lock.tile, data, lock.id);
        for (const auto &source : lock.sequence)
            if (!registry_.hasSignal(source))
                throw std::invalid_argument("Unknown sequence input: " + source);
    }
    for (const auto &lock : data.sequenceLocks)
        addTrigger(std::make_unique<SequenceLock>(lock, tileRect(lock.tile, data.tileSize)));

    signalModules_ = registerSignalGraph(registry_, data.signalModules);

    // Controlled Doors

    for (const auto &door : data.doorObjects){
        std::vector<chrono::FloatRect> bounds;

        bounds.reserve(door.tiles.size());

        for (const auto &tile : door.tiles){
            validateTile(tile, data, door.id);

            bounds.push_back(tileRect(tile, data.tileSize));
        }

        addMechanism(std::make_unique<Door>(door, std::move(bounds)), door.condition);
    }
    std::set<std::pair<int, int>> occupied;
    for (const auto &door : data.doorObjects)
        for (const auto &tile : door.tiles)
            occupied.emplace(tile.x, tile.y);
    for (const auto &laser : data.laserBarriers){
        if (!isValidLaserBarrierData(laser))
            throw std::invalid_argument("Invalid laser configuration: " + laser.id);
        std::vector<chrono::FloatRect> bounds;
        for (const auto &tile : laser.tiles){
            validateTile(tile, data, laser.id);
            if (!occupied.emplace(tile.x, tile.y).second)
                throw std::invalid_argument("Overlapping barrier tile: " + laser.id);
            bounds.push_back(tileRect(tile, data.tileSize));
        }
        addMechanism(std::make_unique<LaserBarrier>(laser, std::move(bounds)), laser.condition);
    }
}

// Object Registration

void MechanismManager::addTrigger(std::unique_ptr<Trigger> trigger){
    if (!trigger){
        throw std::invalid_argument("Cannot register null trigger.");
    }

    registry_.registerSignal(trigger->getID(), trigger->isActive());

    triggers_.push_back(std::move(trigger));
}

void MechanismManager::addMechanism(std::unique_ptr<Mechanism> mechanism, const LogicCondition &condition){
    if (!mechanism){
        throw std::invalid_argument("Cannot register null mechanism.");
    }

    registry_.registerObject(mechanism->getID());

    mechanisms_.push_back({std::move(mechanism), condition});
}

// Validation

void MechanismManager::validateConditions() const{
    for (const auto &entry : mechanisms_){
        const auto *laser = dynamic_cast<const LaserBarrier *>(entry.object.get());
        if (laser && laser->getMode() == LaserMode::Periodic)
            continue;
        try{
            registry_.validate(entry.condition);
        } catch (const std::invalid_argument &error){
            throw std::invalid_argument("Mechanism " + entry.object->getID() + ": " + error.what());
        }
    }
}

// Lifecycle

void MechanismManager::clear(){
    lastActors_.reset();

    mechanisms_.clear();

    triggers_.clear();

    signalModules_.clear();
    registry_.clear();
}

void MechanismManager::reset(ResetReason reason){
    lastActors_.reset();

    for (auto &trigger : triggers_){
        trigger->resetFor(reason);
    }

    for (auto &entry : mechanisms_){
        // Controlled outputs are derived from current trigger signals.
        entry.object->reset();
    }

    for (const auto &module : signalModules_)
        registry_.setSignal(module.id, false);

    // Baseline initial/persistent signals: already-high signals are not events.
    synchronizeSignals();
    for (auto &trigger : triggers_)
        if (auto *lock = dynamic_cast<SequenceLock *>(trigger.get()))
            lock->baseline(registry_);

    // Restore control outputs immediately,
    // including inverted and initially active signals.

    evaluateSignals();
}

// Continuous Trigger Evaluation

void MechanismManager::updateTriggers(const ActorContext &actors){
    lastActors_ = actors;
    for (auto &trigger : triggers_){
        trigger->update(actors);
    }

    evaluateSignals();
}

// Discrete Interaction Events

void MechanismManager::applyInteractions(const std::vector<chrono::FloatRect> &actors,
                                         const ActorContext &currentActors){
    lastActors_ = currentActors;
    applyInteractions(actors);
}

void MechanismManager::applyInteractions(const std::vector<chrono::FloatRect> &actors){
    std::vector<InteractionActor> typed;
    typed.reserve(actors.size());
    for (const auto &bounds : actors)
        typed.push_back({bounds, ActorKind::Player});
    dispatchInteractions(typed);
}

void MechanismManager::applyActorInteractions(const std::vector<InteractionActor> &actors,
                                              const ActorContext &currentActors){
    lastActors_ = currentActors;
    dispatchInteractions(actors);
}

void MechanismManager::dispatchInteractions(const std::vector<InteractionActor> &actors){
    std::vector<const Trigger *> chosen;
    chosen.reserve(actors.size());
    for (const auto &actor : actors){
        const auto selection = nearestInteraction(actor);
        chosen.push_back(selection ? selection->trigger : nullptr);
    }
    for (auto &trigger : triggers_){
        for (std::size_t i = 0; i < actors.size(); ++i){
            if (chosen[i] == trigger.get()){
                trigger->interactActor(actors[i]);
                break;
            }
        }
    }

    evaluateSignals();
}

// Time-Dependent Updates

void MechanismManager::advanceTick(){
    // Sample final actor/interaction state before timers advance. A one-tick
    // relay can therefore contribute an edge even when it expires this tick.
    synchronizeSignals();
    for (auto &trigger : triggers_)
        if (auto *lock = dynamic_cast<SequenceLock *>(trigger.get()))
            lock->sampleTick(registry_);
    // Resolve sequence outputs and sample latches before short relays expire.
    synchronizeSignals();
    evaluateModules(true);

    for (auto &trigger : triggers_){
        trigger->advanceTick();
    }

    // Timer expiry is a real falling edge at the tick boundary. Remember it
    // so a relay that expires and is reactivated next tick can rise again.
    synchronizeSignals();
    for (auto &trigger : triggers_)
        if (auto *lock = dynamic_cast<SequenceLock *>(trigger.get()))
            lock->baseline(registry_);
    evaluateSignals();

    for (auto &entry : mechanisms_){
        entry.object->advanceTick();
    }
}

// Signal Synchronization

void MechanismManager::synchronizeSignals(){
    for (const auto &trigger : triggers_){
        registry_.setSignal(trigger->getID(), trigger->isActive());
    }
}

void MechanismManager::evaluateModules(bool sampleLatches){
    for (const auto &module : signalModules_){
        if (!module.latch)
            registry_.setSignal(module.id, registry_.evaluate(module.condition));
        else if (sampleLatches && registry_.evaluate(module.condition))
            registry_.setSignal(module.id, true);
    }
}

void MechanismManager::evaluateSignals(){
    // Phase 1:
    // Collect all trigger outputs.

    synchronizeSignals();

    evaluateModules(false);

    // Phase 2:
    // Resolve every request and safety override before mutating any output.

    for (auto &entry : mechanisms_){
        const auto *laser = dynamic_cast<const LaserBarrier *>(entry.object.get());
        const bool active =
            laser && laser->getMode() == LaserMode::Periodic
                ? true
                : (laser ? !registry_.evaluate(entry.condition) : registry_.evaluate(entry.condition));

        bool effective = active;
        const auto *door = dynamic_cast<const Door *>(entry.object.get());
        if (!active && door && door->isOpen() && lastActors_){
            for (const auto &area : door->getBounds()){
                if ((lastActors_->anyActorIntersects(area) || lastActors_->anyCrateIntersects(area))){
                    effective = true;
                    break;
                }
            }
        }
        entry.requestedActive = active;
        entry.effectiveActive = effective;
    }

    // Phase 3: commit the complete set of control decisions.
    for (auto &entry : mechanisms_){
        entry.object->setActive(entry.effectiveActive);
    }
}

// Collision

bool MechanismManager::intersectsActiveLaser(const chrono::FloatRect &bounds) const{
    for (const auto &entry : mechanisms_){
        const auto *laser = dynamic_cast<const LaserBarrier *>(entry.object.get());
        if (laser && laser->intersectsActiveBeam(bounds))
            return true;
    }
    return false;
}

bool MechanismManager::blocksEchoMovement(const chrono::FloatRect &before,
                                          const chrono::FloatRect &after) const{
    for (const auto &entry : mechanisms_){
        const auto *laser = dynamic_cast<const LaserBarrier *>(entry.object.get());
        if (!laser || !laser->isActive())
            continue;
        // An Echo caught by an activating beam may move out, but cannot
        // increase its overlap with any active beam tile or enter a new tile.
        for (const auto &tile : laser->getBounds()){
            const auto oldOverlap = tile.findIntersection(before);
            const auto newOverlap = tile.findIntersection(after);
            if (!newOverlap)
                continue;
            if (!oldOverlap ||
                newOverlap->size.x * newOverlap->size.y > oldOverlap->size.x * oldOverlap->size.y + 0.001f)
                return true;
        }
    }
    return false;
}

bool MechanismManager::isBlocked(const chrono::FloatRect &bounds) const{
    for (const auto &entry : mechanisms_){
        if (entry.object->isBlocked(bounds)){
            return true;
        }
    }

    return false;
}

// Read-only object visitation

void MechanismManager::visitObjects(const std::function<void(const GameObject &)> &visitor) const{
    for (const auto &trigger : triggers_)
        visitor(*trigger);
    for (const auto &entry : mechanisms_)
        visitor(*entry.object);
}

// Object Queries

const Trigger *MechanismManager::findTrigger(const MechanismID &id) const{
    for (const auto &trigger : triggers_){
        if (trigger->getID() == id){
            return trigger.get();
        }
    }

    return nullptr;
}

const Mechanism *MechanismManager::findMechanism(const MechanismID &id) const{
    for (const auto &entry : mechanisms_){
        if (entry.object->getID() == id){
            return entry.object.get();
        }
    }

    return nullptr;
}

bool MechanismManager::getSignal(const MechanismID &id) const{
    return registry_.getSignal(id);
}

std::optional<bool> MechanismManager::getRequestedActive(const MechanismID &id) const{
    for (const auto &entry : mechanisms_){
        if (entry.object->getID() == id)
            return entry.requestedActive;
    }
    return std::nullopt;
}

std::string MechanismManager::getDisplayName(const MechanismID &id) const{
    return deviceDisplayName(id, false);
}

std::string MechanismManager::getShortDisplayName(const MechanismID &id) const{
    return deviceDisplayName(id, true);
}

std::string MechanismManager::deviceDisplayName(const MechanismID &id, bool compact) const{
    // Number equipment within each category, by ID rather than registration order.
    const auto numbered = [compact](const std::string &label, std::size_t index){
        return label + (compact ? "" : " ") + (index < 10 ? "0" : "") + std::to_string(index);
    };
    if (const auto *source = findTrigger(id)){
        const auto kind = source->getSignalVisualKind();
        std::size_t index = 1;
        for (const auto &trigger : triggers_){
            if (trigger->getSignalVisualKind() == kind && trigger->getID() < id)
                ++index;
        }
        const char *label = kind == SignalVisualKind::PressurePlate       ? "Pressure Sensor"
                            : kind == SignalVisualKind::DataAuthorization ? "Data Authorization"
                            : kind == SignalVisualKind::Switch            ? "Access Relay"
                            : kind == SignalVisualKind::TimedSwitch       ? "Timed Access Relay"
                            : kind == SignalVisualKind::SequenceLock      ? "Sequence Lock"
                                                                          : "Signal Module";
        const char *code = kind == SignalVisualKind::PressurePlate       ? "P"
                           : kind == SignalVisualKind::DataAuthorization ? "DA"
                           : kind == SignalVisualKind::Switch            ? "R"
                           : kind == SignalVisualKind::TimedSwitch       ? "TR"
                           : kind == SignalVisualKind::SequenceLock      ? "SQ"
                                                                         : "SM";
        return numbered(compact ? code : label, index);
    }
    for (const auto &module : signalModules_)
        if (module.id == id)
            return compact ? id
                           : id + " [" + (module.latch ? "LATCH" : logicTypeName(module.condition.type)) + "]";
    if (const auto *object = findMechanism(id)){
        const bool gate = dynamic_cast<const Door *>(object) != nullptr;
        const bool laser = dynamic_cast<const LaserBarrier *>(object) != nullptr;
        std::size_t index = 1;
        for (const auto &entry : mechanisms_){
            if ((dynamic_cast<const Door *>(entry.object.get()) != nullptr) == gate &&
                (dynamic_cast<const LaserBarrier *>(entry.object.get()) != nullptr) == laser &&
                entry.object->getID() < id)
                ++index;
        }
        return numbered(compact ? (gate    ? "G"
                                   : laser ? "L"
                                           : "D")
                                : (gate    ? "Security Gate"
                                   : laser ? "Laser Grid"
                                           : "Security Device"),
                        index);
    }
    return compact ? "?" : "Unknown Device";
}

std::optional<MechanismVisualState> MechanismManager::getVisualState(const MechanismID &id) const{
    for (const auto &entry : mechanisms_){
        if (entry.object->getID() != id)
            continue;
        MechanismVisualState result{entry.condition.type,
                                    {},
                                    entry.requestedActive,
                                    entry.object->isActive(),
                                    entry.condition.threshold};
        for (const auto &input : entry.condition.inputs){
            const auto *trigger = findTrigger(input.source);
            result.inputs.push_back({input.source,
                                     trigger ? trigger->getSignalVisualKind() : SignalVisualKind::Generic,
                                     registry_.getSignal(input.source),
                                     input.inverted != (entry.condition.type == LogicType::Not)});
        }
        return result;
    }
    return std::nullopt;
}

std::optional<MechanismID> MechanismManager::getNearbyDoor(const chrono::FloatRect &actorBounds, float range,
                                                           const std::optional<MechanismID> &selected) const{
    if (range < 0.f)
        return std::nullopt;
    std::optional<MechanismID> best;
    float bestDistance = range * range;
    const auto center = actorBounds.position + actorBounds.size * 0.5f;
    for (const auto &entry : mechanisms_){
        const auto *door = dynamic_cast<const Door *>(entry.object.get());
        if (!door || (selected && door->getID() != *selected))
            continue;
        for (const auto &rect : door->getBounds()){
            const float dx =
                std::max(0.f, std::max(rect.position.x - center.x, center.x - (rect.position.x + rect.size.x)));
            const float dy =
                std::max(0.f, std::max(rect.position.y - center.y, center.y - (rect.position.y + rect.size.y)));
            const float distance = dx * dx + dy * dy;
            if (distance <= bestDistance && (!best || distance < bestDistance || door->getID() < *best)){
                best = door->getID();
                bestDistance = distance;
            }
        }
    }
    return best;
}

std::vector<chrono::FloatRect> MechanismManager::getInspectionBounds(const MechanismID &id) const{
    if (const auto *door = dynamic_cast<const Door *>(findMechanism(id)))
        return door->getBounds();
    if (const auto *laser = dynamic_cast<const LaserBarrier *>(findMechanism(id)))
        return laser->getBounds();
    if (const auto *sw = dynamic_cast<const Switch *>(findTrigger(id)))
        return {sw->getBounds()};
    if (const auto *relay = dynamic_cast<const TimedSwitch *>(findTrigger(id)))
        return {relay->getBounds()};
    if (const auto *lock = dynamic_cast<const SequenceLock *>(findTrigger(id)))
        return {lock->getBounds()};
    return {};
}

std::optional<MechanismID> MechanismManager::getNearbyInspectable(const chrono::FloatRect &actorBounds,
                                                                  float range,
                                                                  const std::optional<MechanismID> &selected,
                                                                  InspectionCandidates *nearby) const{
    if (!std::isfinite(range) || range < 0.f)
        return std::nullopt;
    const auto center = actorBounds.position + actorBounds.size * 0.5f;
    std::optional<MechanismID> best;
    float bestDistance = range * range;
    const auto consider = [&](const MechanismID &id, const chrono::FloatRect &rect){
        if (selected && id != *selected)
            return;
        const float dx =
            std::max(0.f, std::max(rect.position.x - center.x, center.x - rect.position.x - rect.size.x));
        const float dy =
            std::max(0.f, std::max(rect.position.y - center.y, center.y - rect.position.y - rect.size.y));
        const float distance = dx * dx + dy * dy;
        if (nearby && distance <= range * range)
            nearby->emplace_back(distance, id);
        if (distance <= bestDistance && (!best || distance < bestDistance || id < *best)){
            best = id;
            bestDistance = distance;
        }
    };
    for (const auto &entry : mechanisms_){
        if (const auto *door = dynamic_cast<const Door *>(entry.object.get()))
            for (const auto &rect : door->getBounds())
                consider(door->getID(), rect);
        if (const auto *laser = dynamic_cast<const LaserBarrier *>(entry.object.get()))
            for (const auto &rect : laser->getBounds())
                consider(laser->getID(), rect);
    }
    for (const auto &trigger : triggers_){
        if (const auto *sw = dynamic_cast<const Switch *>(trigger.get()))
            consider(sw->getID(), sw->getBounds());
        if (const auto *relay = dynamic_cast<const TimedSwitch *>(trigger.get()))
            consider(relay->getID(), relay->getBounds());
        if (const auto *lock = dynamic_cast<const SequenceLock *>(trigger.get()))
            consider(lock->getID(), lock->getBounds());
    }
    return best;
}

// Interaction Prompt

std::optional<MechanismManager::InteractionSelection>
MechanismManager::nearestInteraction(const InteractionActor &actor) const{
    std::optional<InteractionSelection> best;
    float bestDistance = 0.0f;
    const auto center = actor.bounds.position + actor.bounds.size * 0.5f;
    for (const auto &trigger : triggers_){
        const auto target = trigger->getInteractionTargetFor(actor);
        if (!target)
            continue;
        const auto d = target->center - center;
        const float distance = d.x * d.x + d.y * d.y;
        if (!best || distance < bestDistance ||
            (distance == bestDistance && trigger->getID() < best->trigger->getID())){
            best = InteractionSelection{trigger.get(), *target};
            bestDistance = distance;
        }
    }
    return best;
}

std::optional<MechanismID> MechanismManager::nearbyInteractionID(const chrono::FloatRect &actorBounds) const{
    const auto selection = nearestInteraction({actorBounds, ActorKind::Player});
    if (!selection)
        return {};
    return selection->trigger->getID();
}

std::optional<chrono::Vec2f>
MechanismManager::getNearbyInteractionPosition(const chrono::FloatRect &actorBounds) const{
    const auto selection = nearestInteraction({actorBounds, ActorKind::Player});
    if (!selection)
        return std::nullopt;
    return selection->target.promptPosition;
}

std::optional<chrono::Vec2f>
MechanismManager::getNearbySwitchPosition(const chrono::FloatRect &actorBounds) const{
    return getNearbyInteractionPosition(actorBounds);
}

// Door Status

bool MechanismManager::areAllDoorsOpen() const{
    for (const auto &entry : mechanisms_){
        const auto *door = dynamic_cast<const Door *>(entry.object.get());

        if (door && !door->isOpen()){
            return false;
        }
    }

    return true;
}

// Pressure Plate Status

std::size_t MechanismManager::getPlateCount() const{
    std::size_t count = 0;

    for (const auto &trigger : triggers_){
        if (dynamic_cast<const PressurePlate *>(trigger.get())){
            ++count;
        }
    }

    return count;
}

std::size_t MechanismManager::getActivePlateCount() const{
    std::size_t count = 0;

    for (const auto &trigger : triggers_){
        const auto *plate = dynamic_cast<const PressurePlate *>(trigger.get());

        if (plate && plate->isActive()){
            ++count;
        }
    }

    return count;
}

// Object Counts

std::size_t MechanismManager::getTriggerCount() const{
    return triggers_.size();
}

std::size_t MechanismManager::getMechanismCount() const{
    return mechanisms_.size();
}

// Registry Access

const SignalRegistry &MechanismManager::getSignalRegistry() const{
    return registry_;
}
