#pragma once
#include <array>
#include <filesystem>

struct PersonalSettings {
        std::array<int, 4> volume{100, 80, 100, 70}; // master, music, effects, ambience
        bool reducedRewind = false;
};
enum class DisplayMode { Windowed, Fullscreen, Borderless };

struct DisplaySettings {
        DisplayMode mode = DisplayMode::Windowed;
        bool vsync = false; // preserve the original 60 FPS cap by default
};

class SettingsManager {
    public:
        explicit SettingsManager(const std::filesystem::path &legacyProgress, bool persistent = true);
        void switchProfile(const std::filesystem::path &progress);

        const PersonalSettings &personal() const{
            return personal_;
        }

        const DisplaySettings &display() const{
            return display_;
        }

        bool setPersonal(const PersonalSettings &value);
        bool setDisplay(const DisplaySettings &value);

    private:
        std::filesystem::path globalPath_, personalPath_;
        bool persistent_;
        PersonalSettings personal_;
        DisplaySettings display_;
};
