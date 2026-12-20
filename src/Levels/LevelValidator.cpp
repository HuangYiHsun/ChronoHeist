#include "Levels/LevelValidator.h"
#include "Mechanisms/SignalRegistry.h"
#include "Mechanisms/SignalGraph.h"
#include "Core/ActorDimensions.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <stdexcept>
#include <utility>

void LevelValidator::validate(const LevelData &level){
    const auto fail = [&](const std::string &message){
        throw std::invalid_argument("Level " + std::to_string(level.chapter) + "-" + std::to_string(level.id) +
                                    ": " + message);
    };
    if (level.inspectionPolicy && !validInspectionPolicy(*level.inspectionPolicy))
        fail("Invalid inspection policy");
    const auto &rules = level.temporalRules;
    if (rules.loopTicks < 1 || rules.loopTicks > LevelTemporalRules::MAX_LOOP_TICKS)
        fail("Invalid temporal loop ticks");
    if (rules.maxEchoes < 0 || rules.maxEchoes > LevelTemporalRules::MAX_ECHOES)
        fail("Invalid temporal Echo limit");
    if (rules.overflowPolicy != EchoOverflowPolicy::RejectNew &&
        rules.overflowPolicy != EchoOverflowPolicy::ReplaceOldest)
        fail("Invalid Echo overflow policy");
    // Loop numbering starts at 1 and uses int in the existing runtime.
    if (rules.maxRewinds && (*rules.maxRewinds < 0 || *rules.maxRewinds == std::numeric_limits<int>::max()))
        fail("Invalid temporal rewind limit");
    if (level.columns <= 0 || level.rows <= 0 || level.tileSize <= 0)
        fail("Invalid map dimensions");
    // World and renderer use integer pixel dimensions.
    if (level.columns > std::numeric_limits<int>::max() / level.tileSize ||
        level.rows > std::numeric_limits<int>::max() / level.tileSize)
        fail("Map pixel dimensions overflow");
    const auto validTile = [&](chrono::Vec2i p){
        return p.x >= 0 && p.y >= 0 && p.x < level.columns && p.y < level.rows;
    };
    const auto requireTile = [&](chrono::Vec2i p, const std::string &label){
        if (!validTile(p))
            fail(label + " outside map");
    };
    const double size = level.tileSize;
    const double x = level.spawnPosition.x, y = level.spawnPosition.y;
    const double body = chrono::PLAYER_BODY_SIZE;
    if (!std::isfinite(x) || !std::isfinite(y) || x < 0 || y < 0 || x + body > level.columns * size ||
        y + body > level.rows * size)
        fail("Invalid player spawn");
    const auto overlapsSpawn = [&](chrono::Vec2i p){
        const double left = p.x * size, top = p.y * size;
        return x < left + size && x + body > left && y < top + size && y + body > top;
    };
    std::set<std::pair<int, int>> walls;
    for (auto p : level.walls){
        requireTile(p, "Wall");
        walls.emplace(p.x, p.y); // Legacy duplicate walls are harmless.
        if (overlapsSpawn(p))
            fail("Spawn overlaps wall");
    }
    const auto onWall = [&](chrono::Vec2i p){ return walls.count({p.x, p.y}) != 0; };
    validateEnvironment(level);
    requireTile(level.exitZone, "Exit");
    if (onWall(level.exitZone))
        fail("Exit overlaps wall");

    SignalRegistry registry;
    try{
        for (const auto &plate : level.plates){
            requireTile(plate.tile, "Plate " + plate.id);
            if (onWall(plate.tile))
                fail("Plate overlaps wall: " + plate.id);
            switch (plate.actorFilter){
                case PlateActorFilter::AnyActor:
                case PlateActorFilter::PlayerOnly:
                case PlateActorFilter::EchoOnly:
                    break;
                default:
                    fail("Invalid plate actor filter: " + plate.id);
            }
            if (plate.acceptsCrates && plate.actorFilter != PlateActorFilter::AnyActor)
                fail("Only ordinary plates may accept crates: " + plate.id);
            registry.registerSignal(plate.id, false);
        }
        for (const auto &sw : level.switches){
            requireTile(sw.tile, "Switch " + sw.id);
            // Wall-mounted switches are valid.
            if (!std::isfinite(sw.interactionReach) || sw.interactionReach < 0)
                fail("Invalid switch reach: " + sw.id);
            switch (sw.actorFilter){
                case ActorFilter::AnyActor:
                case ActorFilter::PlayerOnly:
                case ActorFilter::EchoOnly:
                    break;
                default:
                    fail("Invalid switch actor filter: " + sw.id);
            }
            switch (sw.resetPolicy){
                case ResetPolicy::ResetOnRewind:
                case ResetPolicy::PersistAcrossRewinds:
                    break;
                default:
                    fail("Invalid switch reset policy: " + sw.id);
            }
            registry.registerSignal(sw.id, sw.initiallyActive);
        }
        for (const auto &sw : level.timedSwitches){
            requireTile(sw.tile, "Timed relay " + sw.id);
            if (!isValidTimedSwitchData(sw))
                fail("Invalid timed relay configuration: " + sw.id);
            registry.registerSignal(sw.id, false);
        }
        // Only ordinary triggers may be sequence inputs; reject chains/cycles.
        for (const auto &lock : level.sequenceLocks){
            requireTile(lock.tile, "Sequence lock " + lock.id);
            if (!isValidSequenceLockData(lock) || onWall(lock.tile))
                fail("Invalid sequence lock configuration: " + lock.id);
            for (const auto &source : lock.sequence)
                if (!registry.hasSignal(source))
                    fail("Unknown sequence input: " + source);
        }
        for (const auto &lock : level.sequenceLocks)
            registry.registerSignal(lock.id, false);
        registerSignalGraph(registry, level.signalModules);
        const auto &runtime = level.runtime;
        const auto validLifetime = [](LevelLifetime v){
            return v == LevelLifetime::Loop || v == LevelLifetime::Attempt;
        };
        if (!validLifetime(runtime.objectiveLifetime))
            fail("Invalid objective lifetime");
        std::set<std::string> runtimeIds;
        auto validateRules = [&](const std::vector<LevelCondition> &conditions, std::size_t maxObjectives){
            if (conditions.empty())
                fail("Empty runtime condition");
            for (const auto &c : conditions)
                switch (c.kind){
                    case LevelConditionKind::Signal:
                        registry.validate(c.signal);
                        break;
                    case LevelConditionKind::PlayerRegion: {
                        const auto r = c.region;
                        requireTile(r.position, "Runtime region");
                        if (r.size.x <= 0 || r.size.y <= 0 || r.size.x > level.columns - r.position.x ||
                            r.size.y > level.rows - r.position.y)
                            fail("Invalid runtime region");
                        break;
                    }
                    case LevelConditionKind::Objectives:
                        if (c.minimum > maxObjectives)
                            fail("Unreachable objective condition");
                        break;
                    case LevelConditionKind::AnalysisUsed:
                        if (c.minimum != 1)
                            fail("Invalid analysis objective");
                        break;
                    case LevelConditionKind::RetainedSignal: {
                        registry.validate(c.signal);
                        if (c.signal.type != LogicType::Direct || c.signal.inputs.size() != 1 ||
                            c.signal.inputs[0].inverted)
                            fail("Invalid retained signal condition");
                        const auto &source = c.signal.inputs[0].source;
                        const auto persistent = [&](const auto &device){
                            return device.id == source &&
                                   device.resetPolicy == ResetPolicy::PersistAcrossRewinds;
                        };
                        if (!std::any_of(level.switches.begin(), level.switches.end(), persistent) &&
                            !std::any_of(level.timedSwitches.begin(), level.timedSwitches.end(), persistent))
                            fail("Retained signal requires persistent device");
                        break;
                    }
                    case LevelConditionKind::LoopTicks:
                        if (c.minimum > static_cast<std::size_t>(rules.loopTicks))
                            fail("Unreachable runtime tick condition");
                        break;
                    case LevelConditionKind::Rewinds:
                        if (level.temporalRules.maxRewinds &&
                            c.minimum > static_cast<std::size_t>(*level.temporalRules.maxRewinds))
                            fail("Unreachable rewind condition");
                        break;
                    case LevelConditionKind::EchoCount:
                        if (c.minimum > static_cast<std::size_t>(level.temporalRules.maxEchoes))
                            fail("Unreachable echo count");
                        break;
                    default:
                        fail("Unknown runtime condition");
                }
        };
        for (std::size_t i = 0; i < runtime.objectives.size(); ++i){
            const auto &o = runtime.objectives[i];
            if (o.id.empty() || o.text.empty() || !runtimeIds.insert(o.id).second)
                fail("Invalid objective ID/text");
            validateRules(o.requirements, i);
        }
        for (const auto &e : runtime.events){
            if (e.id.empty() || !runtimeIds.insert(e.id).second || !validLifetime(e.lifetime))
                fail("Invalid event ID/lifetime");
            validateRules(e.requirements, runtime.objectives.size());
        }
        for (const auto &h : runtime.hints){
            if (h.text.empty())
                fail("Empty runtime hint");
            validateRules(h.requirements, runtime.objectives.size());
        }
        std::set<std::pair<int, int>> doorTiles;
        for (const auto &door : level.doorObjects){
            registry.registerObject(door.id);
            if (door.tiles.empty())
                fail("Door has no tiles: " + door.id);
            if (door.style != DoorStyle::PressurePlate && door.style != DoorStyle::Switch)
                fail("Invalid door style: " + door.id);
            for (auto p : door.tiles){
                requireTile(p, "Door " + door.id);
                if (onWall(p))
                    fail("Door overlaps wall: " + door.id);
                if (overlapsSpawn(p))
                    fail("Spawn overlaps door: " + door.id);
                if (!doorTiles.emplace(p.x, p.y).second)
                    fail("Duplicate or overlapping door tile: " + door.id);
            }
            try{
                registry.validate(door.condition);
            } catch (const std::invalid_argument &e){
                throw std::invalid_argument("Door " + door.id + ": " + e.what());
            }
        }
        for (const auto &laser : level.laserBarriers){
            registry.registerObject(laser.id);
            if (!isValidLaserBarrierData(laser))
                fail("Invalid laser configuration: " + laser.id);
            for (auto p : laser.tiles){
                requireTile(p, "Laser " + laser.id);
                if (onWall(p) || overlapsSpawn(p) || p == level.exitZone)
                    fail("Laser overlaps wall, spawn or exit: " + laser.id);
                if (!doorTiles.emplace(p.x, p.y).second)
                    fail("Overlapping barrier tile: " + laser.id);
            }
            if (laser.mode != LaserMode::Periodic)
                registry.validate(laser.condition);
        }
        for (const auto &gate : level.passageGates){
            registry.registerObject(gate.id);
            if (gate.tiles.empty() || (!isDirectional(gate.kind) && gate.kind != PassageKind::PlayerOnly &&
                                       gate.kind != PassageKind::EchoOnly))
                fail("Invalid passage gate: " + gate.id);
            auto lo = gate.tiles.front(), hi = lo;
            for (auto t : gate.tiles){
                requireTile(t, "Passage gate " + gate.id);
                if (onWall(t) || overlapsSpawn(t) || t == level.exitZone || !doorTiles.emplace(t.x, t.y).second)
                    fail("Overlapping passage gate: " + gate.id);
                lo.x = std::min(lo.x, t.x);
                lo.y = std::min(lo.y, t.y);
                hi.x = std::max(hi.x, t.x);
                hi.y = std::max(hi.y, t.y);
            }
            if ((lo.x != hi.x && lo.y != hi.y) ||
                gate.tiles.size() != static_cast<std::size_t>(hi.x - lo.x + hi.y - lo.y + 1))
                fail("Passage gate must be a continuous strip: " + gate.id);
            const auto dir = passageDirection(gate.kind);
            if ((dir.x != 0 && lo.x != hi.x) || (dir.y != 0 && lo.y != hi.y))
                fail("Passage direction must cross the strip: " + gate.id);
        }
        std::set<std::pair<int, int>> crateTiles, barrierStarts;
        for (const auto &crate : level.movableCrates){
            registry.registerObject(crate.id);
            requireTile(crate.tile, "Crate " + crate.id);
            if (onWall(crate.tile) || overlapsSpawn(crate.tile) || crate.tile == level.exitZone ||
                doorTiles.count({crate.tile.x, crate.tile.y}) ||
                !crateTiles.emplace(crate.tile.x, crate.tile.y).second)
                fail("Invalid or overlapping crate: " + crate.id);
        }
        for (const auto &b : level.movingBarriers){
            registry.registerObject(b.id);
            requireTile(b.start, "Barrier start " + b.id);
            requireTile(b.end, "Barrier end " + b.id);
            const int dx = std::abs(b.end.x - b.start.x), dy = std::abs(b.end.y - b.start.y);
            if (b.size.x < 1 || b.size.y < 1 || b.size.x > level.columns || b.size.y > level.rows ||
                (dx == 0) == (dy == 0) || b.travelTicks <= 0 ||
                (static_cast<long long>(dx) + dy) * 4 > b.travelTicks ||
                b.travelTicks > LevelTemporalRules::MAX_LOOP_TICKS ||
                std::max(b.start.x, b.end.x) > level.columns - b.size.x ||
                std::max(b.start.y, b.end.y) > level.rows - b.size.y)
                fail("Invalid barrier route: " + b.id);
            switch (b.mode){
                case MovingBarrierMode::Periodic:
                    if (!b.condition.inputs.empty())
                        fail("Periodic barrier has inputs: " + b.id);
                    break;
                case MovingBarrierMode::SignalControlled:
                case MovingBarrierMode::Hybrid:
                    registry.validate(b.condition);
                    break;
                default:
                    fail("Invalid barrier mode: " + b.id);
            }
            for (int y = std::min(b.start.y, b.end.y); y < std::max(b.start.y, b.end.y) + b.size.y; ++y)
                for (int x0 = std::min(b.start.x, b.end.x); x0 < std::max(b.start.x, b.end.x) + b.size.x;
                     ++x0){
                    const chrono::Vec2i p{x0, y};
                    if (onWall(p) || p == level.exitZone || doorTiles.count({x0, y}))
                        fail("Barrier route overlaps wall, door, laser or exit: " + b.id);
                    const bool initial = x0 >= b.start.x && x0 < b.start.x + b.size.x && y >= b.start.y &&
                                         y < b.start.y + b.size.y;
                    if (initial &&
                        (overlapsSpawn(p) || crateTiles.count({x0, y}) || !barrierStarts.emplace(x0, y).second))
                        fail("Barrier starts occupied: " + b.id);
                }
        }
    } catch (const std::invalid_argument &e){
        const std::string message = e.what();
        if (message.rfind("Level ", 0) == 0)
            throw;
        fail(message);
    }
}
