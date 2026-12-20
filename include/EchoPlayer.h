#pragma once

#include "Player.h"
#include "RewindEffect.h"
#include "InputFrame.h"
#include "Levels/LevelTemporalRules.h"

#include <cstddef>
#include <vector>
#include <functional>

class World;

class EchoPlayer {
    public:
        EchoPlayer();

        static constexpr std::size_t MAX_ECHOES = LevelTemporalRules::MAX_ECHOES;
        // Start a fresh level session; zero disables Echo creation.
        void resetSession(std::size_t maxEchoes, EchoOverflowPolicy policy = EchoOverflowPolicy::RejectNew);
        std::size_t getEchoLimit() const;
        EchoOverflowPolicy getOverflowPolicy() const;
        void clear();
        void appendRewindPoses(std::vector<RewindPose> &poses) const;
        void setSpawnPosition(chrono::Vec2f position);
        // True when a new timeline is created (including replacement).
        bool start(const std::vector<InputFrame> &inputs);

        void update(float deltaTime, World &world);

        bool isActive() const;
        bool isPlaybackFinished() const;

        chrono::FloatRect getBounds() const;

        struct PlaybackState {
                std::size_t number, tick, length;
                chrono::Color color;

                bool holding() const{
                    return tick >= length;
                }

                float progress() const{
                    return holding() ? 1.f : float(tick) / float(length);
                }
        };

        // Zero-based index, one-based actor number. Snapshot owns no timeline references.
        PlaybackState playbackAt(std::size_t index) const;
        std::size_t getPlaybackTick() const;
        std::size_t getRecordingSize() const;
        std::size_t getEchoCount() const;

        std::vector<chrono::FloatRect> getAllBounds() const;

        const std::vector<chrono::FloatRect> &getInteractionBounds() const;

        struct Afterimage {
                chrono::FloatRect bounds;

                Facing8 facing = Facing8::S;

                bool moving = false;

                int walkFrame = 0;

                float age = 0.0f;
                unsigned char alpha() const;
        };

        // References are only valid during the read-only callback.
        using VisualVisitor =
            std::function<void(const Player &, const std::vector<Afterimage> &, chrono::Color, std::size_t)>;
        void visitVisuals(const VisualVisitor &visitor) const;

    private:
        // Afterimage configuration.

        static constexpr float AFTERIMAGE_INTERVAL = 0.06f;

        static constexpr float AFTERIMAGE_LIFETIME = 0.45f;

        static constexpr std::size_t MAX_AFTERIMAGES = 8;

        static constexpr int AFTERIMAGE_ALPHA = 130;

        // Recorded timeline.

        struct Timeline {
                Player player;

                std::vector<InputFrame> recording;

                std::size_t playbackTick = 0;

                // Independent afterimage state.

                std::vector<Afterimage> afterimages;

                float afterimageTimer = 0.0f;
        };

        chrono::Vec2f spawnPosition{200.0f, 324.0f};
        std::vector<Timeline> timelines;
        std::size_t echoLimit = MAX_ECHOES;
        EchoOverflowPolicy overflowPolicy = EchoOverflowPolicy::RejectNew;

        std::vector<chrono::FloatRect> interactionBounds;

        void restartPlayback();

        // Afterimage management.

        void updateAfterimages(Timeline &timeline, float deltaTime);

        void createAfterimage(Timeline &timeline);
};
