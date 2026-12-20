#pragma once
#include "Mechanisms/MechanismData.h"

class MovableCrate {
    public:
        MovableCrate(const MovableCrateData &data, chrono::FloatRect bounds)
            : id_(data.id), initial_(bounds), bounds_(bounds){}

        const MechanismID &id() const{
            return id_;
        }

        const chrono::FloatRect &bounds() const{
            return bounds_;
        }

        void reset(){
            bounds_ = initial_;
            pushed_ = false;
        }

        void beginTick(){
            pushed_ = false;
        }

        bool pushedThisTick() const{
            return pushed_;
        }

        void push(chrono::FloatRect next){
            bounds_ = next;
            pushed_ = true;
        }

    private:
        MechanismID id_;
        chrono::FloatRect initial_, bounds_;
        bool pushed_ = false;
};

class MovingBarrier {
    public:
        MovingBarrier(const MovingBarrierData &data, int tileSize);

        const MechanismID &id() const{
            return data_.id;
        }

        const MovingBarrierData &definition() const{
            return data_;
        }

        chrono::FloatRect bounds() const{
            return at(progress_);
        }

        chrono::FloatRect startBounds() const{
            return at(0);
        }

        chrono::FloatRect endBounds() const{
            return at(data_.travelTicks);
        }

        int progress() const{
            return progress_;
        }

        bool blocked() const{
            return blocked_;
        }

        bool moving() const{
            return moving_;
        }

        void reset(){
            progress_ = 0;
            direction_ = 1;
            blocked_ = moving_ = false;
        }

        int nextProgress(bool signal) const;
        chrono::FloatRect at(int tick) const;
        void advance(int next, bool blocked);

    private:
        MovingBarrierData data_;
        chrono::FloatRect start_;
        chrono::Vec2f displacement_;
        int progress_ = 0, direction_ = 1;
        bool blocked_ = false, moving_ = false;
};

// Feedback is presentation-only; permits() remains a pure collision query.
enum class PassageFeedback { Idle, Granted, Denied };

// Identity and movement determine passage; fixed-tick feedback never affects it.
class PassageGate {
    public:
        PassageGate(const PassageGateData &data, int tileSize);

        const MechanismID &id() const{
            return data_.id;
        }

        PassageKind kind() const{
            return data_.kind;
        }

        const chrono::FloatRect &bounds() const{
            return bounds_;
        }

        static constexpr int feedbackDuration = 18;

        PassageFeedback feedback() const{
            return feedback_;
        }

        int feedbackTicks() const{
            return feedbackTicks_;
        }

        void beginTick();
        void resetFeedback();
        void notePassage(bool granted);
        bool permits(const chrono::FloatRect &before, const chrono::FloatRect &after,
                     const chrono::FloatRect &sweptBounds, bool echoActor) const;

    private:
        PassageGateData data_;
        chrono::FloatRect bounds_;
        PassageFeedback feedback_ = PassageFeedback::Idle;
        int feedbackTicks_ = 0;
        bool deniedThisTick_ = false;
};
