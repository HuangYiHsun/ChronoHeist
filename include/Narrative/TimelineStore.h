#pragma once
#include "Narrative/StoryState.h"
#include "SaveManager.h"
#include "Gameplay/AttemptStats.h"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <vector>
#include <type_traits>

namespace chrono {
    // Snapshot includes campaign progress; attempt-local evidence is never copied.
    struct TimelineSnapshot {
            StoryState story;
            SaveData progress;
            std::set<std::string> intel, intelRead;
    };

    // Internal completion receipt. Never expose it as a branch point.
    inline bool finaleReceipt(const std::string &id){
        return id.rfind("victory93-", 0) == 0;
    }

    struct TimelineCheckpoint {
            std::string id;
            TimelineSnapshot snapshot;
    };

    struct TimelineRecord {
            TimelineSnapshot current;
            std::vector<TimelineCheckpoint> checkpoints;
            std::string name;
    };

    class TimelineStore {
        public:
            std::vector<TimelineRecord> timelines{1};
            std::size_t active = 0;
            EndingCollection endings;
            std::set<std::string> archiveRead, permanentRecords;
            bool epilogueCleared = false;

            static bool validName(const std::string &n){
                return !n.empty() && n.size() <= 24 &&
                       n.find_first_not_of(
                           "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") ==
                           std::string::npos;
            }

            std::set<GameplayAward> gameplayAwards;

            bool checkpoint(const std::string &id){
                if (id.empty() || id.size() > 80 ||
                    id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.") !=
                        std::string::npos ||
                    active >= timelines.size())
                    return false;
                auto &t = timelines[active];
                for (const auto &c : t.checkpoints)
                    if (c.id == id)
                        return false;
                if (t.checkpoints.size() >= 128)
                    return false;
                auto snap = t.current;
                snap.story.leaveAttempt();
                t.checkpoints.push_back({id, std::move(snap)});
                return true;
            }

            bool fork(const std::string &id){
                if (finaleReceipt(id) || active >= timelines.size() || timelines.size() >= 128)
                    return false;
                const auto &source = timelines[active];
                for (std::size_t i = 0; i < source.checkpoints.size(); ++i)
                    if (source.checkpoints[i].id == id){
                        TimelineRecord branch{source.checkpoints[i].snapshot,
                                              {source.checkpoints.begin(), source.checkpoints.begin() + i + 1},
                                              {}};
                        timelines.push_back(std::move(branch));
                        active = timelines.size() - 1;
                        return true;
                    }
                return false;
            }

            bool activate(std::size_t index){
                if (index >= timelines.size())
                    return false;
                active = index;
                return true;
            }

            bool save(const std::filesystem::path &path) const;
            static std::optional<TimelineStore> load(const std::filesystem::path &path);
            bool write(std::ostream &out) const;
            static std::optional<TimelineStore> read(std::istream &in);
    };
}

namespace chrono {
    inline bool TimelineStore::write(std::ostream &out) const{
        if (timelines.empty() || timelines.size() > 128 || active >= timelines.size())
            return false;
        out << "TIMELINES 5 " << active << ' ' << timelines.size() << ' ' << endings.endings_.size();
        for (auto e : endings.endings_)
            out << ' ' << int(e);
        out << '\n';
        auto snapshot = [&](const TimelineSnapshot &s){
            const auto &st = s.story;
            out << st.decisions_.size();
            for (auto d : st.decisions_)
                out << ' ' << int(d.first) << ' ' << int(d.second);
            out << '\n';
            auto ints = [&](const auto &set){
                out << set.size();
                for (auto v : set)
                    out << ' ' << int(v);
                out << '\n';
            };
            ints(st.discovered_);
            ints(st.secrets_);
            ints(st.evidence_);
            out << (st.resolvedEnding_ ? int(*st.resolvedEnding_) : -1) << ' '
                << (st.completedEnding_ ? int(*st.completedEnding_) : -1) << '\n';
            auto ids = [&](const auto &set){
                out << set.size();
                for (auto id : set)
                    out << ' ' << id.chapter << ' ' << id.stage;
                out << '\n';
            };
            ids(s.progress.unlocked);
            ids(s.progress.completed);
            auto opt = [&](const auto &id){
                out << (id ? 1 : 0);
                if (id)
                    out << ' ' << id->chapter << ' ' << id->stage;
                out << '\n';
            };
            opt(s.progress.lastPlayed);
            opt(s.progress.pendingMission);
            opt(s.progress.nextTraining);
            for (const auto *records : {&s.intel, &s.intelRead}){
                out << records->size();
                for (const auto &id : *records)
                    out << ' ' << id;
                out << '\n';
            }
        };
        for (const auto &t : timelines){
            if (t.checkpoints.size() > 128)
                return false;
            snapshot(t.current);
            out << t.checkpoints.size() << '\n';
            for (const auto &c : t.checkpoints){
                out << c.id << '\n';
                snapshot(c.snapshot);
            }
        }
        if (archiveRead.size() > 1024)
            return false;
        out << archiveRead.size() << '\n';
        for (const auto &id : archiveRead){
            if (id.empty() || id.size() > 80 ||
                id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.") !=
                    std::string::npos)
                return false;
            out << id << '\n';
        }
        out << gameplayAwards.size();
        for (auto award : gameplayAwards)
            out << ' ' << int(award);
        out << '\n';
        out << permanentRecords.size();
        for (const auto &id : permanentRecords)
            out << ' ' << id;
        out << '\n';
        out << epilogueCleared << '\n';
        for (const auto &t : timelines){
            if (!t.name.empty() && !validName(t.name))
                return false;
            out << std::quoted(t.name) << '\n';
        }
        return bool(out);
    }

    inline std::optional<TimelineStore> TimelineStore::read(std::istream &in){
        TimelineStore result;
        result.timelines.clear();
        std::string magic;
        int version;
        std::size_t count, n;
        if (!(in >> magic >> version >> result.active >> count >> n) || magic != "TIMELINES" ||
            (version < 1 || version > 5) || count == 0 || count > 128 || result.active >= count || n > 4)
            return {};
        for (std::size_t i = 0; i < n; ++i){
            int e;
            if (!(in >> e) || e < 0 || e > 3 || !result.endings.endings_.insert(Ending(e)).second)
                return {};
        }
        auto snapshot = [&](TimelineSnapshot &s){
            auto &st = s.story;
            std::size_t k;
            int a, b;
            if (!(in >> k) || k > 3)
                return false;
            for (std::size_t i = 0; i < k; ++i){
                if (!(in >> a >> b) || a < 0 || a > 2 || b < 0 || b > 5 || st.decision(StoryDecision(a)) ||
                    !st.select(StoryDecision(a), StoryOption(b)))
                    return false;
            }
            auto ints = [&](auto &set, int lo, int hi){
                std::size_t m;
                int v;
                if (!(in >> m) || m > std::size_t(hi - lo + 1))
                    return false;
                for (std::size_t i = 0; i < m; ++i){
                    if (!(in >> v) || v < lo || v > hi ||
                        !set.insert(static_cast<typename std::decay_t<decltype(set)>::value_type>(v)).second)
                        return false;
                }
                return true;
            };
            if (!ints(st.discovered_, 1, 7) || !ints(st.secrets_, 1, 7) || !ints(st.evidence_, 0, 3))
                return false;
            for (int id : st.secrets_)
                if (!st.secretDiscovered(id))
                    return false;
            const int sources[] = {2, 4, 5, 6};
            for (auto e : st.evidence_)
                if (!st.secretCompleted(sources[int(e)]))
                    return false;
            if (st.secretDiscovered(7) && !st.coreEvidence())
                return false;
            if (!(in >> a >> b) || a < -1 || a > 3 || b < -1 || b > 3 || (b != -1 && a != b))
                return false;
            if (a != -1){
                auto action = st.decision(StoryDecision::Finale);
                if (!action || !st.endingAvailable(Ending(a)) ||
                    ((*action == StoryOption::ShutdownCore) != (a == 0 || a == 3)))
                    return false;
                st.resolvedEnding_ = Ending(a);
            }
            if (b != -1)
                st.completedEnding_ = Ending(b);
            auto id = [&](LevelID &v){
                return bool(in >> v.chapter >> v.stage) && v.chapter >= 0 && v.chapter <= 10 && v.stage >= 1 &&
                       v.stage <= 100;
            };
            auto ids = [&](auto &set){
                std::size_t m;
                if (!(in >> m) || m > 1100)
                    return false;
                for (std::size_t i = 0; i < m; ++i){
                    LevelID v;
                    if (!id(v) || !set.insert(v).second)
                        return false;
                }
                return true;
            };
            auto opt = [&](auto &value){
                int present;
                if (!(in >> present) || present < 0 || present > 1)
                    return false;
                if (present){
                    LevelID v;
                    if (!id(v))
                        return false;
                    value = v;
                }
                return true;
            };
            if (!(ids(s.progress.unlocked) && ids(s.progress.completed) && opt(s.progress.lastPlayed) &&
                  opt(s.progress.pendingMission) && opt(s.progress.nextTraining)))
                return false;
            if (version >= 5){
                for (auto *records : {&s.intel, &s.intelRead}){
                    std::size_t m;
                    if (!(in >> m) || m > 1024)
                        return false;
                    for (std::size_t i = 0; i < m; ++i){
                        std::string key;
                        if (!(in >> key) || key.size() > 80 ||
                            key.find_first_not_of(
                                "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-. ") !=
                                std::string::npos ||
                            !records->insert(key).second)
                            return false;
                    }
                }
                for (const auto &key : s.intelRead)
                    if (!s.intel.count(key))
                        return false;
            }
            return true;
        };
        for (std::size_t i = 0; i < count; ++i){
            TimelineRecord t;
            if (!snapshot(t.current) || !(in >> n) || n > 128)
                return {};
            std::set<std::string> keys;
            for (std::size_t j = 0; j < n; ++j){
                TimelineCheckpoint c;
                if (!(in >> c.id) || c.id.size() > 80 ||
                    c.id.find_first_not_of(
                        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.") !=
                        std::string::npos ||
                    !keys.insert(c.id).second || !snapshot(c.snapshot))
                    return {};
                t.checkpoints.push_back(std::move(c));
            }
            result.timelines.push_back(std::move(t));
        }
        if (version >= 2){
            if (!(in >> n) || n > 1024)
                return {};
            for (std::size_t i = 0; i < n; ++i){
                std::string id;
                if (!(in >> id) || id.size() > 80 ||
                    id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.") !=
                        std::string::npos ||
                    !result.archiveRead.insert(id).second)
                    return {};
            }
        }
        if (version >= 3){
            if (!(in >> n) || n > 3)
                return {};
            for (std::size_t i = 0; i < n; ++i){
                int award;
                if (!(in >> award) || award < 0 || award > 2 ||
                    !result.gameplayAwards.insert(GameplayAward(award)).second)
                    return {};
            }
        }
        if (version >= 4){
            if (!(in >> n) || n > 1024)
                return {};
            for (std::size_t i = 0; i < n; ++i){
                std::string id;
                if (!(in >> id) || id.size() > 80 ||
                    id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.") !=
                        std::string::npos ||
                    !result.permanentRecords.insert(id).second)
                    return {};
            }
            int cleared;
            if (!(in >> cleared) || cleared < 0 || cleared > 1 ||
                (cleared && !result.endings.secretEpilogueAvailable()))
                return {};
            result.epilogueCleared = cleared != 0;
            for (auto &t : result.timelines)
                if (!(in >> std::quoted(t.name)) || (!t.name.empty() && !validName(t.name)))
                    return {};
        }
        in >> std::ws;
        if (!in.eof())
            return {};
        return result;
    }
}

namespace chrono {
    inline std::optional<TimelineStore> TimelineStore::load(const std::filesystem::path &path){
        auto backup = path;
        backup += ".bak";
        for (const auto &candidate : {path, backup}){
            std::error_code ec;
            const bool exists = std::filesystem::exists(candidate, ec);
            if (ec)
                return {};
            if (!exists)
                continue;
            // A sharing violation is not evidence of corruption. Do not start
            // from stale progress and later overwrite the inaccessible generation.
            if (!std::filesystem::is_regular_file(candidate, ec) || ec)
                return {};
            std::ifstream in(candidate);
            if (!in)
                return {};
            auto result = read(in);
            if (in.bad())
                return {};
            if (result)
                return result;
        }
        return {};
    }

    inline bool TimelineStore::save(const std::filesystem::path &path) const{
        namespace fs = std::filesystem;
        std::error_code ec;
        if (!path.parent_path().empty())
            fs::create_directories(path.parent_path(), ec);
        if (ec)
            return false;
        auto tmp = path;
        tmp += ".tmp";
        auto bak = path;
        bak += ".bak";
        {
            std::ofstream out(tmp, std::ios::trunc);
            if (!out || !write(out))
                return false;
            out.close();
            if (!out)
                return false;
        }
        {
            std::ifstream in(tmp);
            if (!in || !read(in))
                return false;
        }
        bool existed = fs::exists(path, ec);
        if (ec)
            return false;
        if (existed){
            if (!fs::is_regular_file(path, ec) || ec)
                return false;
            std::ifstream old(path);
            if (!old)
                return false;
            const bool valid = bool(read(old));
            if (old.bad())
                return false;
            old.close();
            // Rename replaces a regular destination in one operation. Never unlink
            // the backup first, even if another process denies renaming the primary.
            if (valid){
                fs::rename(path, bak, ec);
                if (ec)
                    return false;
            } else{
                std::ifstream backup(bak);
                if (!backup || !read(backup) || backup.bad())
                    return false;
            }
        }
        fs::rename(tmp, path, ec);
        // Previous valid generation remains readable via backup if replacement fails.
        return !ec;
    }
}
