#include "World.h"

#include "Levels/LevelValidator.h"

#include <utility>
#include <algorithm>
#include <cmath>

// Constructor

World::World() = default;

// Level Loading

void World::loadLevel(const LevelData &data){
    LevelValidator::validate(data);

    // Validate and construct the mechanism system
    // before replacing the current world.

    MechanismManager nextMechanisms;

    nextMechanisms.loadLevel(data);

    tileSize = data.tileSize;

    columns = data.columns;

    rows = data.rows;

    walls.clear();

    walls.reserve(data.walls.size());

    for (const auto &tile : data.walls){
        walls.push_back(tileRect(tile.x, tile.y));
    }

    exitZone = tileRect(data.exitZone.x, data.exitZone.y);

    mechanismManager = std::move(nextMechanisms);
    crates_.clear();
    barriers_.clear();
    passageGates_.clear();
    actorOccupancy_.clear();
    for (const auto &gate : data.passageGates)
        passageGates_.emplace_back(gate, tileSize);
    for (const auto &dataCrate : data.movableCrates){
        auto b = tileRect(dataCrate.tile.x, dataCrate.tile.y);
        b.position += b.size * .05f;
        b.size *= .9f;
        crates_.emplace_back(dataCrate, b);
    }
    for (const auto &barrier : data.movingBarriers)
        barriers_.emplace_back(barrier, tileSize);
    std::sort(crates_.begin(), crates_.end(), [](const auto &a, const auto &b){ return a.id() < b.id(); });
    std::sort(barriers_.begin(), barriers_.end(), [](const auto &a, const auto &b){ return a.id() < b.id(); });
}

// Reset

void World::reset(ResetReason reason){
    for (auto &crate : crates_)
        crate.reset();
    for (auto &barrier : barriers_)
        barrier.reset();
    for (auto &gate : passageGates_)
        gate.resetFeedback();
    actorOccupancy_.clear();
    mechanismManager.reset(reason);
}

// Geometry Helpers

chrono::FloatRect World::tileRect(int x, int y) const{
    const float size = static_cast<float>(tileSize);

    return chrono::FloatRect({static_cast<float>(x) * size, static_cast<float>(y) * size}, {size, size});
}

bool World::intersects(const chrono::FloatRect &a, const chrono::FloatRect &b) const{
    return a.findIntersection(b).has_value();
}

// Single-Echo Compatibility

void World::update(const chrono::FloatRect &playerBounds, const std::optional<chrono::FloatRect> &echoBounds){
    std::vector<chrono::FloatRect> echoes;

    if (echoBounds.has_value()){
        echoes.push_back(*echoBounds);
    }

    update(playerBounds, echoes);
}

// Multi-Echo Simulation

void World::update(const chrono::FloatRect &playerBounds, const std::vector<chrono::FloatRect> &echoBounds){
    actorOccupancy_ = {playerBounds};
    actorOccupancy_.insert(actorOccupancy_.end(), echoBounds.begin(), echoBounds.end());
    ActorContext actors = actorContext(playerBounds, echoBounds);

    mechanismManager.updateTriggers(actors);
}

// Interaction Events

void World::applyInteractions(const std::vector<chrono::FloatRect> &actorBounds){
    mechanismManager.applyInteractions(actorBounds);
}

void World::applyInteractions(const std::vector<chrono::FloatRect> &actorBounds,
                              const chrono::FloatRect &playerBounds,
                              const std::vector<chrono::FloatRect> &echoBounds){
    mechanismManager.applyInteractions(actorBounds, actorContext(playerBounds, echoBounds));
}

void World::applyActorInteractions(const std::vector<InteractionActor> &actors,
                                   const chrono::FloatRect &playerBounds,
                                   const std::vector<chrono::FloatRect> &echoBounds){
    mechanismManager.applyActorInteractions(actors, actorContext(playerBounds, echoBounds));
}

// Time-Dependent Mechanisms

namespace {
    chrono::FloatRect swept(const chrono::FloatRect &a, const chrono::FloatRect &b){
        const chrono::Vec2f low{std::min(a.position.x, b.position.x), std::min(a.position.y, b.position.y)};
        const chrono::Vec2f high{std::max(a.position.x + a.size.x, b.position.x + b.size.x),
                                 std::max(a.position.y + a.size.y, b.position.y + b.size.y)};
        return {low, high - low};
    }
}

ActorContext World::actorContext(const chrono::FloatRect &player,
                                 const std::vector<chrono::FloatRect> &echoes) const{
    ActorContext result{player, echoes};
    for (const auto &crate : crates_)
        result.crateBounds.push_back(crate.bounds());
    return result;
}

void World::beginMovementTick(const chrono::FloatRect &player, const std::vector<chrono::FloatRect> &echoes){
    actorOccupancy_ = {player};
    actorOccupancy_.insert(actorOccupancy_.end(), echoes.begin(), echoes.end());
    for (auto &crate : crates_)
        crate.beginTick();
    for (auto &gate : passageGates_)
        gate.beginTick();
}

void World::advanceTick(){
    mechanismManager.advanceTick();
    for (auto &barrier : barriers_){
        const auto &data = barrier.definition();
        const bool signal = data.mode == MovingBarrierMode::Periodic ||
                            mechanismManager.getSignalRegistry().evaluate(data.condition);
        const int next = barrier.nextProgress(signal);
        if (next == barrier.progress()){
            barrier.advance(next, false);
            continue;
        }
        const auto area = swept(barrier.bounds(), barrier.at(next));
        bool blocked = staticBlocked(area) || passageBlocksObject(area);
        for (const auto &actor : actorOccupancy_)
            blocked |= intersects(area, actor);
        for (const auto &crate : crates_)
            blocked |= intersects(area, crate.bounds());
        for (const auto &other : barriers_)
            if (&other != &barrier)
                blocked |= intersects(area, other.bounds());
        barrier.advance(next, blocked);
    }
    for (auto &crate : crates_)
        crate.beginTick();
}

bool World::tryMoveActor(const chrono::FloatRect &before, const chrono::FloatRect &after, bool echoActor,
                         std::size_t actorSlot){
    const auto delta = after.position - before.position;
    if (delta == chrono::Vec2f{})
        return true;
    if (staticBlocked(after) || (echoActor && blocksEchoMovement(before, after)))
        return false;
    const auto path = swept(before, after);
    const bool diagonal = delta.x != 0.f && delta.y != 0.f;
    // Preserve the existing axis collision / laser / passage feedback rules
    // when the atomic diagonal crate attempt is near other obstacles.
    if (diagonal && (staticBlocked(path) || passageBlocksObject(path) || intersectsActiveLaser(path)))
        return false;
    bool denied = false;
    for (auto &gate : passageGates_)
        if (!gate.permits(before, after, path, echoActor)){
            gate.notePassage(false);
            denied = true;
        }
    if (denied)
        return false;
    for (const auto &barrier : barriers_)
        if (intersects(path, barrier.bounds()))
            return false;
    MovableCrate *target = nullptr;
    for (auto &crate : crates_)
        if (intersects(swept(before, after), crate.bounds())){
            if (target || crate.pushedThisTick() || !intersects(after, crate.bounds()))
                return false;
            target = &crate;
        }
    if (target){
        // One successful push per crate per tick, including diagonal pushes.
        // At first contact, carry only the unused fraction of actor movement.
        // Both components use the same fraction: no diagonal speed bonus.
        auto next = target->bounds();
        if (diagonal){
            const float entryX = delta.x > 0.f
                                     ? (next.position.x - (before.position.x + before.size.x)) / delta.x
                                     : (next.position.x + next.size.x - before.position.x) / delta.x;
            const float entryY = delta.y > 0.f
                                     ? (next.position.y - (before.position.y + before.size.y)) / delta.y
                                     : (next.position.y + next.size.y - before.position.y) / delta.y;
            const float entry = std::max({0.f, entryX, entryY});
            if (entry >= 1.f || intersects(before, next))
                return false;
            next.position += delta * (1.f - entry);
            // Snap the contact face exactly; avoid float overlap at the seam.
            if (entryX >= entryY)
                next.position.x =
                    delta.x > 0.f ? after.position.x + after.size.x : after.position.x - next.size.x;
            else
                next.position.y =
                    delta.y > 0.f ? after.position.y + after.size.y : after.position.y - next.size.y;
        } else if (delta.x > 0)
            next.position.x = after.position.x + after.size.x;
        else if (delta.x < 0)
            next.position.x = after.position.x - next.size.x;
        else if (delta.y > 0)
            next.position.y = after.position.y + after.size.y;
        else
            next.position.y = after.position.y - next.size.y;
        const auto area = swept(target->bounds(), next);
        if (staticBlocked(area) || passageBlocksObject(area) || intersects(next, after))
            return false;
        for (const auto &other : crates_)
            if (&other != target && intersects(area, other.bounds()))
                return false;
        for (const auto &barrier : barriers_)
            if (intersects(area, barrier.bounds()))
                return false;
        for (std::size_t i = 0; i < actorOccupancy_.size(); ++i)
            if (i != actorSlot && intersects(area, actorOccupancy_[i]))
                return false;
        target->push(next);
    }
    // Only actual successful forward movement may produce a grant. A wall,
    // crate or moving barrier rejected above must never flash green.
    for (auto &gate : passageGates_){
        if (!isDirectional(gate.kind()) || !intersects(path, gate.bounds()))
            continue;
        const auto d = passageDirection(gate.kind());
        if (d.x * delta.x + d.y * delta.y > 0.f)
            gate.notePassage(true);
    }
    if (actorSlot < actorOccupancy_.size())
        actorOccupancy_[actorSlot] = after;
    return true;
}

const PassageGate *World::findPassageGate(const MechanismID &id) const{
    for (const auto &gate : passageGates_)
        if (gate.id() == id)
            return &gate;
    return nullptr;
}

bool World::passageBlocksObject(const chrono::FloatRect &bounds) const{
    for (const auto &gate : passageGates_)
        if (intersects(bounds, gate.bounds()))
            return true;
    return false;
}

const MovableCrate *World::findCrate(const MechanismID &id) const{
    for (const auto &crate : crates_)
        if (crate.id() == id)
            return &crate;
    return nullptr;
}

const MovingBarrier *World::findMovingBarrier(const MechanismID &id) const{
    for (const auto &barrier : barriers_)
        if (barrier.id() == id)
            return &barrier;
    return nullptr;
}

std::vector<chrono::FloatRect> World::getInspectionBounds(const MechanismID &id) const{
    if (const auto *gate = findPassageGate(id))
        return {gate->bounds()};
    if (const auto *crate = findCrate(id))
        return {crate->bounds()};
    if (const auto *barrier = findMovingBarrier(id))
        return {barrier->bounds()};
    return mechanismManager.getInspectionBounds(id);
}

std::optional<MechanismID> World::getNearbyInspectable(const chrono::FloatRect &actor, float range,
                                                       const std::optional<MechanismID> &selected,
                                                       InspectionCandidates *nearby) const{
    auto best = mechanismManager.getNearbyInspectable(actor, range, selected, nearby);
    if (crates_.empty() && barriers_.empty() && passageGates_.empty())
        return best;
    if (!std::isfinite(range) || range < 0.f)
        return std::nullopt;
    const auto center = actor.position + actor.size * .5f;
    const auto distance = [&](const chrono::FloatRect &r){
        const float dx = std::max(0.f, std::max(r.position.x - center.x, center.x - r.position.x - r.size.x));
        const float dy = std::max(0.f, std::max(r.position.y - center.y, center.y - r.position.y - r.size.y));
        return dx * dx + dy * dy;
    };
    float nearest = range * range;
    if (best)
        for (const auto &b : getInspectionBounds(*best))
            nearest = std::min(nearest, distance(b));
    const auto consider = [&](const MechanismID &id, const chrono::FloatRect &b){
        if (selected && *selected != id)
            return;
        const auto d = distance(b);
        if (nearby && d <= range * range)
            nearby->emplace_back(d, id);
        if (d <= range * range && (!best || d < nearest || (d == nearest && id < *best))){
            best = id;
            nearest = d;
        }
    };
    for (const auto &crate : crates_)
        consider(crate.id(), crate.bounds());
    for (const auto &barrier : barriers_)
        consider(barrier.id(), barrier.bounds());
    for (const auto &gate : passageGates_)
        consider(gate.id(), gate.bounds());
    return best;
}

// Collision Detection

bool World::intersectsActiveLaser(const chrono::FloatRect &bounds) const{
    return mechanismManager.intersectsActiveLaser(bounds);
}

bool World::blocksEchoMovement(const chrono::FloatRect &before, const chrono::FloatRect &after) const{
    return mechanismManager.blocksEchoMovement(before, after);
}

bool World::isBlocked(const chrono::FloatRect &bounds) const{
    if (staticBlocked(bounds) || passageBlocksObject(bounds))
        return true;
    for (const auto &crate : crates_)
        if (intersects(bounds, crate.bounds()))
            return true;
    for (const auto &barrier : barriers_)
        if (intersects(bounds, barrier.bounds()))
            return true;
    return false;
}

bool World::staticBlocked(const chrono::FloatRect &bounds) const{
    if (bounds.position.x < 0 || bounds.position.y < 0 ||
        bounds.position.x + bounds.size.x > float(columns) * tileSize ||
        bounds.position.y + bounds.size.y > float(rows) * tileSize)
        return true;

    // Static map walls.

    for (const auto &wall : walls){
        if (intersects(bounds, wall)){
            return true;
        }
    }

    // Dynamic mechanism collision.

    return mechanismManager.isBlocked(bounds);
}

// Level Completion

bool World::isComplete(const chrono::FloatRect &playerBounds) const{
    return intersects(playerBounds, exitZone);
}

// World Status

bool World::isDoorOpen() const{
    return mechanismManager.areAllDoorsOpen();
}

std::size_t World::getPlateCount() const{
    return mechanismManager.getPlateCount();
}

std::size_t World::getActivePlateCount() const{
    return mechanismManager.getActivePlateCount();
}

// Interaction Prompt

std::optional<chrono::Vec2f> World::getNearbyInteractionPosition(const chrono::FloatRect &actorBounds) const{
    return mechanismManager.getNearbyInteractionPosition(actorBounds);
}

std::optional<chrono::Vec2f> World::getNearbySwitchPosition(const chrono::FloatRect &actorBounds) const{
    return getNearbyInteractionPosition(actorBounds);
}

// Mechanism Manager Access

const MechanismManager &World::getMechanismManager() const{
    return mechanismManager;
}
