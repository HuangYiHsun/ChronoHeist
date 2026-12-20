#include "SaveManager.h"

#include <fstream>
#include <iostream>
#include <stdexcept>

namespace fs = std::filesystem;

namespace {
    bool readID(std::istream &in, LevelID &id){
        return bool(in >> id.chapter >> id.stage) && id.chapter >= 0 && id.stage > 0;
    }

    bool readSave(const fs::path &path, SaveData &data, int *loadedVersion = nullptr){
        std::ifstream in(path);

        std::string tag;
        int version;
        int hasLast;

        if (!(in >> tag >> version) || tag != "VERSION" || (version != 1 && version != 2)){
            return false;
        }

        if (!(in >> tag >> hasLast) || tag != "LAST" || (hasLast != 0 && hasLast != 1)){
            return false;
        }

        SaveData next;

        if (hasLast){
            LevelID id;

            if (!readID(in, id)){
                return false;
            }

            next.lastPlayed = id;
        }

        auto readSet = [&](const char *name, std::set<LevelID> &ids){
            int n;

            if (!(in >> tag >> n) || tag != name || n < 0 || n > 100000){
                return false;
            }

            for (int i = 0; i < n; ++i){
                LevelID id;

                if (!readID(in, id)){
                    return false;
                }

                ids.insert(id);
            }

            return true;
        };

        if (!readSet("UNLOCKED", next.unlocked) || !readSet("COMPLETED", next.completed)){
            return false;
        }

        if (version == 2){
            auto readOptional = [&](const char *name, std::optional<LevelID> &target){
                int present;
                if (!(in >> tag >> present) || tag != name || (present != 0 && present != 1))
                    return false;
                if (present){
                    LevelID id;
                    if (!readID(in, id))
                        return false;
                    target = id;
                }
                return true;
            };
            if (!readOptional("PENDING", next.pendingMission) || !readOptional("TRAINING", next.nextTraining))
                return false;
        }
        if (in >> tag){
            return false;
        }

        if (!in.eof()){
            return false;
        }

        data = std::move(next);
        if (loadedVersion)
            *loadedVersion = version;

        return true;
    }

} // namespace

bool SaveManager::hasValidSave() const{
    SaveData data;
    auto bak = path_;
    bak += ".bak";
    return readSave(path_, data) || readSave(bak, data);
}

SaveData SaveManager::load() const{
    SaveData data;

    if (readSave(path_, data)){
        return data;
    }

    auto bak = path_;
    bak += ".bak";

    if (readSave(bak, data)){
        std::cerr << "Recovered backup save.\n";
        return data;
    }

    std::error_code ec;

    if (fs::exists(path_, ec) || fs::exists(bak, ec)){
        std::cerr << "Invalid save; starting with default progress.\n";
    }

    return {};
}

bool SaveManager::save(const SaveData &data) const{
    std::error_code ec;

    auto fail = [] {
        std::cerr << "Could not save progress.\n";
        return false;
    };

    if (!path_.parent_path().empty()){
        fs::create_directories(path_.parent_path(), ec);
    }

    if (ec){
        return fail();
    }

    auto tmp = path_;
    tmp += ".tmp";

    auto bak = path_;
    bak += ".bak";

    // Keep a separate copy of the last V1 source before rotating normal backups.
    // This is archival only: loading must never resurrect it after New Game.
    SaveData legacy;
    int version = 0;
    fs::path source = path_;
    if (!readSave(source, legacy, &version)){
        source = bak;
        version = 0;
        readSave(source, legacy, &version);
    }
    if (version == 1){
        auto archive = path_;
        archive += ".v1.bak";
        if (!fs::exists(archive, ec)){
            if (ec)
                return fail();
            auto staged = archive;
            staged += ".tmp";
            fs::copy_file(source, staged, fs::copy_options::overwrite_existing, ec);
            if (ec)
                return fail();
            fs::rename(staged, archive, ec);
            if (ec)
                return fail();
        } else if (ec || !fs::is_regular_file(archive, ec) || ec)
            return fail();
    }

    std::ofstream out(tmp, std::ios::trunc);

    out << "VERSION 2\nLAST " << (data.lastPlayed ? 1 : 0);

    if (data.lastPlayed){
        out << ' ' << data.lastPlayed->chapter << ' ' << data.lastPlayed->stage;
    }

    out << '\n';

    auto writeSet = [&](const char *name, const std::set<LevelID> &ids){
        out << name << ' ' << ids.size() << '\n';

        for (const auto &id : ids){
            out << id.chapter << ' ' << id.stage << '\n';
        }
    };

    writeSet("UNLOCKED", data.unlocked);
    writeSet("COMPLETED", data.completed);
    auto writeOptional = [&](const char *name, const std::optional<LevelID> &id){
        out << name << ' ' << (id ? 1 : 0);
        if (id)
            out << ' ' << id->chapter << ' ' << id->stage;
        out << '\n';
    };
    writeOptional("PENDING", data.pendingMission);
    writeOptional("TRAINING", data.nextTraining);

    out.close();

    if (!out){
        return fail();
    }

    // Preserve the previous valid save.
    SaveData old;

    if (readSave(path_, old)){
        fs::rename(path_, bak, ec);

        if (ec){
            return fail();
        }
    } else{
        if (fs::exists(path_, ec) && !fs::is_regular_file(path_, ec))
            return fail();
        if (ec)
            return fail();
        if (fs::exists(path_, ec) && !std::ifstream(path_))
            return fail();
        if (ec)
            return fail();
    }

    fs::rename(tmp, path_, ec);

    if (ec){
        return fail();
    }

    return true;
}

// A checkout keeps its historical root/save location regardless of launch directory.
// A packaged executable uses its adjacent save directory.
std::filesystem::path SaveManager::resolveRuntimePath(const std::filesystem::path &exeDir,
                                                      const std::filesystem::path &launchDir, bool developer){
    namespace fs = std::filesystem;
    auto root = exeDir;
    for (auto p = exeDir; !p.empty(); p = p.parent_path()){
        if (fs::exists(p / "CMakeLists.txt") &&
            (fs::exists(p / "include" / "Game.h") ||
             fs::exists(p / "include" / "Gameplay" / "GameplaySession.h"))){
            root = p;
            break;
        }
        if (p == p.parent_path())
            break;
    }
    auto target = root / "save" / "progress.dat";
    if (developer)
        return target;
    auto backup = target;
    backup += ".bak";
    if (fs::exists(target) || fs::exists(backup))
        return target;
    for (const auto &old : {exeDir / "save" / "progress.dat", launchDir / "save" / "progress.dat"}){
        if (old.lexically_normal() == target.lexically_normal())
            continue;
        SaveManager legacy(old);
        if (!legacy.hasValidSave())
            continue;
        if (!SaveManager(target).save(legacy.load())){
            std::cerr << "Save migration failed; legacy progress retained.\n";
            // Do not start a fresh session that might overwrite existing progress.
            throw std::runtime_error("Unable to migrate save to " + target.string());
        }
        std::cout << "Migrated progress from " << old.string() << '\n';
        break;
    }
    return target;
}
