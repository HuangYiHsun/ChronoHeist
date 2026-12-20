#include "Audio/AudioEvents.h"
#include "Mechanisms/PressurePlate.h"
#include "Mechanisms/Switch.h"
#include "Mechanisms/TimedSwitch.h"
#include "Mechanisms/LaserBarrier.h"
#include "Mechanisms/Door.h"

#include <cmath>
#include <algorithm>
#include "Mechanisms/SequenceLock.h"

namespace chrono::audio {
    using State = GameplaySession::State;

    void AudioEvents::emit(Cue kind, std::string source, bool active, bool ui){
        // Snapshots compare unique device IDs. Consecutive polls have no new edges.
        pending_.push_back({kind, std::move(source), active, attempt_, loop_, tick_, ui ? action_ : 0});
    }

    std::vector<Event> AudioEvents::take(){
        std::vector<Event> result;
        result.swap(pending_);
        return result;
    }

    void AudioEvents::enter(const GameplaySession &s){
        ++attempt_;
        loop_ = s.timeline().getLoopNumber();
        tick_ = s.simulationTicks();
        pending_.clear();
        snapshot(s, true);
    }

    void AudioEvents::snapshot(const GameplaySession &s, bool baseline){
        if (baseline)
            actors_.clear();
        auto walk = [&](const Player &player, const std::string &name, Cue kind){
            const auto pos = player.getPosition();
            auto &a = actors_.try_emplace(name, Walker{pos}).first->second;
            a.distance += std::hypot(pos.x - a.position.x, pos.y - a.position.y);
            a.position = pos;
            if (a.distance >= 48.f){
                emit(kind, name);
                a.distance = std::fmod(a.distance, 48.f);
            }
        };
        walk(s.player(), "player", Cue::Step);
        s.echo().visitVisuals([&](const Player &p, const auto &, auto, std::size_t slot){
            walk(p, std::to_string(slot), Cue::EchoStep);
        });
        // A distant transition updates the baseline but never reveals a remote puzzle.
        const auto body = s.player().getBounds();
        auto nearby = [&](const FloatRect &r){
            const auto p = body.position + body.size * .5f;
            float x = std::max(0.f, std::abs(p.x - r.position.x - r.size.x * .5f) - r.size.x * .5f);
            float y = std::max(0.f, std::abs(p.y - r.position.y - r.size.y * .5f) - r.size.y * .5f);
            return x * x + y * y <= 64.f * s.world().getTileSize() * s.world().getTileSize();
        };
        bool audible = true;
        auto signal = [&](Cue cue, const std::string &id, bool active){
            auto [it, fresh] = previous_.try_emplace({cue, id}, active);
            if (!fresh && it->second != active){
                it->second = active;
                if (!baseline && (audible || (!active && (cue == Cue::Cargo || cue == Cue::Barrier))))
                    emit(cue, id, active);
            }
        };
        if (baseline)
            previous_.clear();
        for (std::size_t i = 0; i < s.echo().getEchoCount(); ++i)
            signal(Cue::EchoHold, std::to_string(i + 1), s.echo().playbackAt(i).holding());
        s.world().getMechanismManager().visitObjects([&](const GameObject &object){
            const auto &id = object.getID();
            if (auto d = dynamic_cast<const Door *>(&object)){
                audible = std::any_of(d->getBounds().begin(), d->getBounds().end(), nearby);
                signal(Cue::Door, id, d->isOpen());
                const auto v = s.world().getMechanismManager().getVisualState(id);
                signal(Cue::Safety, id, v && d->isOpen() && !v->requestedActive);
            } else if (auto l = dynamic_cast<const LaserBarrier *>(&object)){
                audible = std::any_of(l->getBounds().begin(), l->getBounds().end(), nearby);
                signal(Cue::Laser, id, l->isActive());
            } else if (auto p = dynamic_cast<const PressurePlate *>(&object)){
                audible = nearby(p->getBounds());
                signal(Cue::Plate, id, p->isActive());
            } else if (auto sw = dynamic_cast<const Switch *>(&object)){
                audible = nearby(sw->getBounds());
                signal(Cue::Switch, id, sw->isActive());
            } else if (auto ts = dynamic_cast<const TimedSwitch *>(&object)){
                audible = nearby(ts->getBounds());
                signal(Cue::Timed, id, ts->isActive());
            } else if (auto seq = dynamic_cast<const SequenceLock *>(&object)){
                audible = nearby(seq->getBounds());
                signal(Cue::Relay, id, seq->isActive());
                signal(Cue::Denied, id, seq->hasError());
            }
        });
        audible = true;
        const auto &objectives = s.level().runtime.objectives;
        for (std::size_t i = 0; i < objectives.size(); ++i)
            if (objectives[i].id.rfind("restore_", 0) == 0)
                signal(Cue::Power, objectives[i].id, s.extractionObjectiveComplete(i));
        if (!s.untimed())
            signal(Cue::Warning, "timer",
                   s.timeline().getCurrentTickCount() + 180 >= s.timeline().getLoopTickLimit());
        for (const auto &gate : s.world().getPassageGates()){
            audible = nearby(gate.bounds());
            signal(Cue::Granted, gate.id(), gate.feedback() == PassageFeedback::Granted);
            signal(Cue::Denied, gate.id(), gate.feedback() == PassageFeedback::Denied);
        }
        // World::advanceTick clears the physics push lock before presentation.
        if (baseline)
            cratePositions_.clear();
        for (const auto &box : s.world().getCrates()){
            const auto position = box.bounds().position;
            auto &last = cratePositions_.try_emplace(box.id(), position).first->second;
            audible = nearby(box.bounds());
            signal(Cue::Cargo, box.id(), !(last == position) && audible);
            last = position;
        }
        for (const auto &b : s.world().getMovingBarriers()){
            audible = nearby(b.bounds());
            signal(Cue::Barrier, b.id(), b.moving() && audible);
            signal(Cue::Blocked, b.id(), b.blocked());
        }
        if (!baseline)
            for (const auto &id : s.recoveredIntel())
                if (!intel_.count(id))
                    emit(Cue::Intel, id);
        intel_ = s.recoveredIntel();
        if (!baseline && s.state() != state_ && s.state() != State::Playing)
            emit(s.state() == State::Victory        ? Cue::Victory
                 : s.state() == State::LaserFailure ? Cue::LaserFailure
                                                    : Cue::Timeout,
                 "session");
        state_ = s.state();
    }

    void AudioEvents::observe(const GameplaySession &s, bool requested){
        const auto loop = std::uint64_t(s.timeline().getLoopNumber());
        if (!attempt_ || loop < loop_ || s.simulationTicks() < tick_){
            enter(s);
            return;
        }
        if (loop != loop_){
            loop_ = loop;
            tick_ = s.simulationTicks();
            snapshot(s, true); // Reset positions and contacts without spurious OFF or step events.
            emit(requested ? Cue::Rewind : Cue::AutoRewind, "session");
            if (s.notice() == GameplaySession::RewindNotice::Capacity ||
                s.notice() == GameplaySession::RewindNotice::Disabled)
                emit(Cue::Capacity, "session");
            if (s.notice() == GameplaySession::RewindNotice::Created ||
                s.notice() == GameplaySession::RewindNotice::Replaced)
                emit(s.notice() == GameplaySession::RewindNotice::Replaced ? Cue::Replace : Cue::EchoCreated,
                     std::to_string(s.echo().getEchoCount()));
            return;
        }
        if (tick_ == s.simulationTicks() && state_ == s.state())
            return;
        tick_ = s.simulationTicks();
        if (requested && s.notice() == GameplaySession::RewindNotice::Locked)
            emit(Cue::RewindDenied, "session");
        snapshot(s, false);
    }

    void AudioEvents::presentation(int page, int focus, bool frozen, const std::string &scan,
                                   const std::string &scene){
        ++action_;
        if (page_ < 0 && !scene.empty())
            emit(Cue::Channel, scene, true, true);
        if (page_ >= 0){
            if (page != page_)
                emit(Cue::Page, std::to_string(page), true, true);
            else if (focus != focus_)
                emit(Cue::Focus, std::to_string(focus), true, true);
            if (frozen_ != frozen && page == page_)
                emit(Cue::Freeze, "analysis", frozen, true);
            auto transition = [&](Cue cue, const std::string &old, const std::string &next){
                if (old == next)
                    return;
                if (!old.empty())
                    emit(cue, old, false, true);
                if (!next.empty())
                    emit(cue, next, true, true);
            };
            transition(Cue::Scan, scan_, scan);
            transition(Cue::Channel, scene_, scene);
        }
        page_ = page;
        focus_ = focus;
        frozen_ = frozen;
        scan_ = scan;
        scene_ = scene;
    }
}
