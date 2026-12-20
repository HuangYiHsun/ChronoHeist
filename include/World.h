#pragma once

#include "LevelData.h"
#include "DynamicObjects.h"
#include "Mechanisms/MechanismManager.h"

#include "Core/Types.h"

#include <cstddef>
#include <optional>
#include <vector>

class World {
    public:
        World();

        // Lifecycle

        void loadLevel(const LevelData &data);

        void reset(ResetReason reason = ResetReason::LevelRestart);

        // Simulation

        // Legacy single-Echo compatibility.
        void update(const chrono::FloatRect &playerBounds,
                    const std::optional<chrono::FloatRect> &echoBounds = std::nullopt);

        // Multi-Echo update.
        void update(const chrono::FloatRect &playerBounds, const std::vector<chrono::FloatRect> &echoBounds);

        // Process one batch of interaction events.
        void applyInteractions(const std::vector<chrono::FloatRect> &actorBounds);

        // Refresh actor occupancy without re-evaluating continuous triggers.
        void applyInteractions(const std::vector<chrono::FloatRect> &actorBounds,
                               const chrono::FloatRect &playerBounds,
                               const std::vector<chrono::FloatRect> &echoBounds);

        void applyActorInteractions(const std::vector<InteractionActor> &actors,
                                    const chrono::FloatRect &playerBounds,
                                    const std::vector<chrono::FloatRect> &echoBounds);

        // Advance timed mechanisms exactly once per tick.
        void advanceTick();
        // Fixed-tick actor slots: player 0, Echoes in playback order 1..N.
        void beginMovementTick(const chrono::FloatRect &player, const std::vector<chrono::FloatRect> &echoes);
        bool tryMoveActor(const chrono::FloatRect &before, const chrono::FloatRect &after, bool echoActor,
                          std::size_t actorSlot = 0);

        const std::vector<MovableCrate> &getCrates() const{
            return crates_;
        }

        const std::vector<MovingBarrier> &getMovingBarriers() const{
            return barriers_;
        }

        const std::vector<PassageGate> &getPassageGates() const{
            return passageGates_;
        }

        const PassageGate *findPassageGate(const MechanismID &id) const;
        const MovableCrate *findCrate(const MechanismID &id) const;
        const MovingBarrier *findMovingBarrier(const MechanismID &id) const;
        std::vector<chrono::FloatRect> getInspectionBounds(const MechanismID &id) const;
        std::optional<MechanismID>
        getNearbyInspectable(const chrono::FloatRect &actor, float range,
                             const std::optional<MechanismID> &selected = std::nullopt,
                             InspectionCandidates *nearby = nullptr) const;

        // Read-only Rendering Data

        int getTileSize() const{
            return tileSize;
        }

        int getColumns() const{
            return columns;
        }

        int getRows() const{
            return rows;
        }

        const std::vector<chrono::FloatRect> &getWalls() const{
            return walls;
        }

        const chrono::FloatRect &getExitZone() const{
            return exitZone;
        }

        // Collision and Completion

        bool intersectsActiveLaser(const chrono::FloatRect &bounds) const;
        bool blocksEchoMovement(const chrono::FloatRect &before, const chrono::FloatRect &after) const;

        bool isBlocked(const chrono::FloatRect &bounds) const;

        bool isComplete(const chrono::FloatRect &playerBounds) const;

        // Compatibility Status Queries

        bool isDoorOpen() const;

        std::optional<chrono::Vec2f> getNearbyInteractionPosition(const chrono::FloatRect &actorBounds) const;

        std::optional<chrono::Vec2f> getNearbySwitchPosition(const chrono::FloatRect &actorBounds) const;

        std::size_t getPlateCount() const;

        std::size_t getActivePlateCount() const;

        // Mechanism Access

        const MechanismManager &getMechanismManager() const;

    private:
        // Map Configuration

        int tileSize = 40;

        int columns = 32;

        int rows = 18;

        std::vector<chrono::FloatRect> walls;

        chrono::FloatRect exitZone;

        // Mechanism System

        MechanismManager mechanismManager;
        std::vector<MovableCrate> crates_;
        std::vector<MovingBarrier> barriers_;
        std::vector<PassageGate> passageGates_;
        bool passageBlocksObject(const chrono::FloatRect &bounds) const;
        std::vector<chrono::FloatRect> actorOccupancy_;
        bool staticBlocked(const chrono::FloatRect &bounds) const;
        ActorContext actorContext(const chrono::FloatRect &player,
                                  const std::vector<chrono::FloatRect> &echoes) const;

        // Geometry Helpers

        chrono::FloatRect tileRect(int x, int y) const;

        bool intersects(const chrono::FloatRect &a, const chrono::FloatRect &b) const;
};
