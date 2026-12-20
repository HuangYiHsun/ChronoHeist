#pragma once
#include "AudioManager.h"
#include "StreamCatalog.h"

#include <string_view>

namespace chrono::audio {
    struct Moment {
            std::string room = "menu", track;
            double start = 0, end = 0;
            float depth = 1;
    };

    inline std::string location(int chapter, int stage){
        if (chapter == 0)
            return "train";
        if (chapter == 10 && stage >= 1 && stage <= 8)
            return "h0" + std::to_string(stage);
        if (chapter == 6 && stage == 5)
            return "ch6b";
        if (chapter == 8 && stage >= 4)
            return "ch8b";
        return chapter >= 1 && chapter <= 9 ? "ch" + std::to_string(chapter) : "menu";
    }

    inline Moment moment(std::string room, std::string_view scene = {}, unsigned beat = 0){
        // Authored beat indices include conditional lines, even when not displayed.
        struct Mark {
                const char *scene;
                unsigned beat;
                const char *track;
                double from, to;
                bool changeRoom;
        };

        static constexpr Mark marks[] = {{"ch09_03_a_complete", 0, "endA", 0, 82, false},
                                         {"ch09_03_a_complete", 7, "endA", 82, 110, false},
                                         {"ch09_03_a_complete", 10, "endA", 110, 137, false},
                                         {"ch09_03_a_complete", 11, "endA", 137, 0, true},
                                         {"ch09_03_b_complete", 0, "endB", 0, 66, false},
                                         {"ch09_03_b_complete", 4, "endB", 66, 89, false},
                                         {"ch09_03_b_complete", 6, "endB", 89, 133, true},
                                         {"ch09_03_b_complete", 8, "endB", 133, 0, true},
                                         {"ch09_03_c_complete", 0, "endC", 0, 28, false},
                                         {"ch09_03_c_complete", 1, "endC", 28, 113, true},
                                         {"ch09_03_c_complete", 5, "endC", 113, 141, true},
                                         {"ch09_03_c_complete", 8, "endC", 141, 0, true},
                                         {"ch09_03_d_complete", 0, "endD", 0, 25, false},
                                         {"ch09_03_d_complete", 2, "endD", 25, 76, true},
                                         {"ch09_03_d_complete", 5, "endD", 76, 152, true},
                                         {"ch09_03_d_complete", 8, "endD", 152, 177, true},
                                         {"ch09_03_d_complete", 10, "endD", 177, 0, true}};
        Moment m{room, room};
        for (auto &mix : mixes)
            if (room == mix.id)
                m.track = mix.track;
        for (auto &mark : marks)
            if (scene == mark.scene && beat >= mark.beat)
                m = {mark.changeRoom ? mark.track : "ch9", mark.track, mark.from, mark.to};
        if (scene == "h08_complete")
            m.depth = .501187f;
        if (scene == "link_lost" || scene == "narrow_link")
            m.depth = .65f;
        if (scene == "witness_splice")
            m.depth = .81f;
        if (scene == "directive_review" || scene == "ch09_02_complete")
            m.depth = .72f;
        return m;
    }

    class Score {
            AudioManager &engine;
            Moment last{"", ""};

        public:
            explicit Score(AudioManager &out) : engine(out){
                for (auto &s : streams)
                    engine.add("stream/" + std::string(s.id), s.music ? Bus::Music : Bus::Ambience, s.file,
                               s.loop);
            }

            void present(const Moment &m){
                if (!engine.ready())
                    return;
                const bool leaving = last.track.compare(0, 3, "end") == 0 && last.track != m.track;
                auto send = [&](const std::string &id, Bus bus, unsigned slot, float fade, float gain,
                                double from = 0, double to = 0){
                    if (!engine.cue(id.empty() ? "" : "stream/" + id, bus, slot, fade, gain, from, to))
                        engine.cue("", bus, slot, fade, 0);
                };
                if (m.track != last.track || m.start != last.start || m.end != last.end ||
                    m.depth != last.depth){
                    float fade = leaving                                   ? .25f
                                 : last.track == "h08" && m.track != "h08" ? 2.f
                                 : m.track == last.track                   ? .85f
                                                                           : 1.2f;
                    send(m.track, Bus::Music, 0, fade, musicTrim * m.depth, m.start, m.end);
                }
                if (m.room != last.room){
                    const SceneMix *mix = nullptr;
                    for (auto &s : mixes)
                        if (m.room == s.id)
                            mix = &s;
                    send(mix ? mix->bed : "", Bus::Ambience, 0, 1.5f, mix ? mix->trim : 0);
                    send(mix ? mix->local : "", Bus::Ambience, 1, 1.f, mix ? mix->trim * detailTrim : 0);
                }
                last = m;
            }
    };
}
