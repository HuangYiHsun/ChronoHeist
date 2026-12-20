#pragma once

#include "LevelData.h"

namespace LevelDefinitions {
    LevelData createLevelOne();
    LevelData createLevelTwo();
    LevelData createLevelThree();
    std::vector<LevelData> createTrainingCenter();
    std::vector<LevelData> createChapterOne();
    std::vector<LevelData> createChapterTwo();
    std::vector<LevelData> createChapterThree();
    std::vector<LevelData> createChapterFour();
    std::vector<LevelData> createChapterFive();
    std::vector<LevelData> createChapterSix();
    std::vector<LevelData> createChapterSeven();
    std::vector<LevelData> createChapterEight();
    std::vector<LevelData> createChapterNine();
    std::vector<LevelData> createLastOperations();
    LevelData createEpilogue();

    LevelData createMechanismSandbox();
    std::vector<LevelData> createTemporalLabs();
    std::vector<LevelData> createTimedRelayLabs();
    std::vector<LevelData> createLaserLabs();
    LevelData createAnalysisLab();
    LevelData createSequenceLab();
    LevelData createCrateLab();
    LevelData createMovingBarrierLab();
    LevelData createOneWayLab();
    LevelData createTemporalGateLab();
    LevelData createSignalLogicLab();
    LevelData createIntegratedLab();
    LevelData createRuntimeLab();

} // namespace LevelDefinitions
