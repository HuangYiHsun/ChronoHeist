#include "Levels/MissionBrief.h"
#include "Gameplay/AllegroGameMenu.h"
#include "Gameplay/VolumeDrag.h"
#include "Platform/AllegroViewport.h"

#include <allegro5/allegro_primitives.h>
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace chrono {
    namespace {
        constexpr ALLEGRO_COLOR rgb(float r, float g, float b){
            return {r / 255.f, g / 255.f, b / 255.f, 1.f};
        }

        constexpr auto carbon = rgb(7, 13, 24), ink = rgb(220, 234, 245), teal = rgb(94, 226, 247),
                       muted = rgb(132, 157, 178), violet = rgb(190, 151, 249), green = rgb(105, 240, 181),
                       red = rgb(250, 108, 115), amber = rgb(250, 187, 103);

        ALLEGRO_COLOR rgba(float r, float g, float b, float a){
            return al_map_rgba_f(r * a, g * a, b * a, a);
        }

        void rect(float x, float y, float w, float h, ALLEGRO_COLOR c){
            al_draw_filled_rectangle(x, y, x + w, y + h, c);
        }

        void line(float x, float y, float w, ALLEGRO_COLOR c){
            rect(x, y, w, 1, c);
        }

        void gradient(float x, float y, float w, float h, float opacity = 1){
            constexpr int bands = 80;
            for (int i = 0; i < bands; ++i){
                const float a = opacity * (1.f - float(i) / bands);
                rect(x + w * i / bands, y, w / bands + .25f, h, rgba(7 / 255.f, 13 / 255.f, 24 / 255.f, a));
            }
        }

        float smooth(float t){
            t = std::clamp(t, 0.f, 1.f);
            return t * t * (3.f - 2.f * t);
        }

        // Unframed, monochrome security mark: match the existing archive typography.
        void drawLockBadge(float cx, float cy, float size, ALLEGRO_COLOR accent = muted){
            const float stroke = std::max(1.4f, size * .065f), r = size * .23f;
            al_draw_arc(cx, cy - size * .12f, r, 3.14159265f, 3.14159265f, accent, stroke);
            al_draw_line(cx - r, cy - size * .12f, cx - r, cy, accent, stroke);
            al_draw_line(cx + r, cy - size * .12f, cx + r, cy, accent, stroke);
            al_draw_rounded_rectangle(cx - size * .36f, cy, cx + size * .36f, cy + size * .43f, size * .075f,
                                      size * .075f, accent, stroke);
            al_draw_filled_circle(cx, cy + size * .16f, size * .05f, accent);
            al_draw_line(cx, cy + size * .16f, cx, cy + size * .28f, accent, stroke);
        }

        void art(AllegroAssetManager &a, const char *id, float x, float y, float w, float h,
                 bool cover = true){
            auto *b = a.bitmap(id);
            const float bw = float(al_get_bitmap_width(b)), bh = float(al_get_bitmap_height(b));
            if (cover){
                const float scale = std::max(w / bw, h / bh), sw = w / scale, sh = h / scale;
                al_draw_scaled_bitmap(b, (bw - sw) * .5f, (bh - sh) * .5f, sw, sh, x, y, w, h, 0);
            } else{
                const float s = std::min(w / bw, h / bh);
                al_draw_scaled_bitmap(b, 0, 0, bw, bh, x + (w - bw * s) * .5f, y + (h - bh * s) * .5f, bw * s,
                                      bh * s, 0);
            }
        }

        std::string two(std::size_t n){
            return (n < 10 ? "0" : "") + std::to_string(n);
        }

        std::string sectorCode(LevelID id){
            return id.chapter == 10 ? "H" + two(id.stage) : id.str();
        }

        std::string levelName(const MenuFlow &f, LevelID id){
            for (const auto &l : f.catalog().levels)
                if (l.chapter == id.chapter && l.id == id.stage)
                    return l.name;
            return "UNAVAILABLE";
        }

        std::string seconds(std::size_t ticks){
            std::ostringstream out;
            out << std::fixed << std::setprecision(2) << ticks / 60.0;
            return out.str();
        }
    }

    std::vector<AllegroGameMenu::Button> AllegroGameMenu::buttons(const MenuFlow &f, const GameplaySession &s,
                                                                  const AllegroPlatform &p) const{
        using A = Action;
        using M = MenuPage;
        std::vector<Button> b;
        auto add = [&](float x, float y, float w, float h, std::string label, A action, std::string detail = "",
                       int value = 0, bool enabled = true){
            b.push_back({{{x, y}, {w, h}}, std::move(label), std::move(detail), action, value, enabled});
        };
        auto row = [&](float y, std::string label, A action, std::string detail = "", int value = 0,
                       bool enabled = true){
            add(60, y, 485, 50, std::move(label), action, std::move(detail), value, enabled);
        };
        switch (f.page()){
            case M::Main: {
                float y = 294;
                auto mainRow = [&](const char *label, A action){
                    add(60, y, 485, 45, label, action);
                    y += 52;
                };
                mainRow("OPERATION CENTER", A::Start);
                mainRow("CONTROLS", A::Controls);
                mainRow("SETTINGS", A::Settings);
                if (!f.developer())
                    mainRow("AGENT PROFILE", A::Profile);
                mainRow("ABOUT", A::About);
                mainRow("EXIT", A::Exit);
                break;
            }
            case M::Start:
                add(62, 235, 655, 57, "CAMPAIGN", A::Chapters);
                add(62, 304, 655, 57, "TRAINING CENTER", A::TrainingCenter);
                add(62, 373, 655, 57, "ARCHIVE", A::Archive);
                add(62, 595, 655, 49, "BACK TO MENU", A::Back, "ESC");
                break;
            case M::Archive: {
                const char *tabs[] = {"RESEARCH RECORDS", "PERSONNEL FILES", "TIMELINE ARCHIVE",
                                      "CLASSIFIED FILES", "ACHIEVEMENTS"};
                if (f.currentArchiveRecord()){
                    const auto entries = f.archive(f.archiveSection());
                    const auto first = f.archivePage() * 5;
                    for (std::size_t i = first; i < entries.size() && i < first + 5; ++i){
                        const auto &e = entries[i];
                        add(42, 164 + 58.f * (i - first), 242, 49, e.title, A::ArchiveRecord, "", int(i),
                            e.unlocked);
                    }
                    add(44, 465, 40, 30, "", A::ArchivePage, "", -1, f.archivePage() > 0);
                    add(244, 465, 40, 30, "", A::ArchivePage, "", 1,
                        f.archivePage() + 1 < f.archivePageCount());
                    add(664, 612, 44, 32, "", A::DocumentPage, "", -1, f.documentPage() > 0);
                    add(825, 612, 44, 32, "", A::DocumentPage, "", 1,
                        f.documentPage() + 1 < f.documentPageCount());
                    add(42, 610, 242, 44, f.reviewingIntel() ? "BACK TO DEBRIEF" : "BACK TO RECORDS", A::Back,
                        "ESC");
                    break;
                }
                if (f.reviewingIntel()){
                    const auto entries = f.archive(f.archiveSection());
                    const auto first = f.archivePage() * 5;
                    for (std::size_t i = first; i < entries.size() && i < first + 5; ++i)
                        add(64, 210 + 66.f * (i - first), 740, 54, entries[i].title, A::ArchiveRecord,
                            entries[i].read ? "READ" : "NEW", int(i));
                    if (f.archivePageCount() > 1){
                        add(64, 550, 52, 34, "", A::ArchivePage, "", -1, first > 0);
                        add(752, 550, 52, 34, "", A::ArchivePage, "", 1, first + 5 < entries.size());
                    }
                    add(64, 603, 425, 48, "BACK TO DEBRIEF", A::Back, "ESC");
                    break;
                }
                if (f.timelinePanel() == TimelinePanel::List)
                    for (int i = 0; i < 5; ++i)
                        add(48 + 240.f * i, 185, 224, 46, tabs[i], A::ArchiveSection, "", i);
                const auto first = f.archivePage() * 5;
                if (f.archiveSection() == ArchiveSection::Timeline){
                    auto rows = f.timelineArchive();
                    auto panel = f.timelinePanel();
                    if (panel == TimelinePanel::Detail && f.timelineIndex() &&
                        *f.timelineIndex() < rows.size()){
                        const auto &t = rows[*f.timelineIndex()];
                        add(68, 300, 340, 46, "SWITCH TIMELINE", A::TimelineRequest, "",
                            int(TimelinePanel::Switch), !t.active);
                        add(68, 356, 340, 46, "RENAME", A::TimelineRequest, "", int(TimelinePanel::Rename));
                        add(68, 412, 340, 46, "DELETE TIMELINE", A::TimelineRequest, "",
                            int(TimelinePanel::Delete), !t.active);
                        for (std::size_t i = 0; i < t.checkpoints.size() && i < 3; ++i){
                            const auto &id = t.checkpoints[i];
                            const std::string label = id == "decision-0"   ? "4-6 / ENERGY ALLOCATION"
                                                      : id == "decision-1" ? "5-6 / TRUST DECISION"
                                                      : id == "decision-2" ? "9-2 / CORE OPERATION"
                                                                           : "CHECKPOINT " + two(i + 1);
                            add(450, 300 + 56.f * i, 750, 46, label, A::TimelineBranch, "BRANCH", int(i),
                                rows.size() < 128);
                        }
                        add(48, 600, 390, 46, "BACK TO TIMELINES", A::Back, "ESC");
                        break;
                    }
                    if (panel != TimelinePanel::List){
                        if (panel == TimelinePanel::Rename)
                            add(68, 330, 700, 55, f.timelineName.visible(0, true), A::TimelineName);
                        add(68, 455, 340, 46, "CONFIRM", A::TimelineConfirm);
                        add(430, 455, 340, 46, "CANCEL", A::Back, "ESC");
                        break;
                    }
                    for (std::size_t i = first; i < rows.size() && i < first + 5; ++i){
                        const auto &t = rows[i];
                        add(48, 253 + 60.f * (i - first), 1184, 50,
                            t.name.empty() ? "TIMELINE " + two(i + 1) : t.name, A::TimelineOpen,
                            (t.active ? "ACTIVE" : "STORED") + std::string(" / T ") + two(t.completedTraining) +
                                " / M " + two(t.completedMissions),
                            int(i));
                    }
                } else{
                    auto entries = f.archive(f.archiveSection());
                    for (std::size_t i = first; i < entries.size() && i < first + 5; ++i){
                        const auto &e = entries[i];
                        add(48, 253 + 60.f * (i - first), 760, 50, e.title, A::ArchiveRecord,
                            e.unlocked ? (e.read ? "ACCESSED" : "NEW") : "LOCKED", int(i), e.unlocked);
                    }
                }
                add(48, 565, 42, 30, "", A::ArchivePage, "", -1, f.archivePage() > 0);
                add(766, 565, 42, 30, "", A::ArchivePage, "", 1, f.archivePage() + 1 < f.archivePageCount());
                add(48, 600, 390, 46, "OPERATION CENTER", A::Back, "ESC");
                break;
            }
            case M::Chapters: {
                for (const auto &c : f.catalog().chapters){
                    if (c.id == 0 || (c.id == 10 && !f.developer() && !f.chapterAccessible(10)))
                        continue;
                    const auto ls = f.levels(c.id);
                    const auto cleared = std::count_if(ls.begin(), ls.end(), [&](const LevelData *l){
                        return f.completed({l->chapter, l->id});
                    });
                    const bool available = f.chapterAccessible(c.id);
                    const std::string detail = two(cleared) + " / " + two(ls.size()) + " | " +
                                               (available    ? "ACCESS"
                                                : ls.empty() ? "LOCKED"
                                                             : f.accessLabel({c.id, ls.front()->id}));
                    if (c.id >= 1 && c.id <= 9){
                        const int i = c.id - 1;
                        add(48 + float(i % 3) * 400, 250 + float(i / 3) * 110, 384, 100, c.name, A::Chapter,
                            detail, c.id, available);
                    } else if (c.id == 10 || c.id == 99)
                        add(c.id == 10 ? 448 : 848, 590, 384, 52, c.name, A::Chapter, detail, c.id, available);
                }
                add(48, 590, 384, 52, "OPERATION CENTER", A::Back, "ESC");
                add(48, 170, 384, 68, "TRAINING CENTER", A::TrainingCenter);
                break;
            }
            case M::Levels: {
                const auto ls = f.visibleLevels();
                const bool training = f.chapter == 0;
                const float pitch = training ? 65.f : 56.f;
                for (std::size_t i = 0; i < ls.size(); ++i){
                    const auto &l = *ls[i];
                    LevelID id{l.chapter, l.id};
                    const bool unlocked = f.unlocked(id);
                    const auto status = !unlocked ? "" : f.completed(id) ? "CLEARED" : "PLAY";
                    add(48, 238 + float(i) * pitch, 760.f, pitch - (training ? 13.f : 7.f),
                        sectorCode(id) + "  /  " + (unlocked ? l.name : "LOCKED"), A::Level, status, l.id,
                        unlocked);
                }
                add(48, 600, 378, 46, f.chapter == 0 ? "OPERATION CENTER" : "BACK TO CAMPAIGN", A::Back, "ESC");
                add(430, 600, 378, 46, f.chapter == 0 ? "CAMPAIGN" : "TRAINING CENTER",
                    f.chapter == 0 ? A::Chapters : A::TrainingCenter);
                if (training || f.trainingPageCount() > 1){
                    add(48, 562, 30, 30, "", A::TrainingPage, "", -1, f.trainingPage() > 0);
                    add(778, 562, 30, 30, "", A::TrainingPage, "", 1,
                        f.trainingPage() + 1 < f.trainingPageCount());
                }
                if (training && f.returnMissionAvailable())
                    add(850, 184, 366, 38, "CONTINUE MISSION", A::Resume);
                if (f.selected < ls.size()){
                    const auto &l = *ls[f.selected];
                    const LevelID id{l.chapter, l.id};
                    if (f.unlocked(id))
                        add(850, 575, 366, 54, "START OPERATION", A::LaunchLevel, "", l.id);
                    else if (f.access(id) == MenuFlow::Access::TrainingRequired){
                        auto target = f.missingQualification(id);
                        if (target && f.unlocked(*target))
                            add(850, 575, 366, 54, "GO TO TRAINING", A::RequiredTraining, "", target->stage);
                    }
                }
                break;
            }
            case M::Controls:
            case M::About:
                add(48, 610, 450, 44, "BACK TO MENU", A::Back, "ESC / ENTER");
                break;
            case M::Settings: {
                const char *tabs[] = {"AUDIO", "DISPLAY", "ACCESS", "SYSTEM"};
                for (int i = 0; i < 4; ++i)
                    add(62 + i * 290, 220, 278, 44, tabs[i], A::Tab, "", i);
                auto opt = [&](int i, std::string name, std::string value, int key, bool enabled = true){
                    add(76, 285 + i * 61, 1128, 52, std::move(name), A::Adjust, std::move(value), key, enabled);
                };
                if (f.settingsTab == 0){
                    const char *names[] = {"MASTER VOLUME", "MUSIC VOLUME", "SFX VOLUME", "AMBIENCE VOLUME"};
                    for (int i = 0; i < 4; ++i)
                        opt(i, names[i], std::to_string(f.personal.volume[i]) + "%", i);
                }
                if (f.settingsTab == 1){
                    opt(0, "DISPLAY MODE", p.fullscreen() ? "BORDERLESS" : "WINDOWED", 4);
                    opt(1, "VERTICAL SYNC", std::string(f.display.vsync ? "ON" : "OFF") + " / NEXT START", 5);
                }
                if (f.settingsTab == 2)
                    opt(0, "TEMPORAL SCREEN FX", f.personal.reducedRewind ? "REDUCED" : "FULL", 6);
                if (f.settingsTab == 3)
                    add(76, 285, 1128, 52, "RESTORE DEFAULTS", A::Defaults);
                add(76, 560, 1128, 46, "BACK", A::Back, "ESC");
                break;
            }
            case M::NewGame:
                row(460, f.timelineEnabled() ? "CREATE TIMELINE" : "RESET & START", A::Reset);
                row(525, "CANCEL", A::Back, "ESC");
                break;
            case M::Exit:
                row(460, "EXIT GAME", A::Quit);
                row(525, "CANCEL", A::Back, "ESC");
                break;
            case M::Pause:
                add(62, 355, 520, 52, "RESUME", A::Back);
                add(62, 415, 520, 52, "RESTART LEVEL", A::Restart);
                add(62, 475, 520, 52, "SETTINGS", A::Settings);
                add(62, 535, 520, 52, "MAIN MENU", A::Main);
                break;
            case M::Victory: {
                const LevelID id{s.level().chapter, s.level().id};
                // Build a unique action list, then distribute the rows with real gutters.
                const auto next = f.nextLevel(id);
                const bool advances = next && (next->chapter != id.chapter || next->stage != id.stage);
                std::vector<Button> actions;
                auto action = [&](std::string label, A kind, int value = 0){
                    actions.push_back({{}, std::move(label), "", kind, value, true});
                };
                if (debriefPending_)
                    action("MISSION DEBRIEF", A::Debrief);
                else{
                    if (advances)
                        action(f.nextLabel(id), A::Next);
                    if (auto training = f.optionalTraining())
                        if (!next || next->chapter != training->chapter || next->stage != training->stage)
                            action("CONTINUE TRAINING", A::Training, training->stage);
                    if (debriefAvailable_)
                        action("REPLAY DEBRIEF", A::Debrief);
                }
                if (!s.recoveredIntel().empty() && !f.saveError)
                    action("REVIEW INTEL", A::ReviewIntel);
                action("RESTART LEVEL", A::Restart);
                action("MAIN MENU", A::Main);
                const float h = actions.size() > 4 ? 27.f : actions.size() == 4 ? 34.f : 44.f;
                const float gap = actions.size() > 4 ? 8.f : actions.size() == 4 ? 10.f : 12.f;
                float y = 480.f;
                for (const auto &a : actions){
                    add(60, y, 485, h, a.label, a.action, a.detail, a.value);
                    y += h + gap;
                }
                break;
            }
            case M::Failure:
                row(497, "RESTART LEVEL", A::Restart);
                row(553, "MAIN MENU", A::Main);
                break;
            case M::Authentication:
                add(62, 233, 655, 54, "AGENT ID", A::Field, "", 0);
                add(62, 300, 655, 54, "ACCESS CODE", A::Field, "", 1);
                add(62, 365, 655, 42, f.auth.remember ? "REMEMBER ID: ON" : "REMEMBER ID: OFF", A::Remember);
                add(62, 418, 655, 43, "AUTHENTICATE", A::Login);
                add(62, 469, 655, 43, "REGISTER NEW AGENT", A::Register);
                add(62, 520, 655, 43, "GUEST ACCESS", A::Guest);
                add(62, 571, 655, 43, "EXIT GAME", A::Quit);
                break;
            case M::Registration:
                add(62, 233, 655, 54, "AGENT ID", A::Field, "", 0);
                add(62, 300, 655, 54, "ACCESS CODE", A::Field, "", 1);
                add(62, 367, 655, 54, "CONFIRM CODE", A::Field, "", 2);
                add(62, 435, 655, 47, "CREATE AGENT", A::CreateAccount);
                add(62, 493, 655, 47, "BACK TO ACCESS", A::AuthBack);
                break;
            case M::Profile: {
                float y = 348;
                auto profileRow = [&](const char *label, A action){
                    add(62, y, 655, 48, label, action);
                    y += 55;
                };
                if (!f.agent.empty())
                    profileRow("CHANGE ACCESS CODE", A::ChangePassword);
                profileRow("NEW GAME", A::NewGame);
                if (!f.agent.empty())
                    profileRow("DELETE AGENT", A::DeleteAccount);
                profileRow("SIGN OUT / SWITCH AGENT", A::Logout);
                profileRow("BACK TO MENU", A::Back);
                break;
            }
            case M::ChangePassword:
                add(62, 233, 655, 54, "CURRENT ACCESS CODE", A::Field, "", 0);
                add(62, 300, 655, 54, "NEW ACCESS CODE", A::Field, "", 1);
                add(62, 367, 655, 54, "CONFIRM NEW CODE", A::Field, "", 2);
                add(62, 435, 655, 47, "UPDATE ACCESS CODE", A::ApplyPassword);
                add(62, 493, 655, 47, "CANCEL", A::Back);
                break;
            case M::DeleteAccount:
                add(62, 300, 655, 54, "CURRENT ACCESS CODE", A::Field, "", 0);
                add(62, 435, 655, 47, "PERMANENTLY DELETE AGENT", A::ConfirmDelete);
                add(62, 493, 655, 47, "CANCEL", A::Back);
                break;
            case M::Playing:
                break;
        }
        return b;
    }

    void AllegroGameMenu::prepareVictory(const MenuFlow &f, const GameplaySession &s,
                                         const AllegroPlatform &p){
        const auto view = ViewportLayout::calculate(p.displaySize(), {1280, 720}).menu;
        if (!view.valid())
            return;
        const auto &level = s.level();
        const auto name = sectorCode({level.chapter, level.id}) + " / " + level.name;
        if (preparedLevel_ == name && preparedScale_ == view.scale && preparedPersistent_ == f.persistent())
            return;
        // Prepare fixed result text and common counters at level entry, never at
        // the first exit collision. No drawing, state transition or save occurs.
        auto text = [&](const std::string &value, int size, ALLEGRO_COLOR color, const char *role = "ui",
                        float max = 1160){
            victoryTypography_.prepare(value, size, color, view.scale, role, max);
        };
        text("AION / MISSION DEBRIEF", 17, green, "data");
        text("EXTRACTED", 64, ink, "display", 485);
        text(name, 22, ink, "ui", 480);
        for (const auto *label : {"TIMELINES USED", "REWINDS USED", "PEAK ECHOES", "OBJECTIVES COMPLETED",
                                  "INTEL RECOVERED", "SIMULATION TIME"})
            text(label, 15, muted, "data", 224);
        for (int n = 0; n <= 13; ++n)
            for (auto c : {teal, violet, green})
                text(two(n), 31, c, "data", 222);
        const auto tasks = two(level.runtime.objectives.size());
        text(tasks + " / " + tasks, 31, green, "data", 222);
        text(f.persistent() ? "PROGRESS SAVED" : "SESSION PROGRESS / NOT SAVED", 16, green, "ui", 490);
        text("SAVE FAILED / PROGRESS NOT SAVED", 16, red, "ui", 490);
        // Qualification can change the successor when complete() commits the clear.
        // Warm every result action, not merely the action visible before completion.
        for (const auto *label :
             {"NEXT LEVEL", "NEXT CHAPTER", "PLAY AGAIN", "RESTART LEVEL", "MAIN MENU", "TRAINING REQUIRED",
              "CONTINUE MISSION", "CONTINUE TRAINING", "MISSION DEBRIEF", "REPLAY DEBRIEF", "REVIEW INTEL"}){
            text(label, 21, ink, "menu", 440);
            text(label, 21, rgb(177, 199, 216), "menu", 440);
        }
        text("W / S SELECT   A / D ADJUST OR CATEGORY   ENTER CONFIRM   MOUSE CLICK", 14, muted, "data", 1050);
        text("ESC / BACK", 14, muted, "data", 140);
        preparedLevel_ = name;
        preparedScale_ = view.scale;
        preparedPersistent_ = f.persistent();
    }

    void AllegroGameMenu::warmVictoryFrame(const MenuFlow &f, const GameplaySession &s,
                                           const AllegroPlatform &p, const RuntimeInput &input){
        prepareVictory(f, s, p);
        // Exercise the real result draw on the live backbuffer. The gameplay
        // renderer clears it before presentation; no victory frame is shown.
        // Only the temporary menu state changes; no completion or save occurs.
        auto preview = f;
        preview.show(MenuPage::Victory);
        preview.status.clear();
        const auto previous = previous_;
        const auto entered = entered_;
        const bool oldDebrief = debriefPending_, oldAvailable = debriefAvailable_;
        debriefAvailable_ = !s.level().transition.completionCue.empty();
        debriefPending_ = debriefAvailable_;
        draw(preview, s, p, input, false);
        debriefPending_ = false;
        draw(preview, s, p, input, false);
        debriefPending_ = oldDebrief;
        debriefAvailable_ = oldAvailable;
        drawVictoryTransition(s, p, .6f, false);
        previous_ = previous;
        entered_ = entered;
    }

    void AllegroGameMenu::drawVictoryTransition(const GameplaySession &s, const AllegroPlatform &p,
                                                float progress, bool reduced){
        const auto size = p.displaySize();
        const auto &world = s.world();
        const float tile = float(world.getTileSize());
        const auto views = ViewportLayout::calculate(size, {world.getColumns() * tile, world.getRows() * tile});
        if (!views.menu.valid() || !views.world.valid())
            return;
        const float t = std::clamp(progress, 0.f, 1.f);
        // Retire HUD first, hold a restrained mission-confirmation slate, then fade to black.
        for (const auto &band : {views.hud, views.tutorial}){
            AllegroViewScope scope(band);
            rect(band.logical.position.x, band.logical.position.y, band.logical.size.x, band.logical.size.y,
                 rgba(0, 0, 0, smooth(t / .16f)));
        }
        ALLEGRO_TRANSFORM old = *al_get_current_transform(), identity;
        al_identity_transform(&identity);
        al_use_transform(&identity);
        rect(0, 0, float(size.x), float(size.y), rgba(0, 0, 0, .58f * smooth(t / .43f)));
        al_use_transform(&old);
        {
            AllegroViewScope scope(views.menu);
            const float open = smooth(t / .28f), bar = 54.f * open;
            if (!reduced){
                rect(0, 0, 1280, bar, al_map_rgb(0, 0, 0));
                rect(0, 720 - bar, 1280, bar, al_map_rgb(0, 0, 0));
            }
            if (t >= .34f){
                const float reveal = smooth((t - .34f) / .13f);
                const float width = 920.f * reveal;
                rect(180, 290, width, 132, rgba(.025f, .045f, .065f, .91f));
                rect(180, 290, width, 2, green);
                rect(180, 420, width, 1, rgba(.37f, .65f, .68f, .5f));
                if (t >= .44f){
                    const float cx = 238, cy = 351;
                    al_draw_circle(cx, cy, 25, green, views.menu.strokeWidth(2.f));
                    al_draw_line(cx - 11, cy, cx - 3, cy + 8, green, views.menu.strokeWidth(3.f));
                    al_draw_line(cx - 3, cy + 8, cx + 13, cy - 10, green, views.menu.strokeWidth(3.f));
                    victoryTypography_.draw("OPERATION / EXTRACTION", 290, 308, 16, green, "data", 760);
                    victoryTypography_.draw("EXTRACTION SUCCESSFUL", 286, 332, 48, ink, "display", 760);
                    victoryTypography_.draw("SECTOR SECURED / DEBRIEF INBOUND", 290, 393, 15, muted, "data",
                                            760);
                }
            }
        }
        al_use_transform(&identity);
        rect(0, 0, float(size.x), float(size.y), rgba(0, 0, 0, smooth((t - .80f) / .17f)));
        al_use_transform(&old);
    }

    void AllegroGameMenu::draw(const MenuFlow &f, const GameplaySession &s, const AllegroPlatform &p,
                               const RuntimeInput &input, bool overlay){
        using M = MenuPage;
        using A = Action;
        const auto view = ViewportLayout::calculate(p.displaySize(), {1280, 720}).menu;
        if (!view.valid())
            return;
        if (previous_ != f.page()){
            previous_ = f.page();
            entered_ = al_get_time();
        }
        const float age = float(std::max(0.0, al_get_time() - entered_));
        if (!overlay)
            al_clear_to_color(al_map_rgb(0, 0, 0));
        else{
            const auto size = p.displaySize();
            rect(0, 0, float(size.x), float(size.y), rgba(.02f, .04f, .09f, .4f));
        }
        AllegroViewScope scope(view);
        const auto page = f.page();
        auto &typography = page == M::Victory ? victoryTypography_ : typography_;
        if (page == M::Pause){
            gradient(0, 0, 780, 720, .97f);
            typography.draw("OPERATION / SUSPENDED", 62, 153, 16, teal, "data");
            typography.draw("PAUSED", 56, 193, 85, ink, "display", 570);
            line(62, 286, 490, teal);
            typography.draw(s.level().name, 62, 306, 21, muted);
        } else{
            rect(0, 0, 1280, 720, carbon);
            if (page == M::Victory || page == M::Failure || page == M::NewGame || page == M::Exit ||
                page == M::Main){
                art(assets_,
                    page == M::Victory                         ? "ui_victory"
                    : page == M::Failure || page == M::NewGame ? "ui_reset"
                                                               : "ui_title",
                    520, 0, 760, 720);
                gradient(520, 0, 240, 720);
            } else if (page != M::Controls){
                art(assets_, "ui_title", 700, 0, 580, 720);
                gradient(700, 0, 240, 720);
                rect(0, 0, 1280, 720, rgba(.02f, .04f, .08f, .57f));
            }
            if (page == M::Main){
                art(assets_, "ui_logo", 40, 48, 500, 195, false);
                typography.draw("YOUR PAST IS YOUR GREATEST ALLY.", 66, 254, 17, ink, "data", 475);
                line(64, 282, 460, teal);
                typography.draw(f.developer()     ? "DEVELOPER / NO SAVE"
                                : f.agent.empty() ? "GUEST AGENT"
                                                  : "AGENT / " + f.agent,
                                66, 612, 17, teal, "data", 475);
                typography.draw(f.persistent() ? "LOCAL PROGRESS / AUTO SAVE" : "SESSION ONLY / NO SAVE", 66,
                                640, 14, muted, "data", 475);
            } else if (page == M::Victory || page == M::Failure){
                const bool win = page == M::Victory, laser = s.state() == GameplaySession::State::LaserFailure;
                const auto accent = win ? green : red;
                const auto &t = s.timeline();
                if (win){
                    // During prewarming there is no victory snapshot yet.
                    const auto stats = s.completionStats().value_or(AttemptStats{});
                    typography.draw("AION / MISSION DEBRIEF", 64, 43, 17, green, "data");
                    typography.draw("EXTRACTED", 58, 73, 64, ink, "display", 485);
                    typography.draw(sectorCode({s.level().chapter, s.level().id}) + " / " + s.level().name, 64,
                                    154, 22, ink, "ui", 480);
                    line(64, 195, 477, teal);
                    auto metric = [&](int slot, const char *label, const std::string &value,
                                      ALLEGRO_COLOR color){
                        const float x = 64 + 246.f * (slot % 2), y = 211 + 73.f * (slot / 2);
                        typography.draw(label, x, y, 15, muted, "data", 224);
                        typography.draw(value, x, y + 20, 31, color, "data", 222);
                        line(x, y + 59, 224, rgb(33, 57, 73));
                    };
                    metric(0, "TIMELINES USED", two(stats.timelinesUsed()), teal);
                    metric(1, "REWINDS USED", two(stats.rewinds), teal);
                    metric(2, "PEAK ECHOES", two(stats.peakEchoes), violet);
                    metric(3, "OBJECTIVES COMPLETED",
                           two(stats.objectivesCompleted) + " / " + two(stats.objectivesTotal), green);
                    metric(4, "INTEL RECOVERED", two(stats.intel.size()), stats.intel.empty() ? muted : green);
                    const auto ticks = stats.simulationTicks;
                    metric(5, "SIMULATION TIME",
                           two(ticks / 3600) + ":" + two(ticks / 60 % 60) + "." + two(ticks % 60 * 100 / 60),
                           ink);
                    typography.draw(f.saveError      ? "SAVE FAILED / PROGRESS NOT SAVED"
                                    : f.persistent() ? "PROGRESS SAVED"
                                                     : "SESSION PROGRESS / NOT SAVED",
                                    64, 439, 16, f.saveError ? red : green, "ui", 490);
                } else{
                    typography.draw("OPERATION FAILED", 64, 83, 16, accent, "data");
                    typography.draw(laser ? "SECURITY" : "TIMELINE", 57, 116, 72, ink, "display", 490);
                    typography.draw(laser ? "BREACH" : "EXHAUSTED", 57, 190, 72, ink, "display", 490);
                    line(64, 270, 470, accent);
                    typography.draw("TIME REMAINING", 64, 342, 16, muted, "data");
                    typography.draw(
                        seconds(t.getLoopTickLimit() - std::min(t.getLoopTickLimit(), t.getCurrentTickCount())),
                        385, 327, 36, red, "data", 140);
                    typography.draw("REWINDS LEFT", 64, 390, 16, muted, "data");
                    auto n = t.getRemainingRewinds();
                    typography.draw(n ? std::to_string(*n) : "UNLIMITED", 385, 375, 32, red, "data", 140);
                    typography.draw(laser ? "Active laser contact. Restart the operation."
                                          : "Restart to restore your rewind charges.",
                                    64, 454, 16, muted, "ui", 490);
                }
                if (win && !debriefPending_ && !f.saveError && s.level().chapter == 0){
                    if (auto mission = f.newlyAuthorizedMission()){
                        rect(640, 420, 558, 104, rgba(.03f, .08f, .13f, .93f));
                        line(640, 420, 558, teal);
                        typography.draw("NEW OPERATIONS AVAILABLE", 660, 438, 21, green, "display", 518);
                        typography.draw("AUTHORIZED SECTOR / " + sectorCode(*mission), 660, 476, 16, ink,
                                        "data", 518);
                    }
                }
                if (win && age < 1.2f){
                    const float x = 690 + 520 * age / 1.2f;
                    rect(x, 0, 50, 720, rgba(.36f, .88f, .97f, .12f * (1 - age / 1.2f)));
                }
            } else if (page == M::Archive && f.reviewingIntel() && !f.currentArchiveRecord()){
                typography.draw("AION / MISSION DEBRIEF", 64, 46, 17, green, "data");
                typography.draw("RECOVERED INTEL", 60, 80, 53, ink, "display", 745);
                typography.draw(sectorCode({s.level().chapter, s.level().id}) + " / " + s.level().name, 64, 151,
                                21, teal, "ui", 740);
                line(64, 186, 740, teal);
            } else if (page == M::Archive && f.currentArchiveRecord()){
                const auto e = *f.currentArchiveRecord();
                const auto d = archiveDocument(e);
                const bool paper = physicalDocument(d.kind), personnel = d.kind == DocumentKind::Dossier,
                           journal = d.kind == DocumentKind::Journal;
                const auto darkInk = rgb(44, 40, 33), paperAccent = rgb(121, 62, 44);
                const auto textInk = paper ? darkInk : ink;
                const auto accent = paper                                  ? paperAccent
                                    : d.kind == DocumentKind::Signal       ? violet
                                    : d.kind == DocumentKind::Surveillance ? amber
                                    : d.kind == DocumentKind::Achievement  ? rgb(119, 227, 175)
                                                                           : teal;
                const auto bodyIndex = std::min(f.documentPage(), d.pages.size() - 1);
                art(assets_, "ui_logo", 32, 14, 170, 74, false);
                typography.draw("ARCHIVE / " + std::string(administrativeRecord(e) ? "ADMINISTRATIVE RECORD"
                                                                                   : documentTypeName(d.kind)),
                                224, 34, 20, teal, "data", 1000);
                typography.draw(documentSource(e) + " / RECOVERED RECORD", 226, 61, 14, muted, "data", 1000);
                line(40, 100, 1200, teal);
                rect(34, 112, 258, 484, rgba(.025f, .06f, .09f, .90f));
                typography.draw(f.reviewingIntel() ? "MISSION INTEL" : "DOCUMENT INDEX", 48, 126, 17, teal,
                                "data", 230);
                line(48, 153, 230, muted);
                typography.draw(two(f.archivePage() + 1) + " / " + two(f.archivePageCount()), 164, 480, 15,
                                muted, "data", 140, false, true, true);
                typography.draw("AUTHORIZED RECORDS", 48, 522, 13, muted, "data", 224);
                typography.draw("SOURCE PRESERVED", 48, 548, 13, muted, "data", 224);
                const bool admin = administrativeRecord(e);
                const auto number = documentNumber(e);
                const std::string ref = "AION / " + two(number);
                const auto type = admin ? "ADMINISTRATIVE RECORD" : documentTypeName(d.kind);
                if (paper){
                    auto *sheet = assets_.bitmap("ui_archive_papers");
                    const int sx = personnel || journal ? 0 : 887, sy = journal || admin ? 444 : 0;
                    const int flip =
                        (journal || personnel) && (number + bodyIndex) % 2 ? ALLEGRO_FLIP_VERTICAL : 0;
                    al_draw_scaled_bitmap(sheet, sx, sy, 887, 443, 306, 116, 936, 468, flip);
                    const auto formInk = journal     ? rgb(104, 66, 38)
                                         : admin     ? rgb(35, 67, 101)
                                         : personnel ? rgb(55, 74, 55)
                                                     : rgb(33, 77, 89);
                    const auto department = journal     ? "PRIVATE WORKSPACE"
                                            : admin     ? "RECORDS DIVISION"
                                            : personnel ? "PERSONNEL REGISTER"
                                                        : "RESEARCH DIVISION";
                    typography.draw(ref + "   /   " + department, 402, 146, 16, formInk, "data", 500);
                    if (!journal){
                        const auto stamp = admin                         ? "ARCHIVED"
                                           : personnel                   ? "REVIEW COPY"
                                           : e.id == "intel.3.6.subject" ? "RESTRICTED"
                                                                         : "CONTROLLED COPY";
                        const float stampX = personnel ? 942.f : 1062.f;
                        al_draw_rectangle(stampX - 88, 145, stampX + 88, 175, accent, 1.5f);
                        typography.draw(stamp, stampX, 160, 15, accent, "data", 156, false, true, true);
                    }
                    if (personnel){
                        rect(389, 195, 130, 170, rgb(128, 104, 77));
                        rect(385, 191, 130, 170, rgb(242, 232, 209));
                        rect(392, 198, 116, 146, rgb(77, 79, 72));
                        if (const auto *portrait = documentPortrait(e))
                            art(assets_, portrait, 392, 198, 116, 146, false);
                        else
                            typography.draw("WITHHELD", 450, 266, 14, rgb(235, 229, 213), "data", 106, false,
                                            true, true);
                        // The wire crosses the upper print edge, after the matte and portrait.
                        art(assets_, "ui_archive_clip", number % 2 ? 380 : 476, 175, 35, 70, false);
                        typography.draw(e.title, 550, 188, 34, textInk, "heading", 600);
                        typography.draw("ROLE     / " + documentRole(e), 552, 239, 18, textInk, "data", 590);
                        line(552, 267, 594, rgb(166, 137, 100));
                        typography.draw("SOURCE   / " + documentSource(e), 552, 277, 18, textInk, "data", 590);
                        line(552, 305, 594, rgb(166, 137, 100));
                        typography.draw("ACCESS   / AUTHORIZED COPY", 552, 315, 17, formInk, "data", 590);
                    } else{
                        typography.draw(e.title, 368, 190, journal ? 36 : 34, textInk, "heading", 802);
                        const auto source =
                            e.id == "intel.h02.experiment" ? "EXPERIMENT 017" : documentSource(e);
                        typography.draw(source + "   /   " + type, 370, 243, 16, formInk, "data", 800);
                        if (!journal)
                            line(366, 272, 792, formInk);
                    }
                } else{
                    art(assets_, "ui_archive_screen", 304, 116, 940, 470, false);
                    typography.draw(ref + "   /   " + type, 357, 148, 16, accent, "data", 820);
                    typography.draw(e.title, 357, 175, 34, ink, "heading", 860);
                    typography.draw(documentSource(e) + " / VERIFIED EXPORT", 357, 220, 16, muted, "data", 860);
                    line(357, 247, 822, accent);
                    if (d.kind == DocumentKind::Signal){
                        rect(357, 260, 822, 76, rgb(31, 28, 56));
                        // This is an archival transcript; do not fabricate waveform measurements.
                        typography.draw("CARRIER DATA / TRANSCRIPT ONLY", 374, 274, 17, accent, "data", 822);
                        typography.draw("Original waveform unavailable in this export.", 374, 301, 17, muted,
                                        "ui", 822);
                    } else if (d.kind == DocumentKind::Surveillance){
                        rect(357, 260, 822, 76, rgb(46, 37, 31));
                        typography.draw("SECURITY BUFFER / EVENT EXTRACT", 374, 274, 17, accent, "data", 822);
                        typography.draw("Archived text record / camera imagery not included.", 374, 301, 17,
                                        muted, "ui", 822);
                    } else{
                        rect(357, 260, 822, 76,
                             d.kind == DocumentKind::Achievement ? rgb(15, 43, 39) : rgb(15, 37, 43));
                        typography.draw(d.kind == DocumentKind::Diagnostic ? "LOCAL CONTROL RECORD"
                                                                           : "SERVICE HISTORY",
                                        374, 274, 17, accent, "data", 822);
                        typography.draw("READ ONLY / RECORD INTEGRITY PRESERVED", 374, 301, 16, muted, "data",
                                        822);
                    }
                }
                const float bx = journal ? 389.f : paper ? 368.f : 357.f;
                const float by = personnel ? 369.f : paper ? 294.f : 345.f;
                typography.draw(d.heading, bx, by, 17, accent, "data", 820);
                line(bx, by + 25, journal ? 710 : 786, paper ? rgb(163, 146, 122) : rgb(42, 83, 94));
                float y = by + 32;
                for (const auto &text : d.pages[bodyIndex]){
                    typography.draw(text, bx, y, personnel ? 17 : 19, textInk, "ui", journal ? 710.f : 786.f);
                    y += personnel ? 23 : 27;
                }
                if (paper && !personnel)
                    typography.draw(journal ? "PRIVATE RECORD / PRESERVED ORIGINAL"
                                    : admin ? "ACCESS / AUTHORIZED COPY"
                                            : "AION / CONTROLLED FACSIMILE",
                                    bx, 524, 14, accent, "data", 690);
                typography.draw(two(bodyIndex + 1) + " / " + two(d.pages.size()), 766.5f, 628, 17, teal, "data",
                                105, false, true, true);
            } else if (page == M::Controls){
                art(assets_, "ui_manual", 0, 180, 620, 480);
                gradient(400, 180, 220, 480, .3f);
                art(assets_, "ui_logo", 42, 22, 190, 85, false);
                typography.draw("FIELD MANUAL", 248, 43, 14, muted, "data");
                typography.draw("CONTROLS", 48, 116, 58, ink, "display");
                const char *keys[] = {"W A S D", "R", "E", "F", "SPACE", "P / ESC"};
                const char *labels[] = {"MOVEMENT", "REWIND TIME",  "INTERACT",
                                        "INSPECT",  "ANALYZE TIME", "PAUSE"};
                const char *desc[] = {"Move your character.",
                                      "Return to the start of the loop.",
                                      "Operate a nearby switch.",
                                      "Inspect nearby. Tab cycles targets.",
                                      "Freeze / resume while inspecting.",
                                      "Pause; Esc closes inspection first."};
                for (int i = 0; i < 6; ++i){
                    float y = 56 + i * 84.f;
                    line(650, y, 580, teal);
                    typography.draw(labels[i], 652, y + 11, 23, teal, "display");
                    rect(652, y + 43, 126, 30, al_map_rgb(17, 46, 62));
                    typography.draw(keys[i], 663, y + 49, 17, ink, "data", 104);
                    typography.draw(desc[i], 793, y + 47, 19, ink, "ui", 425);
                }
                typography.draw("CORE SYSTEM / ECHO", 652, 570, 26, violet, "display");
                typography.draw("Echoes replay actions, then hold position.", 652, 612, 19, ink, "ui", 580);
            } else if (page == M::About){
                art(assets_, "ui_logo", 42, 22, 190, 85, false);
                typography.draw("PROJECT / CREDITS", 248, 43, 14, muted, "data");
                typography.draw("ABOUT", 48, 116, 58, ink, "display");
                line(48, 198, 610, teal);
                typography.draw("CHRONO HEIST", 48, 226, 34, teal, "heading", 610);
                typography.draw("A time-rewind cooperative puzzle game.", 48, 279, 23, ink, "ui", 630);
                typography.draw("NTHU / I2P II FINAL PROJECT", 48, 331, 20, muted, "data", 620);
                typography.draw("C++17 / Allegro 5", 48, 378, 23, ink, "ui", 610);
                typography.draw("Typefaces: Chakra Petch, Rajdhani, Share Tech Mono", 48, 426, 18, ink, "ui",
                                640);
                typography.draw("Font licenses: assets/fonts/", 48, 462, 18, muted, "ui", 630);
                typography.draw("Project credits and build guide: README.md", 48, 500, 18, muted, "ui", 630);
            } else if (page == M::NewGame || page == M::Exit){
                art(assets_, "ui_logo", 44, 30, 190, 85, false);
                typography.draw(page == M::NewGame ? "NEW GAME?" : "EXIT GAME?", 54, 169, 72, ink, "display",
                                510);
                line(60, 255, 480, page == M::NewGame ? amber : teal);
                typography.draw(page == M::NewGame ? (f.timelineEnabled() ? "Begin a new operation timeline."
                                                                          : "Reset current profile progress.")
                                                   : "Leave Chrono Heist?",
                                60, 331, 22, ink, "ui", 490);
                if (page == M::NewGame)
                    typography.draw(f.timelineEnabled()
                                        ? "Previous timelines and ending records are retained."
                                        : "Accounts and settings are retained. Return to Operation Center.",
                                    60, 375, 17, muted, "ui", 490);
            } else{
                art(assets_, "ui_logo", 42, 22, 190, 85, false);
                typography.draw("OPERATIONS / ARCHIVE", 248, 43, 14, muted, "data");
                const char *title = page == M::Start      ? "OPERATION CENTER"
                                    : page == M::Chapters ? "CAMPAIGN"
                                    : page == M::Archive  ? "ARCHIVE"
                                    : page == M::Levels ? (f.chapter == 0 ? "TRAINING CENTER" : "LEVEL SELECT")
                                    : page == M::Authentication ? "AGENT ACCESS"
                                    : page == M::Registration   ? "REGISTER AGENT"
                                    : page == M::Profile        ? "AGENT PROFILE"
                                    : page == M::ChangePassword ? "CHANGE ACCESS CODE"
                                    : page == M::DeleteAccount  ? "DELETE AGENT"
                                                                : "SETTINGS";
                typography.draw(title, 48, 116, 58, ink, "display");
                if (f.accountPage()){
                    typography.draw(page == M::DeleteAccount ? "IRREVERSIBLE / THIS AGENT ONLY"
                                                             : "LOCAL AUTHENTICATION / OFFLINE",
                                    62, 190, 16, teal, "data", 650);
                    if (!f.auth.message.empty())
                        typography.draw(f.auth.message, 62, 635, 18, f.auth.error ? red : green, "ui", 1100);
                    typography.draw("ID: 3-24 ASCII / CODE: 8-64 PRINTABLE ASCII", 760, 250, 18, muted, "data",
                                    460);
                    typography.draw("Only the agent ID can be remembered.", 760, 285, 19, ink, "ui", 460);
                    typography.draw(page == M::DeleteAccount
                                        ? "WARNING: deletes this agent and its saved progress."
                                        : "Local profiles use independent saved progress.",
                                    760, 318, 19, amber, "ui", 460);
                    typography.draw("TAB / UP / DOWN SELECT; LEFT / RIGHT EDIT", 760, 356, 16, muted, "data",
                                    460);
                }
                if (page == M::Profile){
                    typography.draw(f.agent.empty() ? "GUEST SESSION" : "AGENT / " + f.agent, 62, 245, 32, teal,
                                    "heading", 650);
                    typography.draw(f.persistent() ? "Progress and preferences are saved locally."
                                                   : "Progress is session only.",
                                    62, 305, 21, amber, "ui", 650);
                }
                if (page == M::Start){
                    rect(752, 235, 480, 350, rgba(.03f, .05f, .09f, .96f));
                    line(752, 235, 480, teal);
                    typography.draw("RECOMMENDED / " + f.resume().str(), 772, 252, 16, teal, "data", 440);
                    typography.draw(levelName(f, f.resume()), 772, 283, 26, ink, "display", 440);
                    if (!f.developer()){
                        const auto mission = f.pendingMission(), training = f.nextTraining();
                        typography.draw("PENDING MISSION / " +
                                            (mission ? mission->str() : std::string("COMPLETE")),
                                        772, 344, 18, muted, "data", 440);
                        if (mission)
                            typography.draw(f.accessLabel(*mission), 772, 374, 17, amber, "data", 440);
                        typography.draw("NEXT TRAINING / " +
                                            (training ? training->str() : std::string("COMPLETE")),
                                        772, 425, 18, muted, "data", 440);
                        typography.draw("QUALIFICATIONS / " + two(f.qualificationCount()) + " OF 14", 772, 478,
                                        18, teal, "data", 440);
                        rect(772, 514, 440, 5, rgb(40, 58, 74));
                        rect(772, 514, 440 * float(f.qualificationCount()) / 14.f, 5, green);
                        const auto campaign = std::count_if(
                            f.catalog().levels.begin(), f.catalog().levels.end(), [&](const LevelData &l){
                                return l.chapter >= 1 && l.chapter <= 9 && f.completed({l.chapter, l.id});
                            });
                        const auto total =
                            std::count_if(f.catalog().levels.begin(), f.catalog().levels.end(),
                                          [](const LevelData &l){ return l.chapter >= 1 && l.chapter <= 9; });
                        typography.draw("CAMPAIGN / " + two(campaign) + " OF " + two(total), 772, 538, 18,
                                        muted, "data", 440);
                    } else
                        typography.draw("DEVELOPER / NO SAVE", 772, 344, 18, amber, "data", 440);
                }
                if (page == M::Archive){
                    rect(48, 244, 1184, 314, rgba(.025f, .05f, .085f, .96f));
                    line(48, 244, 1184, teal);
                    {
                        if (f.archiveSection() == ArchiveSection::Timeline){
                            const auto rows = f.timelineArchive();
                            if (f.timelinePanel() != TimelinePanel::List){
                                const auto panel = f.timelinePanel();
                                const auto i = f.timelineIndex().value_or(0);
                                const std::string name = i < rows.size() && !rows[i].name.empty()
                                                             ? rows[i].name
                                                             : "TIMELINE " + two(i + 1);
                                typography.draw(name, 68, 258, 25, ink, "heading", 900);
                                if (panel == TimelinePanel::Detail){
                                    typography.draw("BRANCH FROM CHECKPOINT", 450, 270, 17, teal, "data", 700);
                                    if (i < rows.size() && rows[i].checkpoints.empty())
                                        typography.draw("No decision checkpoints recorded.", 450, 317, 20,
                                                        muted, "ui", 700);
                                    if (i < rows.size())
                                        typography.draw("TRAINING " + two(rows[i].completedTraining) +
                                                            " / OPERATIONS " + two(rows[i].completedMissions),
                                                        68, 485, 17, muted, "data", 900);
                                } else
                                    typography.draw(
                                        panel == TimelinePanel::Rename ? "Enter a timeline name."
                                        : panel == TimelinePanel::Delete
                                            ? "Permanently remove this timeline? Collections are retained."
                                        : panel == TimelinePanel::Switch
                                            ? "Synchronize this timeline?"
                                            : "Create a new timeline from this checkpoint?",
                                        68, 400, 22, ink, "ui", 1100);
                            }
                            if (rows.empty())
                                typography.draw("No timeline records available.", 68, 280, 23, muted, "ui",
                                                1050);
                        } else{
                            const auto entries = f.archive(f.archiveSection());
                            const auto earned = std::count_if(entries.begin(), entries.end(),
                                                              [](const ArchiveView &e){ return e.unlocked; });
                            typography.draw("AUTHORIZED RECORDS", 850, 275, 18, teal, "data", 350);
                            typography.draw(two(earned), 850, 315, 62, ink, "display", 350);
                            typography.draw("Select an available record to read.", 850, 402, 20, muted, "ui",
                                            350);
                            if (entries.empty())
                                typography.draw("No records available.", 68, 280, 23, muted, "ui", 700);
                        }
                        if (f.timelinePanel() == TimelinePanel::List)
                            typography.draw(two(f.archivePage() + 1) + " / " + two(f.archivePageCount()), 428,
                                            572, 15, muted, "data", 180, false, true);
                    }
                }
                if (page == M::Settings){
                    rect(48, 208, 1184, 447, rgba(.03f, .05f, .09f, .91f));
                    typography.draw(f.selected < 4 ? "CATEGORY / A-D SWITCH / S OR ENTER TO EDIT"
                                                   : "OPTION / A-D ADJUST / W TO RETURN TO CATEGORY",
                                    76, 192, 14, teal, "data", 1100);
                    const char *notes[] = {audioReady_ ? "EFFECTS ONLINE / A-D OR DRAG TRACK"
                                                       : "SILENT MODE / SAVED VALUES / A-D OR DRAG TRACK",
                                           "F11 TOGGLES BORDERLESS / VSYNC APPLIES ON NEXT START",
                                           "Reduced disables full-scene flash overlays; local effects remain.",
                                           "Restore default preferences; progress is unaffected."};
                    typography.draw(notes[f.settingsTab], 76, 623, 17, amber, "ui", 1100);
                    if (f.settingsTab == 1)
                        typography.draw(std::string("CURRENT START: ") + (vsync_ ? "ON" : "OFF") +
                                            " / REPORTED " + std::to_string(p.reportedVsync()),
                                        76, 532, 17, teal, "data", 1100);
                }
            }
        }
        if (page == M::Chapters){
            typography.draw("QUALIFICATIONS / " + two(f.qualificationCount()) + " OF 14", 460, 190, 15, green,
                            "data", 330);
            typography.draw("MAIN CAMPAIGN", 460, 225, 13, teal, "data", 280);
            line(650, 233, 582, rgb(43, 70, 88));
            const auto &all = f.catalog().levels;
            std::size_t cleared = 0, total = 0;
            for (const auto &l : all)
                if (l.chapter >= 1 && l.chapter <= 9){
                    ++total;
                    if (f.completed({l.chapter, l.id}))
                        ++cleared;
                }
            typography.draw("CAMPAIGN PROGRESS  /  " + two(cleared) + " OF " + two(total), 875, 120, 16, muted,
                            "data", 357);
            rect(875, 148, 357, 4, rgb(40, 58, 74));
            if (total)
                rect(875, 148, 357 * float(cleared) / float(total), 4, green);
        }
        if (page == M::Levels){
            if (f.chapter == 0){
                typography.draw("AION / SIMULATION & CALIBRATION", 48, 177, 16, teal, "data", 770);
                typography.draw("TRAINING / 0-" + std::to_string(f.trainingPage() * 5 + 1) + " TO 0-" +
                                    std::to_string(std::min((f.trainingPage() + 1) * 5, f.levels(0).size())) +
                                    "   |   0-15 OPTIONAL",
                                48, 210, 15, muted, "data", 770);
                typography.draw("QUALIFICATIONS / " + two(f.qualificationCount()) + " OF 14", 850, 120, 16,
                                green, "data", 366);
                rect(850, 149, 366, 4, rgb(40, 58, 74));
                rect(850, 149, 366 * float(f.qualificationCount()) / 14.f, 4, green);
                rect(834, 166, 398, 480, rgba(.03f, .05f, .09f, .96f));
                if (!f.returnMissionAvailable()){
                    if (auto mission = f.pendingMission()){
                        typography.draw("PENDING MISSION / " + mission->str(), 850, 183, 15, teal, "data", 360);
                        typography.draw(f.accessLabel(*mission), 850, 207, 14, amber, "data", 360);
                    } else
                        typography.draw("PENDING MISSION / COMPLETE", 850, 192, 15, green, "data", 360);
                }
                typography.draw("PAGE " + std::to_string(f.trainingPage() + 1) + " / " +
                                    std::to_string(f.trainingPageCount()),
                                428, 569, 16, ink, "data", 200, false, true);
            } else{
                rect(834, 238, 398, 408, rgba(.03f, .05f, .09f, .96f));
                if (f.trainingPageCount() > 1)
                    typography.draw("PAGE " + std::to_string(f.trainingPage() + 1) + " / " +
                                        std::to_string(f.trainingPageCount()),
                                    428, 569, 16, ink, "data", 200, false, true);
            }
            line(834, 238, 398, teal);
            typography.draw("OPERATION / BRIEF", 850, 252, 15, teal, "data");
            const auto ls = f.visibleLevels();
            if (f.selected < ls.size()){
                const auto &l = *ls[f.selected];
                const LevelID id{l.chapter, l.id};
                const bool access = f.unlocked(id);
                typography.draw("SECTOR / " + sectorCode(id), 850, 282, 15, muted, "data");
                typography.draw(access ? l.name : "ACCESS DENIED", 850, 307, 28, access ? ink : muted,
                                "display", 360);
                line(850, 351, 366, rgb(43, 70, 88));
                if (access){
                    typography.draw(l.chapter == 0 ? "EILEEN / TRAINING BRIEF" : "OPERATION BRIEFING", 850, 366,
                                    14, teal, "data", 360);
                    const auto route = l.chapter == 9 && l.id == 3 && !f.developer()
                                           ? f.timelineStory().resolvedEnding()
                                           : std::optional<Ending>{};
                    const auto *variant = route ? LevelCatalog::finale(f.catalog(), *route) : nullptr;
                    const auto brief = missionBrief(variant ? *variant : l);
                    auto wrapped = [&](const std::string &value, float y, int size, bool bullet){
                        const auto lines = missionBriefLines(value, 42);
                        for (std::size_t i = 0; i < lines.size(); ++i){
                            if (bullet && i == 0)
                                typography.draw("-", 850, y, size, teal, "ui", 16);
                            typography.draw(lines[i], bullet ? 870 : 850, y, size, ink, "ui",
                                            bullet ? 340 : 360);
                            y += 15;
                        }
                        return y;
                    };
                    wrapped(brief.situation, 386, 16, false);
                    const int heading = missionBriefLines(brief.situation, 42).size() == 1 ? 410 : 420;
                    typography.draw(l.chapter == 0 && l.id >= 4 ? "GUIDED PRACTICE / EXIT"
                                                                : "PRIMARY OBJECTIVES",
                                    850, heading, 14, teal, "data");
                    float objectiveY = heading + 18;
                    for (const auto &objective : brief.objectives){
                        objectiveY = wrapped(objective, objectiveY, 15, true) + 1;
                    }
                    // Read actual temporal limits; zero and unlimited are distinct.
                    typography.draw("TEMPORAL CONSTRAINTS", 850, 531, 13, teal, "data", 360);
                    typography.draw(temporalConstraintLine(variant ? *variant : l), 850, 550, 14, ink, "data",
                                    360);
                    // Status is already displayed on the selected level row.
                } else{
                    typography.draw(f.accessLabel(id), 850, 390, 18, amber, "data", 360);
                    if (f.access(id) == MenuFlow::Access::ContentPending)
                        typography.draw("Sector data is not yet available.", 850, 425, 18, muted, "ui", 360);
                    else if (f.access(id) == MenuFlow::Access::TrainingRequired){
                        if (auto target = f.missingQualification(id))
                            typography.draw("Required calibration / " + target->str(), 850, 425, 18, muted,
                                            "ui", 360);
                    } else if (auto prev = LevelCatalog::predecessor(f.catalog(), id))
                        typography.draw("Complete sector " + prev->str(), 850, 425, 18, muted, "ui", 360);
                    drawLockBadge(1033, 528, 46.f);
                }
            } else
                typography.draw("SELECT A SECTOR", 850, 307, 24, muted, "display", 360);
        }
        const auto bs = buttons(f, s, p);
        const auto mouse = view.fromPixel(input.mousePosition());
        // Same geometry is used for hit testing in the controller.
        for (std::size_t i = 0; i < bs.size(); ++i){
            const auto &b = bs[i];
            const auto r = b.rect;
            const bool selected = f.selected == i;
            const bool hover = mouse && r.contains(*mouse);
            const bool tab = (b.action == A::Tab && b.value == f.settingsTab) ||
                             (b.action == A::ArchiveSection && b.value == int(f.archiveSection()));
            const bool reset = b.action == A::NewGame || b.action == A::Reset;
            const bool destructive =
                b.action == A::DeleteAccount || b.action == A::ConfirmDelete ||
                (b.action == A::TimelineRequest && b.value == int(TimelinePanel::Delete)) ||
                (b.action == A::TimelineConfirm && f.timelinePanel() == TimelinePanel::Delete);
            const bool hoverOnly = b.enabled && hover && !selected && !tab;
            const auto accent = !b.enabled        ? muted
                                : destructive     ? red
                                : reset           ? amber
                                : tab || selected ? teal
                                : hoverOnly       ? rgb(95, 168, 184)
                                                  : muted;
            const auto base = (!b.enabled)        ? rgba(.09f, .13f, .19f, .9f)
                              : (selected || tab) ? rgba(.06f, .23f, .31f, .95f)
                                                  : rgba(.05f, .10f, .17f, .92f);
            const float x = r.position.x, y = r.position.y, w = r.size.x, h = r.size.y, cut = 18;
            const bool active = (b.enabled || (page == M::Levels && b.action == A::Level)) && (selected || tab);
            if (page == M::Chapters && (b.action == A::Chapter || b.action == A::TrainingCenter)){
                const int chapterValue = b.action == A::TrainingCenter ? 0 : b.value;
                const bool training = b.action == A::TrainingCenter || chapterValue == 0,
                           auxiliary = chapterValue >= 10;
                const auto tag = training             ? "CH 00 / TRAINING"
                                 : chapterValue == 99 ? "DEVELOPER"
                                 : chapterValue == 10 ? "RESTRICTED"
                                                      : "CHAPTER " + two(chapterValue);
                const auto signal = !b.enabled ? muted : training ? teal : auxiliary ? violet : muted;
                const auto ls = f.levels(chapterValue);
                const auto cleared = std::count_if(
                    ls.begin(), ls.end(), [&](const LevelData *l){ return f.completed({l->chapter, l->id}); });
                const bool access = b.enabled;
                const auto status = access ? green : muted;
                rect(x, y, w, h, active ? rgba(.065f, .17f, .24f, .98f) : rgba(.035f, .065f, .11f, .94f));
                al_draw_rectangle(x, y, x + w, y + h,
                                  active      ? teal
                                  : hoverOnly ? rgb(95, 168, 184)
                                              : rgb(42, 65, 83),
                                  view.strokeWidth(1.f));
                rect(x, y, 3, h, active ? teal : signal);
                if (training){
                    const float infoX = x + 16;
                    typography.draw(tag, infoX, y + 8, 12, teal, "data", 170);
                    typography.draw(b.label, infoX, y + 20, 23, ink, "heading", w - 32);
                    typography.draw("QUALIFICATION / SIMULATION", infoX, y + 45, 11, muted, "data", w - 32);
                    rect(infoX, y + h - 7, w - 32, 3, rgb(40, 58, 74));
                    rect(infoX, y + h - 7, (w - 32) * float(f.qualificationCount()) / 14.f, 3, green);
                } else if (auxiliary){
                    typography.draw(tag, x + 15, y + 5, 12, signal, "data", w - 30);
                    typography.draw(b.label, x + 15, y + 20, 19, ink, "heading", w - 30);
                    typography.draw(b.detail, x + 15, y + 39, 11, status, "data", w - 30);
                    if (!access)
                        drawLockBadge(x + w - 28, y + h * .5f - 2, 24.f);
                } else{
                    if (access)
                        typography.draw(two(b.value), x + w - 78, y + 7, 48, rgb(35, 59, 77), "display", 65);
                    typography.draw(tag, x + 15, y + 7, 12, active ? teal : muted, "data", 200);
                    typography.draw(b.label, x + 15, y + 23, 24, b.enabled ? ink : muted, "heading", w - 90);
                    typography.draw(b.detail, x + 15, y + 50, 12, status, "data", w - 30);
                    const float track = w - 30;
                    rect(x + 15, y + h - 9, track, 3, rgb(40, 58, 74));
                    if (!ls.empty())
                        rect(x + 15, y + h - 9, track * float(cleared) / float(ls.size()), 3, status);
                    if (!access)
                        drawLockBadge(x + w - 44, y + 37, 39.f);
                }
                if (active){
                    rect(x + w - 22, y, 22, 2, teal);
                    rect(x + w - 2, y, 2, 12, teal);
                }
                continue;
            }
            if (b.action == A::TrainingPage || b.action == A::ArchivePage || b.action == A::DocumentPage){
                rect(x, y, w, h, base);
                al_draw_rectangle(x, y, x + w, y + h, accent, view.strokeWidth(1.f));
                const float cx = x + w * .5f, cy = y + h * .5f;
                const float dir = b.value < 0 ? -1.f : 1.f;
                al_draw_filled_triangle(cx - dir * 5, cy - 7, cx + dir * 6, cy, cx - dir * 5, cy + 7, accent);
                continue;
            }
            if (page == M::Archive && f.currentArchiveRecord() && b.action == A::ArchiveRecord){
                const auto entries = f.archive(f.archiveSection());
                const auto record = f.currentArchiveRecord();
                const bool current = b.value >= 0 && std::size_t(b.value) < entries.size() &&
                                     entries[std::size_t(b.value)].id == record->id;
                rect(x, y, w, h, current ? rgb(17, 56, 70) : rgb(13, 28, 40));
                al_draw_rectangle(x, y, x + w, y + h, current || selected || hover ? teal : rgb(35, 58, 72),
                                  view.strokeWidth(1.f));
                if (current)
                    rect(x, y, 3, h, teal);
                if (!b.enabled)
                    drawLockBadge(x + 17, y + h * .5f - 4, 19.f);
                typography.draw(b.label, x + 32, y + h * .5f, 17, b.enabled ? ink : muted, "ui", w - 42, false,
                                false, true);
                continue;
            }
            const auto right = active ? rgba(.04f, .12f, .19f, .86f) : rgba(.035f, .075f, .13f, .65f);
            // Use the main-menu symmetric chamfer shape for every standard button.
            const float c = std::min(10.f, h * .25f);
            const std::vector<Vec2f> corners{{x + c, y},         {x + w - c, y},     {x + w, y + c},
                                             {x + w, y + h - c}, {x + w - c, y + h}, {x + c, y + h},
                                             {x, y + h - c},     {x, y + c}};
            ALLEGRO_VERTEX panel[10]{};
            panel[0] = {x + w * .5f, y + h * .5f, 0, 0, 0, base};
            for (std::size_t j = 0; j <= corners.size(); ++j){
                const auto pt = corners[j % corners.size()];
                panel[j + 1] = {pt.x, pt.y, 0, 0, 0, pt.x < x + w * .5f ? base : right};
            }
            al_draw_prim(panel, nullptr, nullptr, 0, int(corners.size() + 2), ALLEGRO_PRIM_TRIANGLE_FAN);
            const float pulse = .5f + .5f * std::sin(float(al_get_time()) * 3);
            // A closed polygon with joined edges avoids gaps at chamfers. Work in
            // logical units, but keep the final outline at least two physical pixels.
            float outline[16]{};
            for (std::size_t j = 0; j < corners.size(); ++j){
                outline[2 * j] = corners[j].x;
                outline[2 * j + 1] = corners[j].y;
            }
            const auto count = static_cast<int>(corners.size());
            if (active)
                for (float thick : {7.f, 4.f, 2.f}){
                    const float alpha = .045f + .02f * pulse;
                    al_draw_polygon(outline, count, ALLEGRO_LINE_JOIN_ROUND,
                                    rgba(accent.r, accent.g, accent.b, alpha), view.strokeWidth(thick), 0.f);
                }
            al_draw_polygon(outline, count, ALLEGRO_LINE_JOIN_ROUND, accent, view.strokeWidth(1.f), 0.f);
            if (active){
                const bool field = b.action == A::Field;
                const float ax =
                    x + (field ? 13.f : 9.f) + (field ? 2.f : 1.f) * std::sin(float(al_get_time()) * 4);
                const float half = field ? 6.f : 4.5f;
                al_draw_filled_triangle(ax, y + h * .5f - half, ax + (field ? 10.f : 8.f), y + h * .5f, ax,
                                        y + h * .5f + half, teal);
                const float sx =
                    x + cut + std::max(0.f, w - cut - 48) * std::fmod(float(al_get_time()) * .48f, 1.f);
                rect(sx, y + h - 4, 36, 2, rgba(.37f, .89f, .97f, .6f));
            }
            if (b.action == A::Field){
                typography.draw(b.label, x + 34, y + 7, 14, accent, "data", w - 60);
                const auto shown =
                    f.auth.visible(std::size_t(b.value), selected && std::fmod(al_get_time(), 1.0) < .55);
                typography.draw(shown, x + 34, y + 26, 21, ink, "ui", w - 64);
                continue;
            }
            const bool lockedLevel = page == M::Levels && b.action == A::Level && !b.enabled;
            const int labelSize = page == M::Archive && f.currentArchiveRecord() ? 16
                                  : b.action == A::ArchiveSection                ? 17
                                  : page == M::Victory                           ? 21
                                  : b.action == A::Back && w < 400               ? 21
                                                                                 : 25;
            const float lockSpace = lockedLevel ? 64.f : 0.f;
            const float detailWidth =
                b.detail.empty() ? 0 : std::min(b.action == A::TimelineOpen ? 360.f : 225.f, r.size.x * .32f);
            typography.draw(b.label, x + 24, y + h * .5f, labelSize,
                            b.enabled ? (reset || destructive ? accent
                                         : active             ? ink
                                                              : rgb(177, 199, 216))
                                      : muted,
                            "menu", w - detailWidth - 35 - lockSpace, active, false, true);
            if (page == M::Settings && f.settingsTab == 0 && b.action == A::Adjust && b.value >= 0 &&
                b.value < 4){
                const float y = r.position.y + 26, x = VolumeDrag::trackX, w = VolumeDrag::trackWidth;
                const float progress = f.personal.volume[std::size_t(b.value)] / 100.f;
                rect(x, y, w, 8, al_map_rgb(45, 75, 100));
                rect(x, y, w * progress, 8, teal);
                rect(x + w * progress - 3, y - 5, 6, 18, ink);
                typography.draw(b.detail, 1090, r.position.y + h * .5f, 20, accent, "data", 95, false, false,
                                true);
            } else if (!b.detail.empty()){
                const int detailSize = page == M::Start && b.action == A::Resume ? 20 : 15;
                typography.draw(b.detail, r.position.x + r.size.x - detailWidth - 8 - lockSpace,
                                r.position.y + h * .5f, detailSize, accent, "data", detailWidth, false, false,
                                true);
            }
            if (lockedLevel)
                drawLockBadge(x + w - 47, y + h * .5f - 2, std::min(24.f, h * .77f));
        }
        if (!f.status.empty())
            typography.draw(f.status, 48, 654, 15, amber, "ui", 1170);
        if (page == M::Pause){
            typography.draw("W / S  SELECT    ENTER  CONFIRM", 65, 607, 15, muted, "data");
            typography.draw("P / ESC  RESUME", 65, 633, 15, muted, "data");
        } else{
            line(40, 674, 1200, muted);
            typography.draw(f.accountPage() ? "TAB / UP / DOWN SELECT   ENTER CONFIRM   TYPE IN FIELD"
                            : page == M::Archive && f.currentArchiveRecord()
                                ? "W / S SELECT   A / D OR WHEEL PAGE   ENTER CONFIRM   MOUSE CLICK"
                            : page == M::Levels && (f.chapter == 0 || f.trainingPageCount() > 1)
                                ? "W / S SELECT   A / D PAGE   ENTER CONFIRM   MOUSE CLICK"
                                : "W / S SELECT   A / D ADJUST OR CATEGORY   ENTER CONFIRM   MOUSE CLICK",
                            48, 682, 14, muted, "data", 1050);
            typography.draw("ESC / BACK", 1100, 682, 14, muted, "data", 140);
        }
    }
} // namespace chrono
