#pragma once

#include "Core/Types.h"

#include <vector>

enum class ActorKind { Player, Echo, Zero };

struct InteractionActor {
        chrono::FloatRect bounds;
        ActorKind kind;
};

struct ActorContext {
        chrono::FloatRect playerBounds;

        std::vector<chrono::FloatRect> echoBounds;
        std::vector<chrono::FloatRect> crateBounds{};

        bool anyCrateIntersects(const chrono::FloatRect &area) const{
            for (const auto &box : crateBounds)
                if (box.findIntersection(area))
                    return true;
            return false;
        }

        // Check the player and every Echo.
        bool anyActorIntersects(const chrono::FloatRect &area) const{
            if (playerBounds.findIntersection(area).has_value()){
                return true;
            }

            for (const auto &echo : echoBounds){
                if (echo.findIntersection(area).has_value()){
                    return true;
                }
            }

            return false;
        }

        // Check only Echoes.
        bool anyEchoIntersects(const chrono::FloatRect &area) const{
            for (const auto &echo : echoBounds){
                if (echo.findIntersection(area).has_value()){
                    return true;
                }
            }

            return false;
        }

        // Check only the real player.
        bool playerIntersects(const chrono::FloatRect &area) const{
            return playerBounds.findIntersection(area).has_value();
        }
};
