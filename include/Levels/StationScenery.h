#pragma once
#include <array>
#include <vector>
#include <string_view>
#include "LevelData.h"

namespace chrono {
    struct StationFixture {
            std::string_view asset;
            int x, y, w, h;
    };

    // Silent Station only: decorative machinery occupies already blocked wall cells.
    // No generic chapter-wide furniture layout, no interaction or collision changes.
    inline constexpr std::array<StationFixture, 10> silentStationFixtures{
        {{"station_power_bay", 1, 1, 3, 5},
         {"station_storage_bay", 1, 11, 3, 6},
         {"station_archive_bay", 28, 12, 3, 5},
         {"facility_vent", 13, 1, 2, 2},
         {"facility_pipe", 15, 1, 2, 2},
         {"station_lamp", 5, 0, 3, 1},
         {"station_lamp", 17, 0, 3, 1},
         {"station_lamp", 25, 0, 3, 1},
         {"station_lamp", 14, 11, 3, 1},
         {"station_lamp", 23, 10, 3, 1}}};

    // Every level has a distinct authored installation plan. Shared components are
    // reused, but never the Silent Station bay composition.
    inline const std::vector<StationFixture> &chapterScenery(int chapter, int stage){
        static const std::vector<StationFixture> first{{"checkpoint_bay", 1, 1, 3, 5},
                                                       {"checkpoint_supply", 26, 14, 5, 3},
                                                       {"station_lamp", 5, 0, 3, 1},
                                                       {"station_lamp", 17, 0, 3, 1},
                                                       {"station_lamp", 26, 0, 3, 1}};
        static const std::vector<StationFixture> relay{{"relay_plant", 1, 11, 12, 6},
                                                       {"relay_distribution", 23, 1, 8, 4},
                                                       {"station_lamp", 7, 0, 3, 1},
                                                       {"station_lamp", 25, 10, 1, 1},
                                                       {"station_lamp", 15, 7, 3, 1}};
        static const std::vector<StationFixture> monitor{{"monitor_rack_bay", 18, 11, 3, 5},
                                                         {"monitor_utility", 27, 1, 4, 2},
                                                         {"station_lamp", 5, 0, 3, 1},
                                                         {"station_lamp", 19, 0, 3, 1},
                                                         {"station_lamp", 26, 8, 3, 1}};
        static const std::vector<StationFixture> dual{
            {"dual_security_bay", 1, 1, 9, 6}, {"dual_junction", 12, 11, 2, 3}, {"dual_junction", 17, 11, 2, 3},
            {"station_lamp", 4, 8, 3, 1},      {"station_lamp", 25, 8, 3, 1},   {"station_lamp", 25, 0, 3, 1}};
        static const std::vector<StationFixture> secret{{"sealed_records_bay", 26, 11, 5, 6},
                                                        {"sealed_utility_bay", 15, 1, 4, 6},
                                                        {"station_lamp", 4, 9, 3, 1},
                                                        {"station_lamp", 8, 2, 3, 1}};
        static const std::vector<StationFixture> empty;
        static const std::vector<StationFixture> uplink{{"ch02_relay_bay", 1, 1, 7, 5},
                                                        {"station_lamp", 15, 0, 3, 1}};
        static const std::vector<StationFixture> damaged{{"ch02_damage_bay", 24, 1, 7, 4},
                                                         {"station_lamp", 15, 0, 3, 1}};
        static const std::vector<StationFixture> voice{{"ch02_analysis_bay", 17, 5, 7, 6},
                                                       {"station_lamp", 5, 0, 3, 1}};
        static const std::vector<StationFixture> parallel{{"ch02_parallel_bay", 1, 1, 9, 5},
                                                          {"station_lamp", 15, 0, 3, 1}};
        static const std::vector<StationFixture> arrival{{"ch02_arrival_bay", 24, 1, 7, 5},
                                                         {"station_lamp", 5, 0, 3, 1}};
        static const std::vector<StationFixture> disconnect{{"ch02_isolation_bay", 17, 11, 5, 6},
                                                            {"station_lamp", 15, 0, 3, 1}};
        static const std::vector<StationFixture> experiment{{"ch02_experiment_bay", 24, 1, 7, 5},
                                                            {"station_lamp", 5, 0, 3, 1}};
        // Training uses flush wall lighting, not freestanding machinery rooms.
        // All fixtures occupy existing boundary cells; no decorative collision islands.
        static const std::vector<StationFixture> calibration{
            {"station_lamp", 5, 0, 3, 1},   {"station_lamp", 22, 0, 3, 1},  {"station_lamp", 5, 17, 3, 1},
            {"station_lamp", 22, 17, 3, 1}, {"facility_vent", 2, 0, 1, 1},  {"facility_vent", 29, 0, 1, 1},
            {"facility_vent", 2, 17, 1, 1}, {"facility_vent", 29, 17, 1, 1}};
        static const std::vector<StationFixture> ch3_budget{
            {"ch03_budget_bay", 22, 12, 9, 5}, {"station_lamp", 5, 0, 3, 1}, {"station_lamp", 17, 17, 3, 1}};
        static const std::vector<StationFixture> ch3_timing{
            {"ch03_timing_bay", 22, 5, 9, 6}, {"station_lamp", 5, 0, 3, 1}, {"station_lamp", 17, 17, 3, 1}};
        static const std::vector<StationFixture> ch3_trace{
            {"ch03_trace_bay", 22, 1, 9, 6}, {"station_lamp", 5, 0, 3, 1}, {"station_lamp", 17, 17, 3, 1}};
        static const std::vector<StationFixture> ch3_personnel{
            {"ch03_personnel_bay", 12, 14, 9, 3}, {"station_lamp", 5, 0, 3, 1}, {"station_lamp", 17, 17, 3, 1}};
        static const std::vector<StationFixture> ch3_residual{
            {"ch03_residual_bay", 16, 8, 5, 3}, {"station_lamp", 5, 0, 3, 1}, {"station_lamp", 17, 17, 3, 1}};
        static const std::vector<StationFixture> ch3_subject{
            {"ch03_subject_bay", 18, 7, 7, 3}, {"station_lamp", 5, 0, 3, 1}, {"station_lamp", 17, 17, 3, 1}};
        static const std::vector<StationFixture> h03_notes{
            {"ch03_private_bay", 21, 7, 5, 3}, {"station_lamp", 5, 0, 3, 1}, {"station_lamp", 17, 17, 3, 1}};
        static const std::vector<StationFixture> medical1{{"med_1_0", 6, 5, 4, 2}, {"med_1_1", 18, 7, 6, 3}};
        static const std::vector<StationFixture> medical2{{"med_2_0", 6, 8, 8, 4}, {"med_2_1", 20, 4, 8, 4}};
        static const std::vector<StationFixture> medical3{{"med_3_0", 8, 6, 6, 3}, {"med_3_1", 17, 6, 6, 3}};
        static const std::vector<StationFixture> medical4{{"med_4_0", 3, 11, 8, 4}, {"med_4_1", 18, 9, 6, 3}};
        static const std::vector<StationFixture> medical5{{"med_5_0", 7, 4, 6, 3}, {"med_5_1", 19, 6, 6, 3}};
        static const std::vector<StationFixture> medical6{{"med_6_0", 6, 6, 8, 4}, {"med_6_1", 16, 7, 8, 4}};
        static const std::vector<StationFixture> medical7{{"med_7_0", 7, 7, 6, 3}, {"med_7_1", 17, 6, 6, 3}};
        if (chapter == 4){
            switch (stage){
                case 1:
                    return medical1;
                case 2:
                    return medical2;
                case 3:
                    return medical3;
                case 4:
                    return medical4;
                case 5:
                    return medical5;
                case 6:
                    return medical6;
                default:
                    return empty;
            }
        }
        if (chapter == 10 && stage == 5)
            return medical7;
        if (chapter == 3){
            switch (stage){
                case 1:
                    return ch3_budget;
                case 2:
                    return ch3_timing;
                case 3:
                    return ch3_trace;
                case 4:
                    return ch3_personnel;
                case 5:
                    return ch3_residual;
                case 6:
                    return ch3_subject;
                default:
                    return empty;
            }
        }
        if (chapter == 10 && stage == 3)
            return h03_notes;
        if (chapter == 0 && stage >= 1 && stage <= 15)
            return calibration;
        if (chapter == 10 && stage == 2)
            return experiment;
        if (chapter == 2){
            switch (stage){
                case 1:
                    return uplink;
                case 2:
                    return damaged;
                case 3:
                    return voice;
                case 4:
                    return parallel;
                case 5:
                    return arrival;
                case 6:
                    return disconnect;
                default:
                    return empty;
            }
        }
        if (chapter == 10 && stage == 1)
            return secret;
        if (chapter != 1)
            return empty;
        switch (stage){
            case 1:
                return first;
            case 2:
                return relay;
            case 3:
                return monitor;
            case 4:
                return dual;
            default:
                return empty;
        }
    }

    inline std::string_view sectorBackdrop(int chapter, int stage, int operation = 0){
        if (chapter == 9 && stage == 3){
            constexpr std::string_view maps[] = {"sector_9_3_evac", "sector_9_3_custody",
                                                 "sector_9_3_isolation", "sector_9_3_transfer"};
            return operation >= 0 && operation < 4 ? maps[operation] : "";
        }
        if (chapter == 0){
            constexpr std::array<std::string_view, 15> layers{
                {"sector_0_1", "sector_0_2", "sector_0_3", "sector_0_4", "sector_0_5", "sector_0_6",
                 "sector_0_7", "sector_0_8", "sector_0_9", "sector_0_10", "sector_0_11", "sector_0_12",
                 "sector_0_13", "sector_0_14", "sector_0_15"}};
            if (stage >= 1 && stage <= int(layers.size()))
                return layers[stage - 1];
        }
        if (chapter == 1){
            constexpr std::array<std::string_view, 5> layers{
                {"sector_1_1", "sector_1_2", "sector_1_3", "sector_1_4", "sector_1_5"}};
            if (stage >= 1 && stage <= int(layers.size()))
                return layers[stage - 1];
        }
        if (chapter == 10 && stage == 1)
            return "sector_10_1";
        if (chapter == 2){
            constexpr std::array<std::string_view, 6> layers{
                {"sector_2_1", "sector_2_2", "sector_2_3", "sector_2_4", "sector_2_5", "sector_2_6"}};
            if (stage >= 1 && stage <= int(layers.size()))
                return layers[stage - 1];
        }
        if (chapter == 10 && stage == 2)
            return "sector_10_2";
        if (chapter == 3){
            constexpr std::array<std::string_view, 6> layers{
                {"sector_3_1", "sector_3_2", "sector_3_3", "sector_3_4", "sector_3_5", "sector_3_6"}};
            if (stage >= 1 && stage <= int(layers.size()))
                return layers[stage - 1];
        }
        if (chapter == 8 && stage == 1)
            return "sector_8_1";
        if (chapter == 8 && stage == 2)
            return "sector_8_2";
        if (chapter == 8 && stage == 3)
            return "sector_8_3";
        if (chapter == 8 && stage == 4)
            return "sector_8_4";
        if (chapter == 8 && stage == 5)
            return "sector_8_5";
        if (chapter == 8 && stage == 6)
            return "sector_8_6";
        if (chapter == 10 && stage == 8)
            return "sector_10_8";
        if (chapter == 10 && stage == 7)
            return "sector_10_7";
        if (chapter == 9 && stage == 1)
            return "sector_9_1";
        if (chapter == 9 && stage == 2)
            return "sector_9_2";
        if (chapter == 7 && stage == 1)
            return "sector_7_1";
        if (chapter == 7 && stage == 2)
            return "sector_7_2";
        if (chapter == 7 && stage == 3)
            return "sector_7_3";
        if (chapter == 7 && stage == 4)
            return "sector_7_4";
        if (chapter == 7 && stage == 5)
            return "sector_7_5";
        if (chapter == 7 && stage == 6)
            return "sector_7_6";
        if (chapter == 6 && stage == 1)
            return "sector_6_1";
        if (chapter == 6 && stage == 2)
            return "sector_6_2";
        if (chapter == 6 && stage == 3)
            return "sector_6_3";
        if (chapter == 6 && stage == 4)
            return "sector_6_4";
        if (chapter == 6 && stage == 5)
            return "sector_6_5";
        if (chapter == 6 && stage == 6)
            return "sector_6_6";
        if (chapter == 10 && stage == 6)
            return "sector_10_6";
        if (chapter == 5 && stage == 1)
            return "sector_5_1";
        if (chapter == 5 && stage == 2)
            return "sector_5_2";
        if (chapter == 5 && stage == 3)
            return "sector_5_3";
        if (chapter == 5 && stage == 4)
            return "sector_5_4";
        if (chapter == 5 && stage == 5)
            return "sector_5_5";
        if (chapter == 5 && stage == 6)
            return "sector_5_6";
        if (chapter == 10 && stage == 4)
            return "sector_10_4";
        if (chapter == 10 && stage == 3)
            return "sector_10_3";
        // End of authored sector layers
        return {};
    }

    inline std::string_view medicalBackdrop(int chapter, int stage){
        constexpr std::array<std::string_view, 6> layers{
            {"med_1_scene", "med_2_scene", "med_3_scene", "med_4_scene", "med_5_scene", "med_6_scene"}};
        if (chapter == 4 && stage >= 1 && stage <= 6)
            return layers[stage - 1];
        if (chapter == 10 && stage == 5)
            return "med_7_scene";
        return {};
    }

    // Chapter 3 has one authored background layer for each exact 32 x 18 map.
    // All interactive mechanisms and actors are still drawn by the live renderer.
    inline std::string_view chapterThreeBackdrop(int chapter, int stage){
        constexpr std::array<std::string_view, 6> layers{{"ch03_budget_scene", "ch03_timing_scene",
                                                          "ch03_trace_scene", "ch03_personnel_scene",
                                                          "ch03_residual_scene", "ch03_subject_scene"}};
        if (chapter == 3 && stage >= 1 && stage <= int(layers.size()))
            return layers[std::size_t(stage - 1)];
        if (chapter == 10 && stage == 3)
            return "ch03_private_scene";
        return {};
    }

    inline bool stationFixtureFits(const LevelData &level, const StationFixture &f){
        if (f.w <= 0 || f.h <= 0 || f.x < 0 || f.y < 0 || f.x + f.w > level.columns || f.y + f.h > level.rows)
            return false;
        for (int y = f.y; y < f.y + f.h; ++y)
            for (int x = f.x; x < f.x + f.w; ++x){
                bool wall = false;
                for (const auto &p : level.walls)
                    if (p.x == x && p.y == y){
                        wall = true;
                        break;
                    }
                if (!wall)
                    return false;
            }
        return true;
    }
}
