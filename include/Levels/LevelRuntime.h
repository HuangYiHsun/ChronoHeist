#pragma once
#include "Core/Types.h"
#include "Mechanisms/LogicCondition.h"

#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <deque>
#include <utility>
#include <set>

// Declarative, renderer-independent level rules. Empty requirements are not valid.
enum class LevelConditionKind {
    Signal,
    PlayerRegion,
    Rewinds,
    EchoCount,
    LoopTicks,
    Objectives,
    AnalysisUsed,
    RetainedSignal
};
enum class LevelLifetime { Loop, Attempt };

struct LevelCondition {
        LevelConditionKind kind = LevelConditionKind::Signal;
        LogicCondition signal{};
        chrono::IntRect region{}; // Tiles; player center must be inside.
        std::size_t minimum = 0;

        static LevelCondition whenSignal(LogicCondition c){
            LevelCondition v;
            v.signal = std::move(c);
            return v;
        }

        static LevelCondition whenRegion(chrono::IntRect r){
            LevelCondition v;
            v.kind = LevelConditionKind::PlayerRegion;
            v.region = r;
            return v;
        }

        static LevelCondition retainedSignal(MechanismID id){
            LevelCondition v;
            v.kind = LevelConditionKind::RetainedSignal;
            v.signal = {LogicType::Direct, {{std::move(id), false}}};
            return v;
        }

        static LevelCondition atLeast(LevelConditionKind kind, std::size_t n){
            LevelCondition v;
            v.kind = kind;
            v.minimum = n;
            return v;
        }
};

struct LevelObjective {
        std::string id, text;
        std::vector<LevelCondition> requirements;
        bool markRegion = false;
};

struct LevelEvent {
        std::string id, text;
        std::vector<LevelCondition> requirements;
        LevelLifetime lifetime = LevelLifetime::Attempt;
};

struct LevelHint {
        std::string text;
        std::vector<LevelCondition> requirements;
};

struct LevelRuntimeData {
        std::vector<LevelObjective> objectives;
        std::vector<LevelEvent> events;
        std::vector<LevelHint> hints; // First matching rule wins.
        LevelLifetime objectiveLifetime = LevelLifetime::Loop;
};

struct LevelRuntimeSnapshot {
        const SignalTable &signals;
        chrono::Vec2f playerCenter;
        int tileSize;
        std::size_t rewinds, echoes, loopTicks;
        bool analysisUsed = false;
        const std::set<MechanismID> *retainedSignals = nullptr;
};

class LevelRuntime {
    public:
        void restart(const LevelRuntimeData &data){
            completed_ = 0;
            fired_.assign(data.events.size(), false);
            emitted_.clear();
            pending_.clear();
            remaining_ = 0;
            hint_.reset();
        }

        void rewind(const LevelRuntimeData &data){
            if (data.objectiveLifetime == LevelLifetime::Loop)
                completed_ = 0;
            for (std::size_t i = 0; i < fired_.size(); ++i)
                if (data.events[i].lifetime == LevelLifetime::Loop)
                    fired_[i] = false;
            // Never carry stale loop messages into a new recording. Attempt event IDs remain fired.
            pending_.clear();
            remaining_ = 0;
            emitted_.clear();
            hint_.reset();
        }

        void tick(const LevelRuntimeData &data, const LevelRuntimeSnapshot &s){
            emitted_.clear();
            if (remaining_ > 0 && --remaining_ == 0){
                pending_.pop_front();
                if (!pending_.empty())
                    remaining_ = 180;
            }
            if (completed_ < data.objectives.size() && matches(data.objectives[completed_].requirements, s))
                ++completed_;
            for (std::size_t i = 0; i < data.events.size(); ++i){
                const auto &e = data.events[i];
                if (!fired_[i] && matches(e.requirements, s)){
                    fired_[i] = true;
                    emitted_.push_back(e.id);
                    if (!e.text.empty()){
                        if (pending_.empty())
                            remaining_ = 180;
                        pending_.push_back(i);
                    }
                }
            }
            hint_.reset();
            for (std::size_t i = 0; i < data.hints.size(); ++i)
                if (matches(data.hints[i].requirements, s)){
                    hint_ = i;
                    break;
                }
        }

        std::size_t completed() const{
            return completed_;
        }

        bool ready(const LevelRuntimeData &data) const{
            return completed_ == data.objectives.size();
        }

        void clearEmitted(){
            emitted_.clear();
        }

        const std::vector<std::string> &emitted() const{
            return emitted_;
        } // Last completed simulation tick, not a persistent event log.

        std::optional<std::size_t> activeEvent() const{
            return pending_.empty() ? std::nullopt : std::optional<std::size_t>{pending_.front()};
        }

        std::optional<std::size_t> hint() const{
            return hint_;
        }

        int messageTicks() const{
            return remaining_;
        }

    private:
        bool matches(const std::vector<LevelCondition> &rules, const LevelRuntimeSnapshot &s) const{
            if (rules.empty())
                return false;
            for (const auto &c : rules){
                bool ok = false;
                switch (c.kind){
                    case LevelConditionKind::Signal:
                        ok = c.signal.evaluate(s.signals);
                        break;
                    case LevelConditionKind::PlayerRegion: {
                        const auto r = c.region;
                        const float t = float(s.tileSize);
                        ok = chrono::FloatRect{{r.position.x * t, r.position.y * t},
                                               {r.size.x * t, r.size.y * t}}
                                 .contains(s.playerCenter);
                        break;
                    }
                    case LevelConditionKind::Rewinds:
                        ok = s.rewinds >= c.minimum;
                        break;
                    case LevelConditionKind::EchoCount:
                        ok = s.echoes >= c.minimum;
                        break;
                    case LevelConditionKind::LoopTicks:
                        ok = s.loopTicks >= c.minimum;
                        break;
                    case LevelConditionKind::Objectives:
                        ok = completed_ >= c.minimum;
                        break;
                    case LevelConditionKind::AnalysisUsed:
                        ok = s.analysisUsed;
                        break;
                    case LevelConditionKind::RetainedSignal:
                        ok = s.retainedSignals && c.signal.inputs.size() == 1 &&
                             s.retainedSignals->count(c.signal.inputs[0].source) != 0;
                        break;
                }
                if (!ok)
                    return false;
            }
            return true;
        }

        std::size_t completed_ = 0;
        std::vector<bool> fired_;
        std::vector<std::string> emitted_;
        std::deque<std::size_t> pending_;
        int remaining_ = 0;
        std::optional<std::size_t> hint_;
};
