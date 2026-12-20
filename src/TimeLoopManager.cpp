#include "TimeLoopManager.h"

#include <stdexcept>
#include <limits>

TimeLoopManager::TimeLoopManager(){
    currentRecording.reserve(MAX_TICKS);
    lastRecording.reserve(MAX_TICKS);
}

void TimeLoopManager::record(const InputFrame &input){
    if (currentRecording.size() >= loopTickLimit){
        return;
    }

    currentRecording.push_back(input);
}

bool TimeLoopManager::finishLoop(){
    if (currentRecording.empty() || !canRewind())
        return false;
    // Rotate preallocated buffers without allocating on every rewind.
    lastRecording.swap(currentRecording);
    currentRecording.clear();

    loopNumber++;
    return true;
}

std::optional<int> TimeLoopManager::getRemainingRewinds() const{
    if (!rewindLimit)
        return std::nullopt;
    return *rewindLimit - (loopNumber - 1);
}

bool TimeLoopManager::canRewind() const{
    const auto remaining = getRemainingRewinds();
    return loopNumber < std::numeric_limits<int>::max() && (!remaining || *remaining > 0);
}

void TimeLoopManager::resetSession(){
    currentRecording.clear();
    lastRecording.clear();

    loopNumber = 1;
}

void TimeLoopManager::resetSession(std::size_t loopTicks, std::optional<int> maxRewinds){
    if (loopTicks == 0 || loopTicks > MAX_TICKS){
        throw std::invalid_argument("Invalid loop tick limit");
    }
    if (maxRewinds && (*maxRewinds < 0 || *maxRewinds == std::numeric_limits<int>::max())){
        throw std::invalid_argument("Invalid rewind limit");
    }
    resetSession();
    loopTickLimit = loopTicks;
    rewindLimit = maxRewinds;
}

std::size_t TimeLoopManager::getLoopTickLimit() const{
    return loopTickLimit;
}

bool TimeLoopManager::isLoopExpired() const{
    return currentRecording.size() >= loopTickLimit;
}

std::size_t TimeLoopManager::getCurrentTickCount() const{
    return currentRecording.size();
}

std::size_t TimeLoopManager::getLastRecordingSize() const{
    return lastRecording.size();
}

int TimeLoopManager::getLoopNumber() const{
    return loopNumber;
}

const std::vector<InputFrame> &TimeLoopManager::getLastRecording() const{
    return lastRecording;
}
