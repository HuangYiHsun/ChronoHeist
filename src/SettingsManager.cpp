#include "SettingsManager.h"

#include <algorithm>
#include <fstream>
#include <string>
#include <system_error>
namespace fs = std::filesystem;

namespace {
    bool valid(const PersonalSettings &s){
        return std::all_of(s.volume.begin(), s.volume.end(), [](int v){ return v >= 0 && v <= 100; });
    }

    bool valid(const DisplaySettings &s){
        const auto m = static_cast<int>(s.mode);
        return m >= 0 && m <= 2;
    }

    bool read(const fs::path &path, PersonalSettings &out){
        std::ifstream in(path);
        std::string tag, extra;
        int version = 0, reduced = -1;
        PersonalSettings s;
        if (!(in >> tag >> version) || tag != "PERSONAL" || version != 1)
            return false;
        for (auto &v : s.volume)
            if (!(in >> v))
                return false;
        if (!(in >> reduced) || reduced < 0 || reduced > 1 || !valid(s) || (in >> extra) || !in.eof())
            return false;
        s.reducedRewind = reduced != 0;
        out = s;
        return true;
    }

    bool read(const fs::path &path, DisplaySettings &out){
        std::ifstream in(path);
        std::string tag, extra;
        int version = 0, mode = -1, vsync = -1;
        if (!(in >> tag >> version >> mode >> vsync) || tag != "DISPLAY" || version != 1 || mode < 0 ||
            mode > 2 || vsync < 0 || vsync > 1 || (in >> extra) || !in.eof())
            return false;
        out = {static_cast<DisplayMode>(mode), vsync != 0};
        return true;
    }

    template<class T> T load(const fs::path &path){
        T value;
        if (read(path, value))
            return value;
        auto bak = path;
        bak += ".bak";
        read(bak, value);
        return value;
    }

    void serialize(std::ostream &out, const PersonalSettings &s){
        out << "PERSONAL 1";
        for (int v : s.volume)
            out << ' ' << v;
        out << ' ' << s.reducedRewind << '\n';
    }

    void serialize(std::ostream &out, const DisplaySettings &s){
        out << "DISPLAY 1 " << static_cast<int>(s.mode) << ' ' << s.vsync << '\n';
    }

    template<class T> bool write(const fs::path &path, const T &value){
        std::error_code ec;
        if (!path.parent_path().empty())
            fs::create_directories(path.parent_path(), ec);
        if (ec)
            return false;
        auto tmp = path;
        tmp += ".tmp";
        auto bak = path;
        bak += ".bak";
        std::ofstream out(tmp, std::ios::trunc);
        serialize(out, value);
        out.close();
        if (!out)
            return false;
        T old;
        if (read(path, old)){
            fs::rename(path, bak, ec);
            if (ec)
                return false;
        } else{
            // Never remove a directory or other non-regular obstruction.
            if (fs::exists(path, ec) && !fs::is_regular_file(path, ec))
                return false;
            if (ec)
                return false;
            if (fs::exists(path, ec) && !std::ifstream(path))
                return false;
            if (ec)
                return false;
        }
        fs::rename(tmp, path, ec);
        if (!ec)
            return true;
        // A valid backup remains recoverable even if replacement fails.
        return false;
    }
}

SettingsManager::SettingsManager(const fs::path &legacyProgress, bool persistent)
    : globalPath_(legacyProgress.parent_path() / "global_settings.dat"), persistent_(persistent){
    if (persistent_)
        display_ = load<DisplaySettings>(globalPath_);
    switchProfile(legacyProgress);
}

void SettingsManager::switchProfile(const fs::path &progress){
    personalPath_ = progress.parent_path() / "settings.dat";
    personal_ = persistent_ ? load<PersonalSettings>(personalPath_) : PersonalSettings{};
}

bool SettingsManager::setPersonal(const PersonalSettings &value){
    if (!valid(value) || (persistent_ && !write(personalPath_, value)))
        return false;
    personal_ = value;
    return true;
}

bool SettingsManager::setDisplay(const DisplaySettings &value){
    if (!valid(value) || (persistent_ && !write(globalPath_, value)))
        return false;
    display_ = value;
    return true;
}
