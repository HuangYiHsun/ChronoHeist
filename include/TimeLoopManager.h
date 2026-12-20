#pragma once

#include "InputFrame.h"
#include "Levels/LevelTemporalRules.h"

#include <cstddef>
#include <optional>
#include <vector>

class TimeLoopManager {
    public:
        static constexpr std::size_t MAX_TICKS = LevelTemporalRules::MAX_LOOP_TICKS;

        TimeLoopManager();

        void record(const InputFrame &input);
        bool finishLoop();
        bool canRewind() const;
        std::optional<int> getRemainingRewinds() const;

        void resetSession();
        // Start a new session with a validated per-level recording limit.
        void resetSession(std::size_t loopTicks, std::optional<int> maxRewinds = std::nullopt);
        std::size_t getLoopTickLimit() const;

        bool isLoopExpired() const;

        std::size_t getCurrentTickCount() const;
        std::size_t getLastRecordingSize() const;
        int getLoopNumber() const;

        const std::vector<InputFrame> &getLastRecording() const;

    private:
        std::vector<InputFrame> currentRecording;
        std::vector<InputFrame> lastRecording;

        std::size_t loopTickLimit = MAX_TICKS;
        int loopNumber = 1;
        std::optional<int> rewindLimit;
};
