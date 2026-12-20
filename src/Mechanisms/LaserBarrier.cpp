#include "Mechanisms/LaserBarrier.h"

#include <stdexcept>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstddef>

LaserBarrier::LaserBarrier(const LaserBarrierData &data, std::vector<chrono::FloatRect> bounds)
    : Mechanism(data.id), data_(data), bounds_(std::move(bounds)){
    if (!isValidLaserBarrierData(data_) || bounds_.size() != data_.tiles.size())
        throw std::invalid_argument("Invalid laser barrier: " + data.id);
    buildBeamSpans();
    reset();
}

void LaserBarrier::reset(){
    phase_ = data_.phaseOffsetTicks;
    enabled_ = true;
    transitionTicks_ = 10;
    controlInitialized_ = false;
}

void LaserBarrier::noteVisualTransition(bool wasActive){
    if (wasActive != isActive())
        transitionTicks_ = 0;
}

void LaserBarrier::setActive(bool enabled){
    const bool wasActive = isActive();
    enabled_ = enabled;
    if (controlInitialized_)
        noteVisualTransition(wasActive);
    else{
        transitionTicks_ = 10;
        controlInitialized_ = true;
    }
}

bool LaserBarrier::isActive() const{
    return enabled_ && (data_.mode == LaserMode::SignalControlled || phase_ < data_.activeTicks);
}

void LaserBarrier::advanceTick(){
    const bool wasActive = isActive();
    transitionTicks_ = std::min(10, transitionTicks_ + 1);
    if (data_.mode != LaserMode::SignalControlled)
        phase_ = (phase_ + 1) % (data_.activeTicks + data_.inactiveTicks);
    noteVisualTransition(wasActive);
}

int LaserBarrier::getTicksUntilPhaseChange() const{
    if (data_.mode == LaserMode::SignalControlled)
        return 0;
    return (phase_ < data_.activeTicks ? data_.activeTicks : data_.activeTicks + data_.inactiveTicks) - phase_;
}

bool LaserBarrier::intersectsActiveBeam(const chrono::FloatRect &bounds) const{
    if (!isActive())
        return false;
    for (const auto &area : bounds_)
        if (area.findIntersection(bounds))
            return true;
    return false;
}

bool LaserBarrier::isWarning() const{
    // Only scheduled activation can be predicted; an external bypass suppresses warnings.
    return enabled_ && data_.mode != LaserMode::SignalControlled && !isActive() &&
           getTicksUntilPhaseChange() <= 30;
}

// Merge only contiguous tiles on the same axis. Never draw over a gap or
// outside the collision footprint, including non-rectangular configurations.
void LaserBarrier::buildBeamSpans(){
    auto remaining = bounds_;
    std::sort(remaining.begin(), remaining.end(), [](const auto &a, const auto &b){
        return a.position.y == b.position.y ? a.position.x < b.position.x : a.position.y < b.position.y;
    });
    while (!remaining.empty()){
        const auto first = remaining.front();
        auto run = [&](bool vertical){
            std::vector<std::size_t> indices{0};
            auto end = first;
            while (true){
                const auto next =
                    end.position + (vertical ? chrono::Vec2f{0.f, end.size.y} : chrono::Vec2f{end.size.x, 0.f});
                auto it = std::find_if(remaining.begin(), remaining.end(), [&](const auto &r){
                    return r.position.x == next.x && r.position.y == next.y && r.size.x == first.size.x &&
                           r.size.y == first.size.y;
                });
                if (it == remaining.end() || (vertical ? end.size.y : end.size.x) <= 0.f)
                    break;
                indices.push_back(static_cast<std::size_t>(it - remaining.begin()));
                end = *it;
            }
            return indices;
        };
        const auto v = run(true), h = run(false);
        const bool vertical = v.size() >= h.size();
        auto used = vertical ? v : h;
        auto area = first;
        if (vertical)
            area.size.y *= static_cast<float>(used.size());
        else
            area.size.x *= static_cast<float>(used.size());
        spans_.push_back({area, vertical});
        std::sort(used.rbegin(), used.rend());
        for (auto i : used)
            remaining.erase(remaining.begin() + static_cast<std::ptrdiff_t>(i));
    }
}
