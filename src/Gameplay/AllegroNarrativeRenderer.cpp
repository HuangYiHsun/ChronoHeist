#include "Gameplay/AllegroNarrativeRenderer.h"

#include <allegro5/allegro_primitives.h>
#include <algorithm>

namespace chrono {
    namespace {
        ALLEGRO_COLOR rgb(int r, int g, int b){
            return al_map_rgb(r, g, b);
        }

        void box(FloatRect r, ALLEGRO_COLOR c){
            al_draw_filled_rectangle(r.position.x, r.position.y, r.position.x + r.size.x,
                                     r.position.y + r.size.y, c);
        }

        const char *portrait(const std::string &name){
            if (name == "Agent" || name == "ZERO")
                return "ui_portrait_agent_zero";
            if (name == "EILEEN")
                return "ui_portrait_eileen";
            if (name == "Mara Lin")
                return "ui_portrait_mara_lin";
            if (name == "IRIS")
                return "ui_portrait_iris";
            if (name == "Dr. Adrian Vale")
                return "ui_portrait_adrian_vale";
            return nullptr;
        }
    }

    void AllegroNarrativeRenderer::draw(const NarrativePlayback &playback, Vec2i screen, bool saveFailed){
        const auto view = ViewportLayout::calculate(screen, {1280, 720}).menu;
        if (!view.valid())
            return;
        AllegroViewScope scope(view);
        const auto ink = rgb(220, 234, 245), muted = rgb(132, 157, 178), teal = rgb(94, 226, 247);
        const auto *sceneNow = playback.scene();
        auto backdrop = sceneNow ? sceneNow->background : std::string("ui_bg01_training");
        const bool closing = sceneNow && sceneNow->id.rfind("ch09_03_", 0) == 0 &&
                             sceneNow->id.find("_complete") != std::string::npos;
        // Derive transitions from the current beat. No retained scene texture or input delay.
        const auto ease = [&](float seconds){
            float t = std::clamp(playback.presentationSeconds() / seconds, 0.f, 1.f);
            return t * t * (3 - 2 * t);
        };
        bool blackout = false;
        bool handover = false, fromBlack = false;
        if (closing){
            // A status card marks the physical handover. Derive the view from the
            // current beat so a replay never inherits the last scene's image.
            bool afterShutdown = false;
            for (const auto &beat : sceneNow->beats){
                const bool current = &beat == playback.beat();
                fromBlack = current && afterShutdown;
                afterShutdown = false;
                const auto previous = backdrop;
                if (const auto *card = std::get_if<TitleBeat>(&beat)){
                    if (card->title == "AION CORE"){
                        blackout = current;
                        afterShutdown = true;
                        if (!current)
                            backdrop = "ui_scene_first_dawn";
                    }
                    if (card->title == "CONTROL TRANSFER")
                        backdrop = "ui_scene_watch_room";
                    if (card->title == "BOUNDARY SEALED")
                        backdrop = "ui_scene_sealed_cell";
                    if (card->title == "FIELD RELEASED")
                        backdrop = "ui_scene_outside_host";
                }
                if (current){
                    handover = backdrop != previous;
                    break;
                }
            }
        }
        auto *background = assets_.bitmap(backdrop);
        al_draw_scaled_bitmap(background, 0, 0, float(al_get_bitmap_width(background)),
                              float(al_get_bitmap_height(background)), 0, 0, 1280, 720, 0);
        if (handover){
            auto *prev = assets_.bitmap(sceneNow->background);
            const float k = 1 - ease(.65f);
            if (k > 0)
                al_draw_tinted_scaled_bitmap(prev, al_map_rgba_f(k, k, k, k), 0, 0,
                                             float(al_get_bitmap_width(prev)),
                                             float(al_get_bitmap_height(prev)), 0, 0, 1280, 720, 0);
        }
        const float shade = blackout ? .22f + .78f * ease(.48f) : fromBlack ? 1.f - .78f * ease(.85f) : .22f;
        box({{0, 0}, {1280, 720}}, al_map_rgba_f(0, 0, 0, shade));
        box({{0, 0}, {1280, 88}}, al_map_rgba_f(0, 0, 0, .78f));
        al_draw_line(42, 88, 1238, 88, rgb(43, 75, 91), 1);
        auto txt = [&](const std::string &s, float x, float y, int size, ALLEGRO_COLOR c,
                       const char *role = "ui",
                       int flags = 0){ al_draw_text(assets_.font(role, size), c, x, y, flags, s.c_str()); };
        auto para = [&](const std::string &s, float x, float y, float w, int size, ALLEGRO_COLOR c){
            al_draw_multiline_text(assets_.font("ui", size), c, x, y, w, size * 1.35f, 0, s.c_str());
        };
        switch (playback.channel()){
            case NarrativeChannel::Secure:
                txt("AION / SECURE CHANNEL", 42, 38, 18, teal, "data");
                break;
            case NarrativeChannel::Override:
                txt("AION / SYSTEM OVERRIDE", 42, 38, 18, teal, "data");
                break;
            case NarrativeChannel::Archive:
                txt("AION / ARCHIVE PLAYBACK", 42, 38, 18, teal, "data");
                break;
            case NarrativeChannel::Local:
                break;
        }
        auto control = [&](FloatRect r, const char *s, bool enabled){
            box(r, rgb(15, 31, 45));
            al_draw_rectangle(r.position.x, r.position.y, r.position.x + r.size.x, r.position.y + r.size.y,
                              enabled ? teal : muted, 1);
            txt(s, r.position.x + r.size.x * .5f, r.position.y + 10, 18, enabled ? ink : muted, "data",
                ALLEGRO_ALIGN_CENTRE);
        };
        control(historyButton, playback.historyOpen() ? "CLOSE LOG" : "HISTORY", true);
        control(skipButton, "SKIP", playback.canSkip());
        if (playback.historyOpen()){
            box({{110, 100}, {1060, 550}}, rgb(10, 18, 29));
            txt("DIALOGUE HISTORY / SESSION", 145, 126, 24, teal, "heading");
            const auto &log = playback.history();
            const int maxOffset = std::max(0, int(log.size()) - 5);
            historyOffset_ = std::clamp(historyOffset_, 0, maxOffset);
            const int end = int(log.size()) - historyOffset_, begin = std::max(0, end - 5);
            if (log.empty())
                txt("No completed dialogue yet.", 145, 185, 22, muted);
            for (int i = begin; i < end; ++i)
                para(log[std::size_t(i)], 145, 185 + (i - begin) * 81, 990, 21, ink);
            txt("UP / DOWN SCROLL   |   TAB / ESC CLOSE", 145, 610, 16, muted, "data");
            return;
        }
        if (const auto *choice = playback.choice()){
            box({{180, 140}, {920, 526}}, rgb(9, 18, 30));
            al_draw_rectangle(180, 140, 1100, 666, rgb(48, 88, 107), 1);
            box({{180, 140}, {4, 526}}, teal);
            const bool recorded = playback.story().decision(choice->decision).has_value();
            txt(recorded ? "DECISION / RECORDED" : "DECISION / CONFIRM", 220, 164, 18, teal, "data");
            txt(choice->speaker, 220, 198, 20, muted, "heading");
            para(choice->prompt, 220, 233, 840, 24, ink);
            for (std::size_t i = 0; i < choice->options.size(); ++i){
                const auto r = choiceButton(i);
                const bool enabled = playback.choiceAvailable(i);
                const bool selected = enabled && i == playback.selectedChoice();
                const float x = r.position.x, y = r.position.y, w = r.size.x, h = r.size.y;
                const float c = 9;
                const float points[] = {x + c,     y,     x + w - c, y,     x + w, y + c,     x + w, y + h - c,
                                        x + w - c, y + h, x + c,     y + h, x,     y + h - c, x,     y + c};
                al_draw_filled_polygon(points, 8, selected ? rgb(22, 53, 66) : rgb(14, 27, 39));
                al_draw_polygon(points, 8, ALLEGRO_LINE_JOIN_ROUND, selected ? teal : muted, 1.2f, 0);
                if (selected)
                    al_draw_filled_triangle(x + 15, y + 23, x + 25, y + 30, x + 15, y + 37, teal);
                txt(choice->options[i].label, x + 44, y + 17, 22, enabled ? ink : muted);
                if (!enabled)
                    txt("LOCKED", x + w - 22, y + 20, 15, muted, "data", ALLEGRO_ALIGN_RIGHT);
            }
            txt(recorded ? "RECORDED CHOICE / CONFIRM TO CONTINUE"
                         : "W / S OR CLICK SELECT   /   ENTER CONFIRM",
                220, 620, 16, muted, "data");
            if (saveFailed)
                txt("Unable to record decision. Confirm to retry.", 220, 588, 16, rgb(240, 190, 70), "ui");
            control(confirmChoiceButton, "CONFIRM", playback.choiceAvailable(playback.selectedChoice()));
            return;
        }
        if (const auto *b = playback.beat(); b && std::holds_alternative<TitleBeat>(*b)){
            const auto visible = playback.visibleText();
            const auto split = visible.find('\n');
            box({{0, 230}, {1280, 210}}, al_map_rgba_f(0, 0, 0, .65f));
            txt(visible.substr(0, split), 640, 255, 58, ink, "display", ALLEGRO_ALIGN_CENTRE);
            if (split != std::string::npos)
                txt(visible.substr(split + 1), 640, 340, 22, teal, "data", ALLEGRO_ALIGN_CENTRE);
            if (closing)
                box({{475, 639}, {330, 43}}, al_map_rgba_f(0, 0, 0, .76f));
            txt("SPACE / CLICK CONTINUE", 640, 650, 16, ink, "data", ALLEGRO_ALIGN_CENTRE);
            return;
        }
        if (const auto *b = playback.beat(); b && (std::holds_alternative<DialogueBeat>(*b) ||
                                                   std::holds_alternative<ConditionalDialogueBeat>(*b))){
            const auto speaker = playback.speaker();
            auto actor = [&](const std::string &name, bool right){
                const char *id = portrait(name);
                if (!id)
                    return;
                auto *image = assets_.bitmap(id);
                const float bw = float(al_get_bitmap_width(image)), bh = float(al_get_bitmap_height(image));
                const float scale = std::min(430.f / bw, 408.f / bh);
                const float w = bw * scale, h = bh * scale;
                const float light = name == speaker ? 1.f : .64f;
                const float arrival = closing ? ease(.23f) : 1.f;
                const float opacity = .52f + .48f * arrival;
                const float tone = light * opacity;
                al_draw_tinted_scaled_bitmap(image, al_map_rgba_f(tone, tone, tone, opacity), 0, 0, bw, bh,
                                             (right ? 965.f : 315.f) - w * .5f, 518 - h + 5 * (1 - arrival), w,
                                             h, 0);
            };
            // The initial training scenes are conversations between Agent and EILEEN.
            const auto *scene = playback.scene();
            const bool offline =
                scene && playback.channel() == NarrativeChannel::Local &&
                (scene->id.rfind("ch07_", 0) == 0 || scene->id == "link_lost" || scene->id == "narrow_link");
            if (closing)
                actor(speaker, speaker == "ZERO");
            else if (offline && speaker == "ZERO")
                actor("ZERO", true);
            else if (speaker == "Agent" || speaker == "ZERO" || speaker == "EILEEN"){
                actor("EILEEN", false);
                actor(speaker == "ZERO" ? "ZERO" : "Agent", true);
            } else
                actor(speaker, false);
        }
        box({{44, 506}, {1192, 182}}, rgb(9, 18, 30));
        al_draw_rectangle(44, 506, 1236, 688, rgb(48, 88, 107), 1);
        box({{44, 506}, {5, 182}}, teal);
        txt(playback.speaker(), 70, 520, 23, teal, "heading");
        para(playback.visibleText(), 70, 561, 1140, 24, ink);
        txt("SPACE / CLICK CONTINUE     TAB HISTORY", 70, 656, 16, muted, "data");
    }
}
