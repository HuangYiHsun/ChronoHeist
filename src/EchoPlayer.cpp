#include "EchoPlayer.h"
#include "World.h"

#include <algorithm>
#include <array>
#include <utility>
#include <stdexcept>

namespace {
    constexpr std::array<chrono::Color, 4> ECHO_PALETTE = {
        chrono::Color(175, 133, 255, 150), // Violet
        chrono::Color(255, 125, 197, 150), // Pink
        chrono::Color(255, 209, 102, 150), // Amber
        chrono::Color(121, 168, 255, 150)  // Blue
    };

}

EchoPlayer::EchoPlayer() = default;

void EchoPlayer::appendRewindPoses(std::vector<RewindPose> &poses) const{
    for (std::size_t i = 0; i < timelines.size(); ++i){
        poses.push_back(RewindPose::capture(timelines[i].player, ECHO_PALETTE[i % ECHO_PALETTE.size()], i + 1));
    }
}

void EchoPlayer::clear(){
    timelines.clear();
    interactionBounds.clear();
}

void EchoPlayer::resetSession(std::size_t maxEchoes, EchoOverflowPolicy policy){
    if (maxEchoes > MAX_ECHOES){
        throw std::invalid_argument("Echo limit exceeds capacity");
    }
    if (policy != EchoOverflowPolicy::RejectNew && policy != EchoOverflowPolicy::ReplaceOldest){
        throw std::invalid_argument("Invalid Echo overflow policy");
    }
    clear();
    echoLimit = maxEchoes;
    overflowPolicy = policy;
}

std::size_t EchoPlayer::getEchoLimit() const{
    return echoLimit;
}

EchoOverflowPolicy EchoPlayer::getOverflowPolicy() const{
    return overflowPolicy;
}

void EchoPlayer::setSpawnPosition(chrono::Vec2f position){
    spawnPosition = position;
}

// Timeline Management

bool EchoPlayer::start(const std::vector<InputFrame> &inputs){
    if (inputs.empty())
        return false;
    interactionBounds.clear();
    if (echoLimit == 0)
        return false;
    // Capacity and overflow behavior are independent level settings.
    if (timelines.size() >= echoLimit && overflowPolicy == EchoOverflowPolicy::RejectNew){
        restartPlayback();
        return false;
    }

    Timeline timeline;

    timeline.recording = inputs;
    timeline.playbackTick = 0;

    timelines.push_back(std::move(timeline));
    if (timelines.size() > echoLimit){
        timelines.erase(timelines.begin());
    }

    // Every rewind starts a synchronized replay.
    restartPlayback();
    return true;
}

void EchoPlayer::restartPlayback(){
    for (std::size_t i = 0; i < timelines.size(); ++i){
        Timeline &timeline = timelines[i];
        timeline.player.setSpawnPosition(spawnPosition);
        timeline.player.reset();
        timeline.playbackTick = 0;

        timeline.afterimages.clear();
        timeline.afterimageTimer = 0.0f;

        // Preserve legacy debug colors.
        if (i % 3 == 0){
            timeline.player.setColor(chrono::Color(160, 110, 255, 170));
        } else if (i % 3 == 1){
            timeline.player.setColor(chrono::Color(110, 165, 255, 155));
        } else{
            timeline.player.setColor(chrono::Color(215, 125, 255, 155));
        }
    }
}

void EchoPlayer::updateAfterimages(Timeline &timeline, float deltaTime){
    for (Afterimage &image : timeline.afterimages){
        image.age += deltaTime;
    }

    timeline.afterimages.erase(

        std::remove_if(

            timeline.afterimages.begin(),

            timeline.afterimages.end(),

            [](const Afterimage &image){ return image.age >= AFTERIMAGE_LIFETIME; }),

        timeline.afterimages.end());
}

void EchoPlayer::createAfterimage(Timeline &timeline){
    if (timeline.afterimages.size() >= MAX_AFTERIMAGES){
        timeline.afterimages.erase(timeline.afterimages.begin());
    }

    Afterimage image;

    image.bounds = timeline.player.getBounds();

    image.facing = timeline.player.getFacing();

    image.moving = timeline.player.isMoving();

    image.walkFrame = timeline.player.getWalkFrame();

    image.age = 0.0f;

    timeline.afterimages.push_back(image);
}

void EchoPlayer::update(float deltaTime, World &world){
    interactionBounds.clear();

    std::size_t actorSlot = 0;
    for (Timeline &timeline : timelines){
        ++actorSlot;

        updateAfterimages(timeline, deltaTime);

        if (timeline.playbackTick >= timeline.recording.size()){
            timeline.player.stopAnimation();

            timeline.afterimageTimer = 0.0f;

            continue;
        }

        const InputFrame &input = timeline.recording[timeline.playbackTick];

        timeline.player.update(

            deltaTime,

            input,

            world, true, actorSlot);

        if (timeline.player.isMoving()){
            timeline.afterimageTimer += deltaTime;

            if (timeline.afterimageTimer >= AFTERIMAGE_INTERVAL){
                timeline.afterimageTimer -= AFTERIMAGE_INTERVAL;

                createAfterimage(timeline);
            }
        } else{
            timeline.afterimageTimer = 0.0f;
        }

        if (input.interact){
            interactionBounds.push_back(timeline.player.getBounds());
        }

        ++timeline.playbackTick;
    }
}

// Status

bool EchoPlayer::isActive() const{
    return !timelines.empty();
}

bool EchoPlayer::isPlaybackFinished() const{
    if (timelines.empty()){
        return false;
    }

    for (const Timeline &timeline : timelines){
        if (timeline.playbackTick < timeline.recording.size()){
            return false;
        }
    }

    return true;
}

std::size_t EchoPlayer::getEchoCount() const{
    return timelines.size();
}

// Position and Collision

chrono::FloatRect EchoPlayer::getBounds() const{
    if (timelines.empty()){
        return chrono::FloatRect({0.0f, 0.0f}, {0.0f, 0.0f});
    }

    return timelines.back().player.getBounds();
}

std::vector<chrono::FloatRect> EchoPlayer::getAllBounds() const{
    std::vector<chrono::FloatRect> bounds;

    bounds.reserve(timelines.size());

    for (const Timeline &timeline : timelines){
        bounds.push_back(timeline.player.getBounds());
    }

    return bounds;
}

// Playback Progress

EchoPlayer::PlaybackState EchoPlayer::playbackAt(std::size_t index) const{
    const auto &t = timelines.at(index);
    return {index + 1, t.playbackTick, t.recording.size(), ECHO_PALETTE[index % ECHO_PALETTE.size()]};
}

std::size_t EchoPlayer::getPlaybackTick() const{
    if (timelines.empty()){
        return 0;
    }

    return timelines.back().playbackTick;
}

std::size_t EchoPlayer::getRecordingSize() const{
    if (timelines.empty()){
        return 0;
    }

    return timelines.back().recording.size();
}

const std::vector<chrono::FloatRect> &EchoPlayer::getInteractionBounds() const{
    return interactionBounds;
}

unsigned char EchoPlayer::Afterimage::alpha() const{
    const float lifeRatio = std::clamp(1.0f - age / AFTERIMAGE_LIFETIME, 0.0f, 1.0f);
    return static_cast<unsigned char>(AFTERIMAGE_ALPHA * lifeRatio);
}

void EchoPlayer::visitVisuals(const VisualVisitor &visitor) const{
    for (std::size_t i = 0; i < timelines.size(); ++i){
        const auto &timeline = timelines[i];
        visitor(timeline.player, timeline.afterimages, ECHO_PALETTE[i % ECHO_PALETTE.size()], i + 1);
    }
}
