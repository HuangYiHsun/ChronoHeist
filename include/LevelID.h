#pragma once

#include <string>
#include <tuple>

struct LevelID {
        int chapter = 0;
        int stage = 1;

        bool operator<(const LevelID &rhs) const{
            return std::tie(chapter, stage) < std::tie(rhs.chapter, rhs.stage);
        }

        std::string str() const{
            return std::to_string(chapter) + "-" + std::to_string(stage);
        }
};
