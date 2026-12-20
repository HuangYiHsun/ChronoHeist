#include "Gameplay/AllegroGameplay.h"

#include <cctype>
#include "Levels/StationScenery.h"
#include "Levels/MissionBrief.h"
#include "Narrative/TerminalProfile.h"
#include "Gameplay/TerminalLayout.h"
#include "AccountManager.h"
#include "Audio/AudioManager.h"
#include "Audio/Score.h"
#include "Audio/GameplayAudio.h"
#include "Gameplay/ProfileStorage.h"
#include "SettingsManager.h"
#include "SaveManager.h"
#include "Gameplay/GameplaySession.h"
#include "Gameplay/AllegroGameMenu.h"
#include "Gameplay/AllegroNarrativeRenderer.h"
#include "Gameplay/VolumeDrag.h"
#include "Gameplay/TemporalDistortion.h"
#include "Gameplay/AllegroActorRenderer.h"
#include "Gameplay/AllegroMechanismRenderer.h"
#include "Mechanisms/TimedSwitch.h"
#include "Mechanisms/SequenceLock.h"
#include "Mechanisms/LaserBarrier.h"
#include "Platform/AllegroPlatform.h"
#include "Platform/AllegroViewport.h"
#include "Platform/AllegroAssetManager.h"
#include "Mechanisms/PressurePlate.h"
#include "Mechanisms/Switch.h"
#include "Mechanisms/Door.h"

#include <allegro5/allegro_primitives.h>
#include <algorithm>
#include <cmath>
#include <functional>
#include <cstdint>
#include <set>
#include <string>
#include <iostream>
#include <utility>
#include <unordered_map>
#include <iomanip>
#include <sstream>

namespace chrono {
    namespace {
        using State = GameplaySession::State;

        void fill(const FloatRect &r, ALLEGRO_COLOR c){
            al_draw_filled_rectangle(r.position.x, r.position.y, r.position.x + r.size.x,
                                     r.position.y + r.size.y, c);
        }

        ALLEGRO_COLOR tint(Color c){
            // Allegro defaults to premultiplied alpha blending.
            const float a = c.a / 255.f;
            return al_map_rgba_f(c.r / 255.f * a, c.g / 255.f * a, c.b / 255.f * a, a);
        }

        void drawCoreOrder(AllegroAssetManager &assets, const Viewport &view, const NarrativePlayback &n){
            AllegroViewScope scope(view);
            const bool release = *n.corePreview() == "release";
            const auto &story = n.story();
            fill({{0, 0}, {1280, 720}}, tint({0, 0, 0, 175}));
            fill({{230, 174}, {820, 372}}, tint({10, 24, 36, 255}));
            const auto accent = al_map_rgb(94, 220, 237), white = al_map_rgb(213, 235, 242),
                       amber = al_map_rgb(255, 194, 88);
            fill({{230, 174}, {820, 3}}, accent);
            auto line = [&](float y, int size, ALLEGRO_COLOR color, const char *msg){
                auto font = assets.font("data", size);
#ifdef CHRONO_VISUAL_GATE
                if (al_get_text_width(font, msg) > 748)
                    throw std::runtime_error("core assessment width");
#endif
                al_draw_text(font, color, 266, y, 0, msg);
            };
            line(202, 18, accent, "AION / EXECUTIVE SIGNATURE");
            line(244, 25, white, release ? "Release temporal control" : "Sustain core processing");
            line(301, 18, white,
                 release ? "The crew can leave. Local processing will stop."
                         : "Dependent minds stay online. The loop needs a controller.");
            line(343, 18, white,
                 release ? (story.endingAvailable(Ending::D)
                                ? "EILEEN / A powered host can carry verified minds. Some data will be lost."
                                : "EILEEN / No verified transfer. We lose everyone on this processor.")
                         : (story.endingAvailable(Ending::C)
                                ? "MARA / We can seal the computing sector and move the crew out."
                                : "MARA / No isolation plan. The crew stays inside the loop."));
            const bool fixed = story.decision(StoryDecision::Finale).has_value();
            line(410, 18, amber,
                 !n.coreAllowed() ? "Conflicting order. This timeline already has a signature."
                 : fixed          ? "Existing order. Reconnect this station to resume."
                                  : "Permanent on this timeline. Rewind cannot undo a signature.");
            line(482, 18, accent,
                 !n.coreAllowed() ? "ESC / BACK"
                 : fixed          ? "ENTER / RECONNECT      ESC / BACK"
                                  : "ENTER / SIGN ORDER     ESC / CANCEL");
        }

        void drawTransfer(AllegroAssetManager &assets, const Viewport &view, const TerminalProfile *profile,
                          float t){
            AllegroViewScope scope(view);
            using L = TerminalLayout;
            fill({{0, 0}, {1280, 720}}, tint({0, 0, 0, 175}));
            const auto ink = al_map_rgb(213, 235, 242), cyan = al_map_rgb(94, 220, 237),
                       muted = al_map_rgb(120, 154, 174);

            const auto kind = profile ? profile->kind : TerminalKind::Control;
            auto lineHeight = [&](int size){
                return float(al_get_font_line_height(assets.font("data", size)));
            };
            auto lines = [&](const char *value, int size, float width, int count){
                auto *font = assets.font("data", size);
                auto result = terminalLines(value, width, count, [&](const std::string &str){
                    return al_get_text_width(font, str.c_str());
                });
#ifdef CHRONO_VISUAL_GATE
                if (profile && std::string(profile->id) != "stress" &&
                    (result.size() != 1 || result.front() != value))
                    throw std::runtime_error(std::string("terminal fit ") + profile->id + " " + value);
#endif
                return result;
            };
            const auto header = lines(profile ? profile->header : "AION / LOCAL DATA INTERFACE", 18, 620, 2);
            const auto title = lines(profile ? profile->title : "LOCAL RECORD", 25, 620, 2);
            auto blockHeight = [&](int size, std::size_t count){ return (lineHeight(size) + 4) * count - 4; };
            const auto box = terminalLayout(kind, blockHeight(18, header.size()), blockHeight(25, title.size()),
                                            std::max(lineHeight(18), lineHeight(16)));
            auto block = [&](float x, float y, const std::vector<std::string> &content, int size,
                             ALLEGRO_COLOR color){
                for (const auto &str : content){
                    al_draw_text(assets.font("data", size), color, x, y, 0, str.c_str());
                    y += lineHeight(size) + 4;
                }
            };
            // Allegro scissor coordinates are physical pixels, including letterboxing.
            auto decorate = [&](float x, float width, TerminalBand band, auto draw){
                const auto a = view.toPixel({x, band.top}), b = view.toPixel({x + width, band.bottom});
                const int l = int(std::ceil(a.x)), u = int(std::ceil(a.y));
                const int w = int(std::floor(b.x)) - l, h = int(std::floor(b.y)) - u;
                if (w <= 0 || h <= 0)
                    return;
                int ox, oy, ow, oh;
                al_get_clipping_rectangle(&ox, &oy, &ow, &oh);
                al_set_clipping_rectangle(l, u, w, h);
                draw();
                al_set_clipping_rectangle(ox, oy, ow, oh);
            };
            fill({{300, box.top}, {680, box.bottom - box.top}}, al_map_rgb(9, 23, 34));
            al_draw_rectangle(300, box.top, 980, box.bottom, cyan, 1.5f);
            block(330, box.header, header, 18, muted);
            block(330, box.title, title, 25, ink);
            fill({{330, box.panel}, {620, box.panelHeight}}, al_map_rgb(18, 34, 44));
            auto row = [&](int i, const char *value, ALLEGRO_COLOR color, float indent = 0){
                const float width = kind == TerminalKind::Archive || kind == TerminalKind::Personnel
                                        ? L::width - indent
                                        : L::column;
                block(L::left + indent, box.row(i), lines(value, 16, width, 1), 16, color);
            };
            if (kind == TerminalKind::Signal){
                const auto band = box.chart();
                decorate(L::left, L::width, band, [&] {
                    const float unit = (band.bottom - band.top) / 4;
                    for (int i = 0; i < 2; ++i){
                        float center = band.top + (1 + 2 * i) * unit;
                        al_draw_line(L::left, center, L::left + L::width, center, al_map_rgb(47, 75, 92), 1);
                        auto trace = [&](float x){
                            const float wave =
                                i ? 8.f * std::sin(x * .05f + t * 5) + 6.f * std::sin(x * .17f + 1.4f)
                                  : 14.f * std::sin(x * .07f + t * 9) + 7.f * std::sin(x * .23f);
                            return center + wave * std::min(1.f, (unit - 3) / 21.f);
                        };
                        for (int x = 0; x < L::width; ++x)
                            al_draw_line(L::left + x, trace(x), L::left + x + 1, trace(x + 1), i ? muted : cyan,
                                         1.2f);
                    }
                });
                row(4, "CARRIER TRACE / DECODING", cyan);
                row(4, "RESIDUAL PATTERN / ISOLATED", ink, L::advance);
            } else if (kind == TerminalKind::Security){
                const auto band = box.scan();
                for (int i = 0; i < 2; ++i){
                    const float x = L::left + i * L::advance;
                    decorate(x, L::column, band, [&] {
                        fill({{x, band.top}, {L::column, band.bottom - band.top}}, al_map_rgb(10, 26, 37));
                        for (float y = band.top + 4; y < band.bottom; y += 8)
                            fill({{x, y}, {L::column, 1}}, al_map_rgb(37, 65, 78));
                        const float sweep = band.top + (band.bottom - band.top) * t;
                        fill({{x, sweep}, {L::column, 2}},
                             i ? al_map_rgb(60, 86, 100) : al_map_rgb(53, 140, 153));
                    });
                    row(0, i ? "CAM 02 / BUFFER LOST" : "CAM 01 / LOG ONLY", cyan, i * L::advance);
                    row(2, i ? "STATUS / DEGRADED" : "STATUS / EVENT BUFFER", ink, i * L::advance);
                }
                row(4, "RECOVERING EVENT TIMELINE", cyan);
                row(4, "AUTHORIZATION PATH / PRESERVED", muted, L::advance);
            } else if (kind == TerminalKind::Personnel){
                const auto mask = box.withheld();
                const float top = box.row(0), bottom = box.row(4) + box.lineHeight;
                auto scan = [&] {
                    for (int i = 0; i < 15; ++i)
                        fill({{L::left, top + i * (bottom - top) / 15}, {L::portrait, 3}},
                             al_map_rgb(40 + i * 2, 54 + i * 2, 62 + i * 2));
                    const float y = top + (bottom - top) * t;
                    fill({{L::left, y}, {L::portrait, 2}}, cyan);
                };
                decorate(L::left, L::portrait, {top, mask.top}, scan);
                decorate(L::left, L::portrait, {mask.bottom, bottom}, scan);
                fill({{L::left, mask.top}, {L::portrait, mask.bottom - mask.top}}, al_map_rgb(8, 14, 20));
                block(L::left + 14, box.row(2), lines("WITHHELD", 16, L::portrait - 28, 1), 16, muted);
                row(0, "PERSONNEL REGISTER / PARTIAL", cyan, L::details);
                row(1, "NAME       [REDACTED]", ink, L::details);
                row(2, "MATCH      UNVERIFIED", ink, L::details);
                row(3, "SOURCE     LOCAL INDEX", muted, L::details);
                row(4, t > .75f ? "EXPORT READY" : "VERIFYING RECORD", cyan, L::details);
            } else if (kind == TerminalKind::Private){
                const auto warm = al_map_rgb(225, 196, 158);
                fill({{330, box.panel}, {620, box.panelHeight}}, al_map_rgb(62, 48, 42));
                row(0, "LOCAL WORKSPACE / PRIVATE", warm);
                row(1, "PERSONAL NOTES", ink);
                row(2, "RESTORING LOCAL DOCUMENT", ink);
                row(1, "ANNOTATIONS / RECOVERED", warm, L::advance);
                row(2, "SEALED FROM PUBLIC ARCHIVE", ink, L::advance);
            } else if (kind == TerminalKind::Archive){
                row(0, "ARCHIVE INDEX", cyan);
                row(1, "> ROOT / AUTHORIZED RECORDS", ink);
                if (t > .15f)
                    row(2, "> RECOVERED ENTRY / VERIFY TIMESTAMP", cyan, 24);
                if (t > .40f)
                    row(3, "> FILE CHECKSUM / STABLE", cyan, 24);
                if (t > .70f)
                    row(4, "> EXPORT TO ARCHIVE BROWSER", ink, 24);
            } else{
                const char *steps[] = {"01  SYSTEM DIAGNOSTIC", "02  CHECKING AUTHORIZATION",
                                       "03  EXPORTING SERVICE LOG"};
                for (int i = 0; i < 3; ++i)
                    row(i, steps[i], t > i * .28f ? cyan : muted);
                if (t > .20f)
                    row(0, "AUTHORIZED ROUTE", cyan, L::advance);
                if (t > .45f)
                    row(1, "LOCAL CONTROL PATH STABLE", ink, L::advance);
                if (t > .70f)
                    row(2, "EXPORT PACKAGE READY", ink, L::advance);
            }
            fill({{330, box.progress}, {620, 8}}, al_map_rgb(36, 57, 72));
            fill({{330, box.progress}, {620 * t, 8}}, cyan);

            block(330, box.footer, lines("ESC / CANCEL", 15, 620, 1), 15, muted);
        }

        void region(AllegroAssetManager &assets, const std::string &id, const FloatRect &r, const FloatRect &uv,
                    Color color = {255, 255, 255}){
            auto *b = assets.bitmap(id);
            const float w = float(al_get_bitmap_width(b)), h = float(al_get_bitmap_height(b));
            al_draw_tinted_scaled_bitmap(b, tint(color), uv.position.x * w, uv.position.y * h, uv.size.x * w,
                                         uv.size.y * h, r.position.x, r.position.y, r.size.x, r.size.y, 0);
        }

        void bitmap(AllegroAssetManager &assets, const std::string &id, const FloatRect &r,
                    Color color = {255, 255, 255}){
            region(assets, id, r, {{0, 0}, {1, 1}}, color);
        }

        FloatRect centered(const FloatRect &bounds, Vec2f size){
            return {bounds.position + (bounds.size - size) * .5f, size};
        }

        int floorVariant(int x, int y){
            const auto zone = sceneHash(x / 3, y / 3, 2026u) % 100u;
            const auto detail = sceneHash(x, y, 2027u) % 100u;
            if (zone < 18u)
                return detail < 65u ? 1 : 0;
            if (zone >= 90u)
                return detail < 25u ? 5 : detail < 30u ? 3 : 0;
            return detail < 2u ? 6 : 0;
        }

        using WallGrid = std::set<std::pair<int, int>>;

        bool wallAt(const WallGrid &walls, int x, int y){
            return walls.count({x, y}) != 0;
        }

        int wallVariant(const WallGrid &walls, int x, int y){
            const bool n = wallAt(walls, x, y - 1), s = wallAt(walls, x, y + 1);
            const bool w = wallAt(walls, x - 1, y), e = wallAt(walls, x + 1, y);
            if (int(n) + int(s) + int(w) + int(e) >= 3)
                return 9;
            if (s && e && !n && !w)
                return 2;
            if (s && w && !n && !e)
                return 3;
            if (n && e && !s && !w)
                return 4;
            if (n && w && !s && !e)
                return 5;
            if (w || e){
                if (w && e){
                    if (x % 9 == 0)
                        return 6;
                    if (x % 9 == 3)
                        return 7;
                    if (x % 9 == 6)
                        return 8;
                }
                return 0;
            }
            return n || s ? 1 : 6;
        }

        void wallShadow(Vec2f a, Vec2f b, Vec2f c, Vec2f d){
            const auto dark = al_map_rgba(0, 0, 0, 185), clear = al_map_rgba(0, 0, 0, 0);
            const ALLEGRO_VERTEX vertices[] = {{a.x, a.y, 0, 0, 0, dark},  {b.x, b.y, 0, 0, 0, dark},
                                               {c.x, c.y, 0, 0, 0, clear}, {a.x, a.y, 0, 0, 0, dark},
                                               {c.x, c.y, 0, 0, 0, clear}, {d.x, d.y, 0, 0, 0, clear}};
            al_draw_prim(vertices, nullptr, nullptr, 0, 6, ALLEGRO_PRIM_TRIANGLE_LIST);
        }

        void drawStaticScene(AllegroAssetManager &assets, const World &world, const WallGrid &walls,
                             const LevelEnvironmentData &environment, const std::vector<SceneProp> &props,
                             bool authored, bool silentStation, int chapter, int stage, int operation){
            const auto &scenery = chapterScenery(chapter, stage);
            const int cols = world.getColumns(), rows = world.getRows();
            const float t = float(world.getTileSize());
            // These layers are composited against whole 40px collision cells.
            const auto sector = sectorBackdrop(chapter, stage, operation);
            if (!sector.empty() && cols == 32 && rows == 18){
                bitmap(assets, std::string(sector), {{0, 0}, {cols * t, rows * t}});
                if (chapter == 7 && stage == 6){
                    // The receiver bank and return amplifier occupy wall recesses.
                    const auto &circuit = world.getMechanismManager();
                    auto dim = [&](const char *input, float x, float y, float w, float h){
                        if (!circuit.getSignal(input))
                            al_draw_tinted_bitmap_region(assets.bitmap("sector_7_6"), al_map_rgb(81, 86, 98),
                                                         x * t, y * t, w * t, h * t, x * t, y * t, 0);
                    };
                    dim("sync", 11, 3, 6, 6);
                    dim("record_terminal", 12, 1, 4, 1);
                }
                return;
            }
            const auto medical = medicalBackdrop(chapter, stage);
            if (!medical.empty() && cols == 32 && rows == 18){
                bitmap(assets, std::string(medical), {{0, 0}, {cols * t, rows * t}});
                for (const auto &bay : scenery){
                    const auto name = std::string(bay.asset);
                    auto *image = assets.bitmap(name);
                    const float w = float(al_get_bitmap_width(image)), h = float(al_get_bitmap_height(image));
                    const float scale = std::min(bay.w * t / w, bay.h * t / h);
                    bitmap(assets, name,
                           centered({{bay.x * t, bay.y * t}, {bay.w * t, bay.h * t}}, {w * scale, h * scale}));
                }
                return;
            }
            const auto backdrop = chapterThreeBackdrop(chapter, stage);
            if (!backdrop.empty() && cols == 32 && rows == 18){
                bitmap(assets, std::string(backdrop), {{0, 0}, {cols * t, rows * t}});
                return;
            }
            const int block = authored ? 2 : 4;
            // Coherent material zones are visual only, independent of puzzle signals.
            const auto seed = environment.seed.value_or(2026u);
            for (int y = 0; y < rows; y += block)
                for (int x = 0; x < cols; x += block){
                    const int bw = std::min(block, cols - x), bh = std::min(block, rows - y);
                    const auto zone = sceneHash(x / 6, y / 6, seed) % 100u;
                    const auto variation = sceneHash(x / block, y / block, seed + 13u) % 100u;
                    const char *material = zone < 14u && variation < 65u   ? "facility_floor_grate"
                                           : zone < 45u && variation < 55u ? "facility_floor_worn"
                                           : variation < 20u               ? "facility_floor_scuffed"
                                                                           : "facility_floor_clean";
                    // Silent Station is not a random floor palette: the western service
                    // wing is worn, the maintenance spur is grated, the archive is clean.
                    if (silentStation){
                        material = "facility_floor_clean";
                        if (x < 12)
                            material = variation < 40u ? "facility_floor_scuffed" : "facility_floor_worn";
                        if ((x == 4 && y == 12) || (x == 14 && y == 12) || (x == 18 && y == 12))
                            material = "facility_floor_grate";
                        if (x >= 22 && y >= 12 && variation < 25u)
                            material = "facility_floor_scuffed";
                    }
                    if (!scenery.empty()){
                        material = "facility_floor_clean";
                        if (chapter == 0)
                            material = (y >= 14 && x % 8 == 0 &&
                                        (stage == 7 || stage == 10 || stage == 11 || stage == 15))
                                           ? "facility_floor_grate"
                                           : "facility_floor_clean";
                        else if (chapter == 10)
                            material = variation < 55u ? "facility_floor_worn" : "facility_floor_scuffed";
                        else if (stage == 1 && x < 12 && y >= 10)
                            material = variation < 45u ? "facility_floor_scuffed" : "facility_floor_clean";
                        else if (stage == 2 && y >= 6 && y < 10)
                            material = (x % 6 == 0) ? "facility_floor_grate" : "facility_floor_worn";
                        else if (stage == 3 && x >= 16 && y >= 10)
                            material = (x == 22 || x == 24) && y == 12 ? "facility_floor_grate"
                                                                       : "facility_floor_scuffed";
                        else if (stage == 4 && y >= 10 && (x < 10 || x >= 22))
                            material = "facility_floor_worn";
                    }
                    const auto floorTint =
                        silentStation ? Color{220, 224, 230, 255} : environmentFloorTint(environment.theme);
                    region(assets,
                           authored ? std::string(material)
                                    : "world_floor_" + std::to_string(floorVariant(x / block, y / block)),
                           {{x * t, y * t}, {bw * t, bh * t}}, {{0, 0}, {float(bw) / block, float(bh) / block}},
                           floorTint);
                }
            if (silentStation || !scenery.empty()){
                // Warm light pools belong to specific station fixtures, not random tiles.
                const auto glow = [&](float x, float y, float rx, float ry){
                    constexpr int segments = 32;
                    constexpr float tau = 6.2831853f;
                    const auto core = tint({210, 157, 85, 48}), clear = tint({210, 157, 85, 0});
                    ALLEGRO_VERTEX v[segments * 3];
                    for (int i = 0; i < segments; ++i){
                        const float a = tau * i / segments, b = tau * (i + 1) / segments;
                        v[3 * i] = {x * t, y * t, 0, 0, 0, core};
                        v[3 * i + 1] = {(x + rx * std::cos(a)) * t, (y + ry * std::sin(a)) * t, 0, 0, 0, clear};
                        v[3 * i + 2] = {(x + rx * std::cos(b)) * t, (y + ry * std::sin(b)) * t, 0, 0, 0, clear};
                    }
                    al_draw_prim(v, nullptr, nullptr, 0, segments * 3, ALLEGRO_PRIM_TRIANGLE_LIST);
                };
                if (silentStation){
                    glow(6.5f, 1.6f, 4, 3);
                    glow(18.5f, 1.6f, 4, 3);
                    glow(26.5f, 1.6f, 4, 3);
                    glow(15.5f, 12.3f, 3, 2.8f);
                    glow(24.5f, 11.4f, 3, 2.5f);
                } else
                    for (const auto &f : scenery)
                        if (f.asset == "station_lamp")
                            glow(f.x + f.w * .5f, f.y == rows - 1 ? f.y - .2f : f.y + .85f,
                                 chapter == 0 || chapter == 10 ? 1.6f : 2.8f,
                                 chapter == 0 || chapter == 10 ? 1.3f : 2.2f);
            }
            const Color marking{255, 255, 255, static_cast<unsigned char>(authored ? 105 : 180)};
            for (int y = 1; y < rows - 1; ++y)
                for (int x = 1; x < cols - 1; ++x){
                    if (wallAt(walls, x, y))
                        continue;
                    const float px = x * t, py = y * t;
                    if (wallAt(walls, x, y - 1))
                        bitmap(assets, "world_decal_0", {{px, py - .3f * t}, {t, t}}, marking);
                    if (wallAt(walls, x, y + 1))
                        bitmap(assets, "world_decal_0", {{px, py + .3f * t}, {t, t}}, marking);
                    if (wallAt(walls, x - 1, y))
                        bitmap(assets, "world_decal_1", {{px - .3f * t, py}, {t, t}}, marking);
                    if (wallAt(walls, x + 1, y) && !(silentStation && x == 27 && y >= 12 && y <= 16))
                        bitmap(assets, "world_decal_1", {{px + .3f * t, py}, {t, t}}, marking);
                }
            const float depth = t * .45f;
            for (const auto &[x, y] : walls){
                const float px = x * t, py = y * t;
                if (y + 1 < rows && !wallAt(walls, x, y + 1))
                    wallShadow({px, py + t}, {px + t, py + t}, {px + t, py + t + depth}, {px, py + t + depth});
                if (x + 1 < cols && !wallAt(walls, x + 1, y))
                    wallShadow({px + t, py}, {px + t, py + t}, {px + t + depth, py + t}, {px + t + depth, py});
            }
            if (authored){
                // Connected metal mass: exposed edges only, no mismatched corner sprites.
                for (const auto &[x, y] : walls){
                    const float px = x * t, py = y * t;
                    fill({{px, py}, {t, t}}, al_map_rgb(35, 40, 46));
                    const auto variation = sceneHash(x, y, seed + 47u) % 100u;
                    const char *material = variation < 8u    ? "facility_wall_detail"
                                           : variation < 28u ? "facility_wall_worn"
                                                             : "facility_wall_panel";
                    bitmap(assets, material, {{px, py}, {t, t}}, {145, 155, 165, 255});
                }
                for (const auto &[x, y] : walls){
                    const float px = x * t, py = y * t;
                    const auto edge = [&](float ax, float ay, float bx, float by){
                        al_draw_line(ax, ay, bx, by, al_map_rgb(20, 24, 28), 5.f);
                        al_draw_line(ax, ay, bx, by, al_map_rgb(52, 57, 60), 2.f);
                    };
                    if (!wallAt(walls, x, y - 1))
                        edge(px, py + 3, px + t, py + 3);
                    if (!wallAt(walls, x, y + 1))
                        edge(px, py + t - 3, px + t, py + t - 3);
                    if (!wallAt(walls, x - 1, y))
                        edge(px + 3, py, px + 3, py + t);
                    if (!wallAt(walls, x + 1, y))
                        edge(px + t - 3, py, px + t - 3, py + t);
                }
            } else
                for (const auto &[x, y] : walls){
                    const int v = wallVariant(walls, x, y);
                    const FloatRect uv = v == 1   ? FloatRect{{.25f, 0}, {.5f, 1}}
                                         : v == 0 ? FloatRect{{0, 0}, {1, .65f}}
                                                  : FloatRect{{0, 0}, {1, 1}};
                    region(assets, "world_wall_v2_" + std::to_string(v), {{x * t, y * t}, {t, t}}, uv);
                }
            if (silentStation){
                // Larger coherent assemblies replace scattered one-cell props in this level.
                for (const auto &f : silentStationFixtures){
                    const std::string asset(f.asset);
                    auto *image = assets.bitmap(asset);
                    const float w = float(al_get_bitmap_width(image)), h = float(al_get_bitmap_height(image));
                    const float scale = std::min((f.w - .12f) * t / w, (f.h - .12f) * t / h);
                    const FloatRect area{{f.x * t, f.y * t}, {f.w * t, f.h * t}};
                    // Opaque, full-cell equipment bays replace wall surface, rather than
                    // floating on top of it. All other fixtures retain aspect ratio.
                    if (asset == "station_power_bay" || asset == "station_storage_bay" ||
                        asset == "station_archive_bay")
                        bitmap(assets, asset, area);
                    else
                        bitmap(assets, asset, centered(area, {w * scale, h * scale}));
                }
                return;
            }
            if (!scenery.empty()){
                for (const auto &f : scenery){
                    const std::string asset(f.asset);
                    const FloatRect area{{f.x * t, f.y * t}, {f.w * t, f.h * t}};
                    if (asset != "station_lamp")
                        bitmap(assets, asset, area,
                               chapter == 0 ? Color{145, 155, 165, 255} : Color{255, 255, 255, 255});
                    else{
                        auto *image = assets.bitmap(asset);
                        if (!image)
                            continue;
                        const float w = float(al_get_bitmap_width(image)),
                                    h = float(al_get_bitmap_height(image));
                        const float scale = std::min((f.w - .12f) * t / w, (f.h - .12f) * t / h);
                        bitmap(assets, asset, centered(area, {w * scale, h * scale}));
                    }
                }
                return;
            }
            for (const auto &prop : props){
                const auto [x, y] = prop.tile;
                if (authored){
                    const char *sprite = prop.variant == 1   ? "facility_vent"
                                         : prop.variant == 2 ? "facility_pipe"
                                                             : "facility_power";
                    bitmap(assets, sprite, {{(x + .06f) * t, (y + .06f) * t}, {.88f * t, .88f * t}},
                           {225, 230, 235, 255});
                } else
                    bitmap(assets, "world_prop_" + std::to_string(prop.variant),
                           {{(x + .09f) * t, (y + .09f) * t}, {.82f * t, .82f * t}});
            }
        }

        // Use the original orientation rule, prioritizing adjacent tiles of this door.
        bool doorHorizontal(const Door &door, const FloatRect &b, const WallGrid &walls, float t){
            const auto center = b.position + b.size * .5f;
            const int x = int(std::floor(center.x / t)), y = int(std::floor(center.y / t));
            bool h = false, v = false;
            auto low = b.position, high = b.position + b.size;
            for (const auto &other : door.getBounds()){
                const auto c = other.position + other.size * .5f;
                const int ox = int(std::floor(c.x / t)), oy = int(std::floor(c.y / t));
                h = h || (oy == y && std::abs(ox - x) == 1);
                v = v || (ox == x && std::abs(oy - y) == 1);
                low.x = std::min(low.x, other.position.x);
                low.y = std::min(low.y, other.position.y);
                high.x = std::max(high.x, other.position.x + other.size.x);
                high.y = std::max(high.y, other.position.y + other.size.y);
            }
            if (h != v)
                return h;
            const int hw = int(wallAt(walls, x - 1, y)) + int(wallAt(walls, x + 1, y));
            const int vw = int(wallAt(walls, x, y - 1)) + int(wallAt(walls, x, y + 1));
            return hw != vw ? hw > vw : high.x - low.x >= high.y - low.y;
        }

        ALLEGRO_COLOR signalColor(const SignalVisualInput &input);

        void doorLights(const Door &door, const FloatRect &b, bool horizontal,
                        const std::optional<MechanismVisualState> &visual, float travel,
                        InspectionPolicy policy){
            const auto light = door.isOpen()                                 ? al_map_rgb(69, 225, 155)
                               : door.getStyle() == DoorStyle::PressurePlate ? al_map_rgb(255, 86, 105)
                                                                             : al_map_rgb(92, 166, 255);
            auto part = [&](float u, float v, float du, float dv, ALLEGRO_COLOR c){
                fill({{b.position.x + b.size.x * (horizontal ? u : v),
                       b.position.y + b.size.y * (horizontal ? v : u)},
                      {b.size.x * (horizontal ? du : dv), b.size.y * (horizontal ? dv : du)}},
                     c);
            };
            // Independent source lamps, with the original outer positions for two inputs.
            // Actual authorization is separate from the state of each input (OR, XOR, safety hold).
            const bool full = revealsLogic(policy);
            const auto channelColor = [&](const SignalVisualInput &in){ return signalColor(in); };
            if (!revealsChannels(policy)){
                // No source count, source category, or operator geometry.
            } else if (visual && visual->inputs.size() == 2){
                part(.03125f, .4375f, .0625f, .125f, channelColor(visual->inputs[0]));
                part(.90625f, .4375f, .0625f, .125f, channelColor(visual->inputs[1]));
            } else if (visual && visual->inputs.size() > 2){
                const auto count = std::min<std::size_t>(visual->inputs.size(), 8);
                const float pitch = .82f / float(count);
                for (std::size_t i = 0; i < count; ++i){
                    const float u = .09f + i * pitch;
                    part(u, .36f, pitch * .78f, .12f, al_map_rgb(12, 19, 25));
                    part(u + .01f, .38f, std::max(.02f, pitch * .78f - .02f), .08f,
                         channelColor(visual->inputs[i]));
                }
            } else{
                const auto inputLight =
                    visual && !visual->inputs.empty() ? channelColor(visual->inputs.front()) : light;
                part(.03125f, .4375f, .0625f, .125f, inputLight);
                part(.90625f, .4375f, .0625f, .125f, inputLight);
            }
            const bool independent = full && visual && visual->logic == LogicType::And;
            for (int i = 0; i < (independent ? 2 : 1); ++i){
                const float u = independent ? (i == 0 ? .31f : .61f) : .43f;
                part(u, .10f, .12f, .17f, al_map_rgb(20, 29, 39));
                part(u, .73f, .12f, .17f, al_map_rgb(20, 29, 39));
                part(u + .02f, .13f, .08f, .10f, al_map_rgb(116, 135, 150));
                part(u + .02f, .77f, .08f, .10f, al_map_rgb(116, 135, 150));
                if (travel > .001f){
                    const float length = .23f * travel, tip = std::min(.04f, length);
                    const auto steel = al_map_rgb(69, 82, 94), cap = al_map_rgb(151, 165, 174);
                    part(u + .025f, .27f, .07f, length, steel);
                    part(u + .025f, .73f - length, .07f, length, steel);
                    part(u + .025f, .27f + length - tip, .07f, tip, cap);
                    part(u + .025f, .73f - length, .07f, tip, cap);
                }
            }
            // Central indicator reflects actual gate output, not individual inputs.
            part(.375f, .49f, .25f, .065f,
                 door.isOpen() && visual && !visual->requestedActive ? al_map_rgb(240, 190, 70)
                 : door.isOpen()                                     ? al_map_rgb(69, 225, 155)
                                                                     : al_map_rgb(255, 86, 105));
        }

        const char *actorAuthorityText(ActorFilter filter){
            return filter == ActorFilter::EchoOnly     ? "ACCESS: ECHO ONLY"
                   : filter == ActorFilter::PlayerOnly ? "ACCESS: PLAYER ONLY"
                                                       : "ACCESS: ALL ACTORS";
        }

        std::string seconds(int ticks){
            std::ostringstream out;
            out << std::fixed << std::setprecision(2) << ticks / 60.f << " s";
            return out.str();
        }

        ALLEGRO_COLOR signalColor(const SignalVisualInput &input){
            return input.isSatisfied()                                 ? al_map_rgb(69, 225, 155)
                   : input.kind == SignalVisualKind::PressurePlate     ? al_map_rgb(255, 86, 105)
                   : input.kind == SignalVisualKind::DataAuthorization ? al_map_rgb(190, 151, 249)
                   : input.kind == SignalVisualKind::Switch            ? al_map_rgb(92, 166, 255)
                                                                       : al_map_rgb(240, 190, 70);
        }

        // Use the shared canvas coordinates for a consistent UI size on all map sizes.
        const char *passageLabel(PassageKind kind){
            switch (kind){
                case PassageKind::Right:
                    return "ONE WAY / RIGHT";
                case PassageKind::Left:
                    return "ONE WAY / LEFT";
                case PassageKind::Up:
                    return "ONE WAY / UP";
                case PassageKind::Down:
                    return "ONE WAY / DOWN";
                case PassageKind::PlayerOnly:
                    return "PLAYER ONLY";
                case PassageKind::EchoOnly:
                    return "ECHO ONLY";
            }
            return "UNKNOWN";
        }

        Color passageColor(PassageKind kind){
            return kind == PassageKind::EchoOnly ? Color{190, 151, 249}
                   : isDirectional(kind)         ? Color{240, 190, 70}
                                                 : Color{94, 226, 247};
        }

        // Low-profile directional checkpoints and recessed phase emitters.
        // All feedback uses simulation ticks, so analysis freeze also freezes the lights.
        void drawPassageGate(const PassageGate &gate, float tile, unsigned tick, bool northSouth = false){
            const auto r = gate.bounds();
            const auto center = r.position + r.size * .5f;
            const auto color = passageColor(gate.kind());
            const bool directional = isDirectional(gate.kind());
            const auto forward = passageDirection(gate.kind());
            const bool vertical = directional ? forward.x != 0 : !northSouth && r.size.y >= r.size.x;
            const Vec2f along = vertical ? Vec2f{0, 1} : Vec2f{1, 0};
            const Vec2f across = vertical ? Vec2f{1, 0} : Vec2f{0, 1};
            const float length = vertical ? r.size.y : r.size.x;
            const auto start = center - along * (length * .5f), end = center + along * (length * .5f);
            const auto at = [&](float x, float y){ return start + across * x + along * y; };
            const auto line = [&](Vec2f a, Vec2f b, Color c, float width){
                al_draw_line(a.x, a.y, b.x, b.y, tint(c), width);
            };
            const float strip = tile * .31f;
            // Low-profile edge channels; the floor remains visible.
            for (float sign : {-1.f, 1.f}){
                const auto shift = across * (strip * sign);
                line(start + shift, end + shift, {14, 20, 26, 225}, 4.f);
                line(start + shift, end + shift, {120, 130, 136, 210}, 1.1f);
            }
            if (directional){
                const auto side = Vec2f{-forward.y, forward.x};
                const float half = tile * .43f;
                const auto state = gate.feedback();
                const Color lamp = state == PassageFeedback::Denied    ? Color{255, 86, 105}
                                   : state == PassageFeedback::Granted ? Color{69, 225, 155}
                                                                       : color;
                // Coordinates are local to the strip, independent of orientation.
                const auto panel = [&](float x0, float y0, float x1, float y1, Color c){
                    const auto a = at(x0, y0), b = at(x1, y1);
                    fill({{std::min(a.x, b.x), std::min(a.y, b.y)}, {std::abs(b.x - a.x), std::abs(b.y - a.y)}},
                         tint(c));
                };
                const float inset = tile * .035f;
                // Recessed metal floor with narrow bevels and dark seams. Keep the
                // entire visual footprint inside the traversable collision strip.
                panel(-half, 0, half, length, {12, 18, 23, 235});
                panel(-half + inset, inset, half - inset, length - inset, {63, 73, 80, 255});
                panel(-half + tile * .10f, inset, half - tile * .10f, length - inset, {32, 42, 49, 255});
                for (float sign : {-1.f, 1.f}){
                    const float x = sign * (half - tile * .035f);
                    line(at(x, inset), at(x, length - inset), {138, 149, 155, 220}, 1.2f);
                    for (float y = tile * .25f; y < length; y += tile){
                        const auto bolt = at(sign * (half - tile * .07f), y);
                        al_draw_filled_circle(bolt.x, bolt.y, tile * .038f, tint({12, 18, 23, 255}));
                        al_draw_filled_circle(bolt.x - .35f, bolt.y - .35f, tile * .021f,
                                              tint({152, 160, 164, 255}));
                    }
                }
                // Paired end controllers are flush with the floor, not solid walls.
                const float cap = tile * .13f;
                for (float y : {0.f, length - cap}){
                    panel(-half, y, half, y + cap, {18, 24, 30, 255});
                    panel(-half + inset, y + inset, half - inset, y + cap - inset, {106, 117, 125, 255});
                    panel(-tile * .16f, y + cap * .35f, tile * .16f, y + cap * .7f, lamp);
                }
                for (float s = tile * .5f; s < length; s += tile){
                    const auto c = at(0, s);
                    panel(-tile * .28f, s - tile * .30f, tile * .28f, s + tile * .30f, {13, 21, 28, 255});
                    line(at(-tile * .28f, s - tile * .30f), at(tile * .28f, s - tile * .30f),
                         {83, 94, 103, 255}, 1.f);
                    line(at(-tile * .28f, s + tile * .30f), at(tile * .28f, s + tile * .30f),
                         {83, 94, 103, 255}, 1.f);
                    for (float offset : {-tile * .095f, tile * .145f}){
                        // Staggered pulse travels in the permitted direction.
                        const float phase = float(tick % 42) / 42.f * 6.2831853f - offset / tile * 6.2831853f;
                        const float pulse = .68f + .32f * std::sin(phase);
                        auto lit = lamp;
                        if (state == PassageFeedback::Idle)
                            lit.a = static_cast<unsigned char>(160 + 95 * pulse);
                        auto glow = lit;
                        glow.a = 45;
                        const auto tip = c + forward * offset;
                        const auto a = tip - forward * (tile * .17f) + side * (tile * .16f);
                        const auto b = tip - forward * (tile * .17f) - side * (tile * .16f);
                        line(a, tip, glow, 6.f);
                        line(tip, b, glow, 6.f);
                        line(a, tip, lit, 2.5f);
                        line(tip, b, lit, 2.5f);
                    }
                }
                if (state == PassageFeedback::Denied){
                    // The forbidden approach is on the forward side of the gate.
                    // A short translucent field communicates a non-lethal block.
                    const float edge = (vertical ? forward.x : forward.y) * half;
                    auto glow = lamp;
                    glow.a = 55;
                    auto core = lamp;
                    core.a = static_cast<unsigned char>(100 + 155.f * gate.feedbackTicks() /
                                                                  PassageGate::feedbackDuration);
                    line(at(edge, cap), at(edge, length - cap), glow, 6.f);
                    line(at(edge, cap), at(edge, length - cap), core, 1.6f);
                }
            } else{
                auto haze = color;
                haze.a = 27;
                const float half = tile * .16f;
                fill(vertical ? FloatRect{{center.x - half, r.position.y}, {half * 2, length}}
                              : FloatRect{{r.position.x, center.y - half}, {length, half * 2}},
                     tint(haze));
                auto glow = color;
                glow.a = 78;
                line(start, end, glow, 5.f);
                line(start, end, color, 1.5f);
                auto dash = color;
                dash.a = 165;
                const float phase = float(tick % 24) / 24.f * 12.f;
                for (float d = phase - 12.f; d < length; d += 12.f){
                    const float a = std::max(0.f, d), b = std::min(length, d + 5.f);
                    if (a < b)
                        for (float offset : {-half, half})
                            line(at(offset, a), at(offset, b), dash, 1.5f);
                }
                // Two small physical emitters, not full door end caps.
                for (float s : {tile * .15f, length - tile * .15f}){
                    const auto c = at(0, s);
                    const Vec2f dim =
                        vertical ? Vec2f{tile * .56f, tile * .24f} : Vec2f{tile * .24f, tile * .56f};
                    fill({c - dim * .5f + Vec2f{1, 2}, dim}, tint({0, 0, 0, 140}));
                    fill({c - dim * .5f, dim}, tint({28, 37, 44, 255}));
                    al_draw_rectangle(c.x - dim.x * .5f, c.y - dim.y * .5f, c.x + dim.x * .5f,
                                      c.y + dim.y * .5f, tint({137, 147, 155, 255}), 1.f);
                    line(c - across * (tile * .19f), c + across * (tile * .19f), color, 2.f);
                }
            }
        }

        bool hasCampaignDevices(const LevelData &level){
            return (level.chapter >= 1 && level.chapter <= 9) || (level.chapter == 10 && level.id <= 8);
        }

        bool hasRailLabels(const LevelData &level){
            return level.chapter == 7 || level.chapter == 8 || level.chapter == 9 ||
                   (level.chapter == 10 && level.id >= 7);
        }

        void drawInspection(AllegroAssetManager &assets, const GameplaySession &s, const ViewportLayout &views,
                            const std::optional<MechanismID> &displayed, float opacity){
            const auto policy = s.inspectionPolicy();
            const bool full = revealsLogic(policy), channels = revealsChannels(policy);
            const auto target = displayed ? displayed : s.nearbyInspectable();
            if (!target)
                return;
            const auto targets = s.inspectionTargets();
            const bool multiple = targets.size() > 1;
            const auto hint = multiple ? (s.analysisFrozen() ? "TAB NEXT / SPACE RESUME / F CLOSE"
                                                             : "TAB NEXT / SPACE FREEZE / F CLOSE")
                                       : (s.analysisFrozen() ? "FROZEN / SPACE RESUME / F CLOSE"
                                                             : "LIVE / SPACE FREEZE / F CLOSE");
            if (*target == GameplaySession::ExtractionInspection){
                const auto &exit = s.world().getExitZone();
                const float scale = 1280.f / views.world.logical.size.x;
                const float top = 105.f, bottom = views.canvas.logical.size.y - 84.f;
                const float centerX = (exit.position.x + exit.size.x * .5f) * scale;
                const float centerY = top + (exit.position.y + exit.size.y * .5f) * scale;
                const auto green = al_map_rgb(69, 225, 155), amber = al_map_rgb(240, 190, 70),
                           white = al_map_rgb(220, 230, 240), muted = al_map_rgb(145, 164, 180);
                const auto color = s.objectivesReady() ? green : amber;
                auto label = [&](float x, float y, int size, ALLEGRO_COLOR c, const std::string &text){
                    al_draw_text(assets.font("data", size), c, x, y, 0, text.c_str());
                };
                if (!displayed){
                    const float x = std::clamp(centerX - 110.f, 6.f, 1054.f),
                                y = std::clamp(centerY + 24.f, top + 4.f, bottom - 38.f);
                    fill({{x, y}, {220, 34}}, tint({9, 19, 30, 242}));
                    fill({{x, y}, {3, 34}}, color);
                    label(x + 10, y + 8, 16, color, "F / INSPECT EXTRACTION");
                    return;
                }
                const auto &tasks = s.level().runtime.objectives;
                const float width = 440.f;
                float height = 100.f;
                for (const auto &task : tasks)
                    height += 20.f + 15.f * missionBriefLines(task.text, 45).size();
                height = std::min(height, bottom - top - 16.f);
                const float x = std::clamp(centerX < 640.f ? centerX + 26.f : centerX - width - 26.f, 6.f,
                                           1274.f - width),
                            y = std::clamp(centerY - height * .5f, top + 8.f, bottom - height - 8.f);
                fill({{x, y}, {width, height}}, tint({9, 19, 30, 242}));
                fill({{x, y}, {3, height}}, color);
                label(x + 14, y + 10, 16, white, "EXTRACTION / AUTHORIZATION");
                label(x + 14, y + 34, 20, color,
                      s.objectivesReady() ? "EXTRACTION READY" : "EXTRACTION LOCKED");
                float yy = y + 66.f;
                for (std::size_t i = 0; i < tasks.size(); ++i){
                    const auto lines = missionBriefLines(tasks[i].text, 45);
                    if (yy + 20.f + 15.f * lines.size() > y + height - 24.f)
                        break;
                    const bool ready = s.extractionObjectiveComplete(i);
                    label(x + 14, yy, 13, ready ? green : amber, ready ? "VERIFIED" : "PENDING");
                    yy += 17.f;
                    for (const auto &line : lines){
                        label(x + 14, yy, 14, white, line);
                        yy += 15.f;
                    }
                    yy += 3.f;
                }
                label(x + 14, y + height - 21.f, 12, muted, hint);
                return;
            }
            const auto &m = s.world().getMechanismManager();
            const auto visual = m.getVisualState(*target);
            const auto *sw = dynamic_cast<const Switch *>(m.findTrigger(*target));
            const auto *relay = dynamic_cast<const TimedSwitch *>(m.findTrigger(*target));
            const auto *lock = dynamic_cast<const SequenceLock *>(m.findTrigger(*target));
            const auto *laser = dynamic_cast<const LaserBarrier *>(m.findMechanism(*target));
            const auto *passage = s.world().findPassageGate(*target);
            const auto *crate = s.world().findCrate(*target);
            const auto *moving = s.world().findMovingBarrier(*target);
            const auto bounds = s.world().getInspectionBounds(*target);
            if (bounds.empty() || (!visual && !sw && !relay && !lock && !crate && !moving && !passage))
                return;
            const float scale = 1280.f / views.world.logical.size.x;
            const float top = 105.f, bottom = views.canvas.logical.size.y - 84.f;
            const auto map = [&](Vec2f p){ return Vec2f{p.x * scale, top + p.y * scale}; };
            Vec2f lo = bounds.front().position, hi = lo + bounds.front().size;
            const auto actor = s.player().getBounds();
            const auto center = actor.position + actor.size * .5f;
            Vec2f anchor{};
            float best = -1.f;
            for (const auto &r : bounds){
                lo.x = std::min(lo.x, r.position.x);
                lo.y = std::min(lo.y, r.position.y);
                hi.x = std::max(hi.x, r.position.x + r.size.x);
                hi.y = std::max(hi.y, r.position.y + r.size.y);
                const Vec2f p{std::clamp(center.x, r.position.x, r.position.x + r.size.x),
                              std::clamp(center.y, r.position.y, r.position.y + r.size.y)};
                const auto delta = p - center;
                const float d = delta.x * delta.x + delta.y * delta.y;
                if (best < 0 || d < best){
                    best = d;
                    anchor = p;
                }
            }
            const auto white = al_map_rgb(220, 230, 240), muted = al_map_rgb(145, 164, 180),
                       amber = al_map_rgb(240, 190, 70), green = al_map_rgb(69, 225, 155),
                       red = al_map_rgb(255, 86, 105), line = al_map_rgb(51, 66, 80);
            const float eased = displayed ? opacity * opacity * (3.f - 2.f * opacity) : 1.f;
            auto faded = [&](ALLEGRO_COLOR c){
                return al_map_rgba_f(c.r * eased, c.g * eased, c.b * eased, c.a * eased);
            };
            auto panelFill = [&](const FloatRect &r, ALLEGRO_COLOR c){ fill(r, faded(c)); };
            auto panelLine = [&](float x1, float y1, float x2, float y2, ALLEGRO_COLOR c, float width){
                al_draw_line(x1, y1, x2, y2, faded(c), width);
            };
            auto text = [&](float x, float y, int size, ALLEGRO_COLOR c, const std::string &str,
                            float max = 268.f){
                auto *font = assets.font("data", size);
                std::string clipped = str;
                while (!clipped.empty() && al_get_text_width(font, clipped.c_str()) > max)
                    clipped.pop_back();
                al_draw_text(font, faded(c), x, y, 0, clipped.c_str());
            };
            if (!displayed){
                if (bottom - top < 42.f)
                    return;
                const auto p = map(anchor);
                const float x = std::clamp(p.x - 104.f, 6.f, 1066.f);
                // Keep the nearby F prompt below compact relay labels when possible.
                const float promptY = (sw || relay) ? map(hi).y + 32.f * scale : p.y + 18.f;
                float y = std::clamp(promptY, top + 4.f, bottom - 38.f);
                if (const auto interaction = s.world().getNearbyInteractionPosition(actor);
                    interaction && 166.f * scale <= 1280.f && 38.f * scale <= bottom - top){
                    const auto e = map(*interaction);
                    const float eTop = std::clamp(e.y - 78.f * scale, top + 2.f * scale, bottom - 36.f * scale);
                    const float eBottom = eTop + 34.f * scale;
                    const float eLeft = std::clamp(e.x - 82.f * scale, 2.f * scale, 1280.f - 166.f * scale);
                    if (x < eLeft + 164.f * scale && x + 208.f > eLeft && y < eBottom && y + 34.f > eTop){
                        if (eBottom + 40.f <= bottom)
                            y = eBottom + 6.f;
                        else if (eTop - 40.f >= top)
                            y = eTop - 40.f;
                    }
                }
                panelFill({{x, y}, {208, 34}}, tint({9, 19, 30, 242}));
                panelFill({{x, y}, {3, 34}}, amber);
                text(x + 10, y + 8, 16, amber, "F");
                text(x + 40, y + 8, 16, white,
                     passage             ? "INSPECT PASSAGE"
                     : crate             ? "INSPECT CARGO"
                     : moving            ? "INSPECT BARRIER"
                     : lock              ? "INSPECT SEQUENCE"
                     : sw && s.untimed() ? "INSPECT TRACE"
                     : (sw || relay)     ? "INSPECT RELAY"
                     : laser             ? "INSPECT LASER"
                                         : "INSPECT ACCESS",
                     158);
                return;
            }
            const std::size_t total = visual ? visibleChannelCount(policy, visual->inputs.size()) : 0;
            const bool parallel = full && visual && visual->logic == LogicType::Or;
            const bool advanced = full && visual &&
                                  (visual->logic == LogicType::Xor || visual->logic == LogicType::Threshold ||
                                   visual->logic == LogicType::Not);
            const float circuitH = parallel && total <= 4 ? std::max(42.f, 14.f * float(total) + 12.f) : 42.f;
            const float base = passage  ? 154.f
                               : crate  ? 154.f
                               : moving ? 184.f
                               : lock   ? (full       ? 140.f + 20.f * float(lock->getSequence().size())
                                           : channels ? 140.f
                                                      : 108.f)
                               : relay  ? 196.f
                               : sw     ? 154.f
                               : laser  ? 190.f
                               : full   ? 144.f + circuitH
                                        : 108.f;
            if (bottom - top - 24.f < base)
                return;
            const auto capacity = std::size_t(std::clamp((bottom - top - 24.f - base) / 24.f, 0.f, 4.f));
            const bool overflow = total > capacity;
            const auto shown = overflow && capacity > 0 ? capacity - 1 : std::min(total, capacity);
            const float h = base + 24.f * float(shown + (overflow && capacity > 0 ? 1 : 0));
            const auto a = map(lo), b = map(hi);
            const bool right = 1280.f - b.x >= a.x;
            const float x = std::clamp(
                (right ? b.x + 18.f : a.x - 310.f) + (right ? 1.f : -1.f) * 10.f * (1.f - eased), 6.f, 982.f);
            const float y = std::clamp((a.y + b.y - h) * .5f, top + 12.f, bottom - h - 12.f);
            const bool safety = visual && visual->actualActive && !visual->requestedActive;
            const auto status =
                passage
                    ? tint(passage->feedback() == PassageFeedback::Denied    ? Color{255, 86, 105}
                           : passage->feedback() == PassageFeedback::Granted ? Color{69, 225, 155}
                                                                             : passageColor(passage->kind()))
                : crate  ? amber
                : moving ? (moving->blocked()  ? amber
                            : moving->moving() ? green
                                               : muted)
                : lock   ? (lock->isActive()               ? green
                            : channels && lock->hasError() ? red
                                                           : al_map_rgb(190, 151, 249))
                : laser  ? (laser->isActive()    ? red
                            : laser->isWarning() ? amber
                                                 : green)
                : relay  ? (relay->isActive() ? green : muted)
                : sw     ? (sw->isActive() ? green : muted)
                         : (safety                    ? amber
                            : visual->requestedActive ? green
                                                      : red);
            panelLine(right ? b.x : a.x, (a.y + b.y) * .5f, right ? x : x + 292.f,
                      std::clamp((a.y + b.y) * .5f, y + 8.f, y + h - 8.f), muted, 1);
            panelFill({{x, y}, {292, h}}, tint({9, 19, 30, 242}));
            panelFill({{x, y}, {3, h}}, status);
            auto label = [&](float yy, int size, ALLEGRO_COLOR c, const std::string &t){
                text(x + 12, y + yy, size, c, t);
            };
            auto bar = [&](float yy, float width, ALLEGRO_COLOR c){
                panelFill({{x + 12, y + yy}, {width, 5}}, c);
            };
            label(10, 16, white,
                  sw && s.untimed() ? "LOCAL MEMORY"
                  : passage ? (isDirectional(passage->kind()) ? "DIRECTIONAL ACCESS" : "TEMPORAL ACCESS")
                  : crate   ? "CARGO TRANSFER"
                  : moving  ? "MOBILE SECURITY"
                  : lock    ? "SEQUENCE AUTHORIZATION"
                  : relay   ? "TIMED ACCESS RELAY"
                  : sw
                      ? (sw->getSignalVisualKind() == SignalVisualKind::DataAuthorization ? "DATA AUTHORIZATION"
                                                                                          : "ACCESS RELAY")
                  : laser ? "LASER SECURITY"
                          : "ACCESS CONTROL");
            label(32, 13, muted,
                  sw && s.untimed() ? sw->getID()
                  : passage         ? "PASSAGE GATE"
                  : crate           ? "MOVABLE CARGO"
                  : moving          ? "MOVING BARRIER"
                                    : m.getDisplayName(*target));
            if (passage){
                const auto kind = passage->kind();
                label(51, 18, status, passageLabel(kind));
                label(80, 13, white,
                      isDirectional(kind)             ? "NO REVERSE PASSAGE"
                      : kind == PassageKind::EchoOnly ? "PLAYER BLOCKED / ECHO PASSES"
                                                      : "ECHO BLOCKED / PLAYER PASSES");
                label(105, 12, isDirectional(kind) ? status : white,
                      passage->feedback() == PassageFeedback::Denied    ? "DIRECTION DENIED / NON-LETHAL"
                      : passage->feedback() == PassageFeedback::Granted ? "FORWARD ACCESS GRANTED"
                                                                        : "CARGO BLOCKED / NON-LETHAL");
            } else if (crate){
                label(51, 18, status, "PUSH TO MOVE");
                label(80, 12, white, "PLAYER / ECHO CAN PUSH");
                label(96, 12, white, "WEIGHT PLATES ACCEPT CARGO");
                label(112, 12, white, "REWIND: RESET POSITION");
            } else if (moving){
                const auto &d = moving->definition();
                label(51, 18, status,
                      moving->blocked()  ? "SAFETY HOLD"
                      : moving->moving() ? "IN MOTION"
                                         : "STANDBY");
                label(77, 12, white,
                      d.mode == MovingBarrierMode::Periodic ? "CONTROL: PERIODIC"
                      : d.mode == MovingBarrierMode::Hybrid ? "CONTROL: HYBRID"
                                                            : "CONTROL: SIGNAL");
                bar(99, 268, line);
                bar(99, 268.f * moving->progress() / d.travelTicks, status);
                label(112, 13, white,
                      "TRAVEL: " + std::to_string(100 * moving->progress() / d.travelTicks) + "%");
                label(135, 12, white, "ANTI-CRUSH / RESET ON REWIND");
            } else if (lock){
                const auto &order = lock->getSequence();
                const auto progress = lock->getProgress();
                label(51, 18, status,
                      lock->isActive()               ? "ACCESS GRANTED"
                      : channels && lock->hasError() ? "ORDER ERROR / RESET"
                                                     : "AWAITING INPUT");
                if (channels){
                    label(77, 14, white,
                          "STEPS: " + std::to_string(progress) + " / " + std::to_string(order.size()));
                    bar(99, 268, line);
                    bar(99, 268.f * float(progress) / float(order.size()), status);
                }
                if (full)
                    for (std::size_t i = 0; i < order.size(); ++i){
                        const auto c = i < progress ? green : i == progress ? status : muted;
                        const float yy = 111.f + 20.f * float(i);
                        text(x + 12, y + yy, 13, c, std::to_string(i + 1) + ". " + m.getDisplayName(order[i]),
                             195.f);
                        text(x + 213, y + yy, 12, c, i < progress ? "OK" : i == progress ? "NEXT" : "WAIT", 65);
                    }
            } else if (relay){
                const float ratio = float(relay->getRemainingTicks()) / relay->getDurationTicks();
                label(50, 23, status,
                      seconds(relay->getRemainingTicks()) + " / " + seconds(relay->getDurationTicks()));
                bar(83, 268, line);
                bar(83, 268 * ratio, ratio <= .25f ? amber : green);
                label(94, 14, status, relay->isActive() ? "OUTPUT ACTIVE" : "OUTPUT STANDBY");
                label(118, 12, tint(actorAuthorityColor(relay->getActorFilter())),
                      actorAuthorityText(relay->getActorFilter()));
                label(134, 12, white,
                      relay->isRetriggerable() ? "RETRIGGER: ENABLED" : "RETRIGGER: AFTER EXPIRY");
                label(150, 12, white,
                      relay->getResetPolicy() == ResetPolicy::PersistAcrossRewinds ? "REWIND: RETAIN TIMER"
                                                                                   : "REWIND: RESET TIMER");
            } else if (sw && s.untimed()){
                label(51, 18, white, "LOCAL TRACE");
                label(80, 15, white, "E / RECALL");
                label(104, 12, muted, "OPTIONAL / NO TIME LIMIT");
            } else if (sw){
                label(51, 18, status,
                      sw->getSignalVisualKind() == SignalVisualKind::DataAuthorization
                          ? (sw->isActive() ? "DATA RECOVERED" : "DATA PENDING")
                          : (sw->isActive() ? "OUTPUT ACTIVE" : "OUTPUT STANDBY"));
                label(80, 15, tint(actorAuthorityColor(sw->getActorFilter())),
                      actorAuthorityText(sw->getActorFilter()));
                label(104, 12, white,
                      sw->getResetPolicy() == ResetPolicy::PersistAcrossRewinds ? "REWIND: RETAIN STATE"
                                                                                : "REWIND: RESET STATE");
            } else if (laser){
                label(51, 18, status,
                      laser->isActive()     ? "BARRIER ACTIVE"
                      : laser->isBypassed() ? "BYPASS ACTIVE"
                      : laser->isWarning()  ? "ACTIVATION IMMINENT"
                                            : "SAFE PASSAGE");
                const auto mode = laser->getMode();
                if (full)
                    label(77, 12, white,
                          mode == LaserMode::Periodic
                              ? "CONTROL: PERIODIC"
                              : std::string(mode == LaserMode::Hybrid ? "HYBRID / " : "SIGNAL / ") +
                                    logicTypeName(visual->logic));
                else if (channels)
                    label(77, 12, white, "CONTROL CHANNELS");
                if (channels && mode != LaserMode::SignalControlled){
                    const float cycle = float(laser->getActiveTicks() + laser->getInactiveTicks());
                    const float split = 268.f * laser->getActiveTicks() / cycle;
                    bar(99, 268, green);
                    bar(99, split, red);
                    panelFill(
                        {{x + 12 + std::min(266.f, 268.f * laser->getPhaseTicks() / cycle), y + 96}, {2, 11}},
                        white);
                    label(112, 14, white, "PHASE CHANGE: " + seconds(laser->getTicksUntilPhaseChange()));
                }
                label(140, 12, white, "RED: PLAYER LETHAL / ECHO BLOCKED");
            } else if (!full){
                label(51, 18, status,
                      safety                 ? "SAFETY HOLD"
                      : visual->actualActive ? "ACCESS GRANTED"
                                             : "ACCESS LOCKED");
            } else{
                const auto satisfied = std::count_if(visual->inputs.begin(), visual->inputs.end(),
                                                     [](const auto &i){ return i.isSatisfied(); });
                const auto required = parallel                                ? std::size_t(1)
                                      : visual->logic == LogicType::Threshold ? visual->threshold
                                                                              : total;
                label(51, 18, status,
                      safety                 ? "SAFETY HOLD"
                      : visual->actualActive ? "ACCESS GRANTED"
                                             : "ACCESS LOCKED");
                const std::string countText =
                    visual->logic == LogicType::Xor
                        ? std::to_string(satisfied) + (total == 2 ? " ON / EXACTLY ONE" : " ON / ODD REQUIRED")
                    : visual->logic == LogicType::Threshold && hasRailLabels(s.level())
                        ? std::to_string(satisfied) + " ON / MIN " + std::to_string(required)
                        : std::to_string(satisfied) + " / " + std::to_string(required);
                label(77, 14, white, std::string(logicTypeName(visual->logic)) + " | " + countText);
                bar(99, 268, line);
                bar(99,
                    visual->logic == LogicType::Xor ? (visual->requestedActive ? 268.f : 0.f)
                    : required ? 268.f * std::min(std::size_t(satisfied), required) / required
                               : 0.f,
                    status);
                const float left = x + 18, rightEdge = x + 274, cy = y + 120 + circuitH * .5f;
                const float phase = float(s.timeline().getCurrentTickCount() % 60) / 60.f;
                auto wire = [&](Vec2f from, Vec2f to, bool live){
                    panelLine(from.x, from.y, to.x, to.y, live ? green : line, 2);
                    if (live){
                        const auto p = from + (to - from) * phase;
                        panelFill({p - Vec2f{2, 2}, {4, 4}}, white);
                    }
                };
                auto node = [&](float nx, float ny, const SignalVisualInput &in){
                    panelFill({{nx - 5, ny - 5}, {10, 10}}, signalColor(in));
                    if (in.inverted)
                        panelFill({{nx - 5, ny - 9}, {10, 2}}, white);
                };
                if (advanced){
                    // Advanced operators are not a series circuit. Show independent
                    // input nodes with an explicit operator and evaluated output.
                    for (std::size_t i = 0; i < std::min<std::size_t>(total, 4); ++i){
                        const auto &in = visual->inputs[i];
                        const float nx = left + 16.f + 26.f * i;
                        node(nx, cy, in);
                    }
                    text(x + 138, cy - 7, 12, white, logicTypeName(visual->logic), 94);
                    wire({rightEdge - 28, cy}, {rightEdge, cy}, visual->requestedActive);
                } else if (total == 0 || total > 4){
                    wire({left, cy}, {rightEdge, cy}, visual->requestedActive);
                } else if (parallel){
                    const float start = left + 14, end = rightEdge - 14;
                    wire({left, cy}, {start, cy}, visual->requestedActive);
                    wire({end, cy}, {rightEdge, cy}, visual->requestedActive);
                    for (int pass = 0; pass < 2; ++pass)
                        for (std::size_t i = 0; i < total; ++i){
                            const auto &in = visual->inputs[i];
                            const bool live = in.isSatisfied();
                            if (live != (pass == 1))
                                continue;
                            const float ny = cy - 7.f * float(total - 1) + 14.f * i;
                            wire({start, cy}, {start, ny}, live);
                            wire({start, ny}, {end, ny}, live);
                            wire({end, ny}, {end, cy}, live);
                            node((start + end) * .5f, ny, in);
                        }
                } else{
                    float prev = left;
                    bool live = true;
                    for (std::size_t i = 0; i < total; ++i){
                        const float nx = left + (rightEdge - left) * float(i + 1) / float(total + 1);
                        const auto &in = visual->inputs[i];
                        wire({prev, cy}, {nx, cy}, live);
                        node(nx, cy, in);
                        live = live && in.isSatisfied();
                        prev = nx;
                    }
                    wire({prev, cy}, {rightEdge, cy}, visual->requestedActive);
                }
            }
            for (std::size_t i = 0; i < shown; ++i){
                const auto &in = visual->inputs[i];
                const float yy = y + base - 24.f + 24.f * i;
                const auto c =
                    visual->logic == LogicType::Xor ? (in.rawActive ? green : muted) : signalColor(in);
                const auto channel = inspectionInputLabel(in, visual->logic);
                auto source = m.getShortDisplayName(in.source);
                if (full && hasRailLabels(s.level())){
                    source = in.source.substr(0, in.source.find("_terminal"));
                    for (const auto &module : s.level().signalModules)
                        if (module.id == in.source && module.latch)
                            source += " [UNTIL R]";
                    for (char &ch : source)
                        ch = char(std::toupper(static_cast<unsigned char>(ch)));
                }
                const auto name =
                    full ? source + "  " +
                               (source.find("[UNTIL R]") != std::string::npos ? (in.inverted ? "OFF" : "ON")
                                                                              : channel)
                         : channel;
                panelFill({{x + 12, yy + 2}, {6, 14}}, c);
                text(x + 25, yy + 2, 13, white, name, 160);
                text(x + 194, yy + 2, 12, c, inspectionInputState(in, visual->logic), 86);
            }
            if (overflow && capacity > 0)
                label(base - 24 + 24 * float(shown), 13, muted,
                      "+" + std::to_string(total - shown) + " MORE SIGNALS");
            label(h - 17, 12, s.analysisFrozen() ? al_map_rgb(205, 171, 255) : muted, hint);
        }

        std::string hint(const GameplaySession &s){
            if (s.state() == State::Victory)
                return "LEVEL COMPLETE";
            if (s.state() == State::LaserFailure)
                return "LASER CONTACT";
            if (s.state() == State::TimeFailure)
                return "REWIND LIMIT EXHAUSTED";
            if (s.level().showBasicHints){
                if (!s.echo().isActive())
                    return s.world().isDoorOpen() ? "DOOR UNLOCKED! PRESS R TO CREATE AN ECHO"
                                                  : "MOVE TO THE YELLOW PRESSURE PLATE";
                if (!s.world().isDoorOpen())
                    return s.echo().isPlaybackFinished() ? "DOOR LOCKED! PRESS R TO RECORD A NEW ECHO"
                                                         : "YOUR ECHO IS REPLAYING. MOVE TOWARD THE DOOR";
                return "DOOR OPEN! CROSS TO THE GREEN EXIT";
            }
            return s.level().mechanicHint;
        }

        const char *notice(GameplaySession::RewindNotice n){
            using N = GameplaySession::RewindNotice;
            switch (n){
                case N::Created:
                    return "ECHO CREATED";
                case N::Replaced:
                    return "OLDEST ECHO REPLACED";
                case N::Capacity:
                    return "ECHO CAPACITY REACHED";
                case N::Disabled:
                    return "ECHO CREATION DISABLED";
                case N::Locked:
                    return "REWIND LIMIT REACHED";
                default:
                    return "";
            }
        }

        // World material and sprite geometry restored from the legacy renderer.
        // Simulation is independent; menus and HUD use separate logical views.
        // Render the world into an Allegro bitmap only during full rewind FX.
        // A textured mesh approximates the old radial shader using the same wave
        // and compression parameters; channel-separated additive passes restore RGB split.
        class TemporalScene {
                using Bitmap = std::unique_ptr<ALLEGRO_BITMAP, decltype(&al_destroy_bitmap)>;
                Bitmap scene_{nullptr, al_destroy_bitmap};

            public:
                bool ensure(Vec2i size){
                    if (size.x <= 0 || size.y <= 0)
                        return false;
                    if (scene_ && al_get_bitmap_width(scene_.get()) == size.x &&
                        al_get_bitmap_height(scene_.get()) == size.y)
                        return true;
                    const int previous = al_get_new_bitmap_flags();
                    al_set_new_bitmap_flags(ALLEGRO_VIDEO_BITMAP | ALLEGRO_MIN_LINEAR | ALLEGRO_MAG_LINEAR);
                    scene_.reset(al_create_bitmap(size.x, size.y));
                    al_set_new_bitmap_flags(previous);
                    return bool(scene_);
                }

                template<class Draw> void capture(const Viewport &view, Draw &&draw){
                    ALLEGRO_STATE saved;
                    al_store_state(&saved, ALLEGRO_STATE_TARGET_BITMAP | ALLEGRO_STATE_TRANSFORM |
                                               ALLEGRO_STATE_PROJECTION_TRANSFORM | ALLEGRO_STATE_BLENDER);

                    struct Restore {
                            ALLEGRO_STATE &state;

                            ~Restore(){
                                al_restore_state(&state);
                            }
                    } restore{saved};

                    al_set_target_bitmap(scene_.get());
                    ALLEGRO_TRANSFORM identity;
                    al_identity_transform(&identity);
                    al_use_transform(&identity);
                    al_reset_clipping_rectangle();
                    al_clear_to_color(al_map_rgb(15, 25, 35));
                    auto local = view;
                    local.offset = {0, 0};
                    local.physicalClip = {{0, 0}, view.clip().size};
                    draw(local, true);
                }

                void draw(const Viewport &view, const RewindEffect &effect){
                    AllegroViewScope scope(view);
                    const auto size = view.logical.size;
                    const auto pixel = view.clip().size;
                    Vec2f origin{.5f, .5f};
                    for (const auto &pose : effect.before())
                        if (!pose.echoId){
                            const auto c = pose.bounds.position + pose.bounds.size * .5f;
                            origin = {std::clamp(c.x / size.x, 0.f, 1.f), std::clamp(c.y / size.y, 0.f, 1.f)};
                            break;
                        }
                    const int nx = std::clamp(int(pixel.x / 9), 16, 180),
                              ny = std::clamp(int(pixel.y / 9), 16, 120);
                    std::vector<ALLEGRO_VERTEX> vertices;
                    vertices.reserve((nx + 1) * (ny + 1));
                    std::vector<temporalVisual::Sample> samples;
                    samples.reserve((nx + 1) * (ny + 1));
                    std::vector<int> indices;
                    indices.reserve(nx * ny * 6);
                    for (int y = 0; y <= ny; ++y)
                        for (int x = 0; x <= nx; ++x){
                            const Vec2f uv{float(x) / nx, float(y) / ny};
                            samples.push_back(
                                temporalVisual::sample(uv, origin, size.x / size.y, effect.progress()));
                            vertices.push_back({uv.x * size.x, uv.y * size.y, 0, 0, 0, {}});
                        }
                    for (int y = 0; y < ny; ++y)
                        for (int x = 0; x < nx; ++x){
                            int a = y * (nx + 1) + x, b = a + 1, c = a + nx + 1, d = c + 1;
                            indices.insert(indices.end(), {a, b, c, b, d, c});
                        }
                    ALLEGRO_STATE saved;
                    al_store_state(&saved, ALLEGRO_STATE_BLENDER);
                    for (int channel = 0; channel < 3; ++channel){
                        al_set_blender(ALLEGRO_ADD, ALLEGRO_ONE, channel == 0 ? ALLEGRO_ZERO : ALLEGRO_ONE);
                        for (std::size_t i = 0; i < vertices.size(); ++i){
                            auto &v = vertices[i];
                            const auto &s = samples[i];
                            const auto q = s.uv + s.split * float(1 - channel);
                            v.u = std::clamp(q.x * pixel.x, .5f, float(pixel.x) - .5f);
                            v.v = std::clamp(q.y * pixel.y, .5f, float(pixel.y) - .5f);
                            v.color = al_map_rgba_f(channel == 0 ? s.light : 0, channel == 1 ? s.light : 0,
                                                    channel == 2 ? s.light : 0, 1);
                        }
                        al_draw_indexed_prim(vertices.data(), nullptr, scene_.get(), indices.data(),
                                             int(indices.size()), ALLEGRO_PRIM_TRIANGLE_LIST);
                    }
                    // Add the cyan energy front without a shader or GPU readback.
                    for (std::size_t i = 0; i < vertices.size(); ++i){
                        const float g = samples[i].glow;
                        vertices[i].color = al_map_rgba_f(.08f * g, .58f * g, .78f * g, 0);
                    }
                    al_draw_indexed_prim(vertices.data(), nullptr, nullptr, indices.data(), int(indices.size()),
                                         ALLEGRO_PRIM_TRIANGLE_LIST);
                    al_restore_state(&saved);
                }
        };

        // A purely presentation-side field: monotonic UI time never enters simulation.
        void drawAnalysisField(const Viewport &view, Vec2f center, float strength, double now, bool reduced){
            if (strength <= 0.f)
                return;
            AllegroViewScope scope(view);
            const float w = view.logical.size.x, h = view.logical.size.y;
            const float width = std::min(64.f, std::min(w, h) * .12f);
            const auto purple = [&](float alpha){
                return al_map_rgba_f(.51f * alpha, .27f * alpha, .92f * alpha, alpha);
            };
            fill(view.logical, purple(.075f * strength));
            for (int i = 0; i < 16; ++i){
                const float a = .12f * strength * (1.f - float(i) / 16.f), d = width * i / 16.f,
                            step = width / 16.f + .15f;
                fill({{d, d}, {w - 2 * d, step}}, purple(a));
                fill({{d, h - d - step}, {w - 2 * d, step}}, purple(a));
                fill({{d, d + step}, {step, h - 2 * d - 2 * step}}, purple(a));
                fill({{w - d - step, d + step}, {step, h - 2 * d - 2 * step}}, purple(a));
            }
            al_draw_rectangle(2, 2, w - 2, h - 2, purple(.72f * strength), 2);
            if (reduced)
                return;
            constexpr float tau = 6.28318530718f;
            for (int i = 0; i < 3; ++i){
                const float p = float(std::fmod(now * .48 + i / 3.0, 1.0));
                al_draw_circle(center.x, center.y, 28.f + 100.f * p, purple((1.f - p) * .54f * strength), 1.6f);
            }
            for (int i = 0; i < 12; ++i){
                const float angle = tau * i / 12.f + float(std::fmod(now * .32, 6.28318530718));
                const float r = 49.f + 10.f * std::sin(angle * 3.f);
                al_draw_filled_circle(center.x + r * std::cos(angle), center.y + r * std::sin(angle), 1.9f,
                                      purple(.8f * strength));
            }
        }

        class GameplayRenderer {
            public:
                explicit GameplayRenderer(AllegroAssetManager &assets) : assets_(assets), actors_(assets){}

                // Warm the active full-size sheet and both exit states before interactive play.
                static std::array<std::string_view, 3> sheets(LevelID level, Ending ending){
                    auto sheet = sectorBackdrop(level.chapter, level.stage, int(ending));
                    if (sheet.empty())
                        sheet = medicalBackdrop(level.chapter, level.stage);
                    if (sheet.empty())
                        sheet = chapterThreeBackdrop(level.chapter, level.stage);
                    return {sheet, "mechanism_exit_idle", "mechanism_exit_active"};
                }

                void prepare(LevelID id, Ending ending){
                    for (auto key : sheets(id, ending))
                        if (!key.empty())
                            assets_.bitmap(key);
                }

                void prepare(const GameplaySession &s){
                    prepare({s.level().chapter, s.level().id}, s.finaleVariant().value_or(Ending::A));
                }

                void reset(){
                    extensions_.clear();
                    displayed_.reset();
                    opacity_ = 0;
                    analysisBlend_ = 0;
                    worldVisualTime_ = 0;
                    visualRewind_.clear();
                    visualLoop_ = 0;
                    lastDraw_ = al_get_time();
                }

                void draw(const GameplaySession &s, Vec2i size, bool paused, bool reducedRewind,
                          float extraction = -1.f, double now = al_get_time()){
                    const float delta = float(std::clamp(now - lastDraw_, 0.0, .1));
                    lastDraw_ = now;
                    const bool frozen = s.analysisFrozen() && !paused;
                    analysisBlend_ =
                        std::clamp(analysisBlend_ + (frozen ? 1.f : -1.f) * delta / .18f, 0.f, 1.f);
                    if (paused)
                        analysisBlend_ = 0;
                    if (!frozen && !paused){
                        worldVisualTime_ += delta;
                        visualRewind_.update(delta);
                    }
                    const auto loop = s.timeline().getLoopNumber();
                    if (!s.rewindEffect().isActive())
                        visualRewind_.clear();
                    else if (loop != visualLoop_){
                        visualRewind_.begin(s.rewindEffect().before(), s.rewindEffect().after(), .25f);
                        extensions_.clear();
                    }
                    visualLoop_ = loop;
                    const auto &w = s.world();
                    const float tile = float(w.getTileSize());
                    auto views = ViewportLayout::calculate(size, {w.getColumns() * tile, w.getRows() * tile});
                    if (extraction >= 0.f && !reducedRewind && views.world.valid()){
                        const float t = std::clamp(extraction / .48f, 0.f, 1.f);
                        const float zoom = 1.f + .42f * t * t * (3.f - 2.f * t);
                        const auto actor = s.player().getBounds();
                        const auto center = actor.position + actor.size * .5f;
                        const auto anchor = views.world.toPixel(center);
                        views.world.scale *= zoom;
                        views.world.offset = anchor - center * views.world.scale;
                    }
                    al_clear_to_color(al_map_rgb(0, 0, 0));
                    if (!views.canvas.valid())
                        return;
                    const auto white = al_map_rgb(220, 230, 240), cyan = al_map_rgb(110, 220, 240);
                    const auto green = al_map_rgb(69, 225, 155), amber = al_map_rgb(240, 190, 70);
                    // Authorization is independent of gates on the route, including closed return gates.
                    const bool authorized = s.objectivesReady();
                    const bool doorDiagnostics =
                        s.level().chapter == 99 || (s.level().chapter == 0 && s.level().id <= 3);
                    const bool guidedTraining = s.level().chapter == 0 && s.level().id >= 4;
                    const bool zeroRoom = hasRailLabels(s.level()) || s.level().chapter == 5 ||
                                          (s.level().chapter == 10 && s.level().id == 4);
                    const bool authoredExtraction = hasCampaignDevices(s.level());
                    auto text = [&](float x, float y, ALLEGRO_COLOR c, const std::string &value,
                                    int fontSize = 24){
                        al_draw_text(assets_.font("ui", fontSize), c, x, y, 0, value.c_str());
                    };
                    {
                        AllegroViewScope scope(views.hud);
                        const auto muted = al_map_rgb(132, 157, 178), violet = al_map_rgb(190, 151, 249),
                                   red = al_map_rgb(250, 108, 115), border = al_map_rgb(45, 75, 100);
                        for (int i = 0; i < 32; ++i)
                            fill({{0, float(i) * 105 / 32}, {1280, 105.f / 32 + .1f}},
                                 al_map_rgb(9 - i / 16, 24 - i / 3, 40 - i / 2));
                        fill({{0, 103}, {1280, 2}}, frozen ? violet : cyan);
                        fill({{192, 10}, {1, 62}}, border);
                        fill({{744, 10}, {1, 62}}, border);
                        auto label = [&](float x, float y, ALLEGRO_COLOR c, const std::string &str,
                                         int size = 14, const char *role = "data"){
                            al_draw_text(assets_.font(role, size), c, x, y, 0, str.c_str());
                        };
                        auto two = [](std::size_t v){ return (v < 10 ? "0" : "") + std::to_string(v); };
                        if (s.untimed()){
                            label(24, 25, cyan, "00:00", 31);
                            label(214, 27, white, "TRAINING CENTER   /   LOCAL", 22);
                            label(788, 27, muted, "ECHO PROTOCOL   /   INACTIVE", 18);
                            label(24, 82, muted, "WASD MOVE    E RECALL    F INSPECT    P PAUSE", 15);
                        } else{
                            const auto &t = s.timeline();
                            const auto limit = t.getLoopTickLimit(),
                                       ticks = std::min(t.getCurrentTickCount(), limit),
                                       remaining = limit - ticks;
                            const float sec = float(remaining) / 60.f,
                                        progress = float(remaining) / float(limit);
                            const auto clockColor = frozen                                       ? violet
                                                    : sec <= std::min(5.f, float(limit) / 240.f) ? red
                                                                                                 : cyan;
                            label(24, 10, muted, "LOOP");
                            label(22, 27, white, two(t.getLoopNumber()), 44, "display");
                            label(91, 47, violet,
                                  "ECHOES " + two(s.echo().getEchoCount()) + " / " +
                                      two(s.echo().getEchoLimit()),
                                  13);
                            const int centis = int(remaining * 100 / 60);
                            label(214, 10, frozen ? violet : muted, frozen ? "TIME FROZEN" : "TIME REMAINING");
                            label(212, 29, clockColor, two(centis / 100) + "." + two(centis % 100), 37);
                            for (int i = 0; i < 20; ++i){
                                const float x = 366 + i * 17.f;
                                fill({{x, 45}, {14, 17}}, border);
                                fill({{x, 45}, {14 * std::clamp(progress * 20 - i, 0.f, 1.f), 17}}, clockColor);
                            }
                            const auto count = s.echo().getEchoCount();
                            if (!count){
                                label(765, 10, violet,
                                      s.echo().getEchoLimit() ? "ECHO / STANDBY" : "ECHO / DISABLED", 15);
                                fill({{765, 44}, {484, 12}}, border);
                            }
                            // Fill down, then across. Reserve the bottom strip for controls and notices.
                            constexpr std::size_t rows = 4;
                            static_assert(EchoPlayer::MAX_ECHOES <= 3 * rows,
                                          "Increase HUD lane capacity before raising the Echo cap");
                            const auto columns = (count + rows - 1) / rows;
                            const int trackSize = columns == 3 ? 13 : 14;
                            const float textSpace =
                                al_get_text_width(assets_.font("data", trackSize), "#12 REPLAYING") + 9.f;
                            for (std::size_t i = 0; i < count; ++i){
                                const auto track = s.echo().playbackAt(i);
                                const auto c = al_map_rgb(track.color.r, track.color.g, track.color.b);
                                const float cell = 498.f / columns, x = 765.f + cell * (i / rows);
                                const float pitch = 68.f / std::min(count, rows),
                                            y = 6.f + (pitch - 17.f) * .5f + pitch * (i % rows);
                                const auto status = track.holding() ? "HOLDING" : "REPLAYING";
                                const bool solo = count == 1;
                                label(x, solo ? 10 : y, c,
                                      (solo ? "ECHO " : "#") + two(track.number) + " " + status,
                                      solo ? 16 : trackSize);
                                if (columns == 1)
                                    label(1207, solo ? 10 : y, c,
                                          std::to_string(int(track.progress() * 100)) + "%", solo ? 16 : 14);
                                const float left = solo ? x : x + textSpace, top = solo ? 44 : y + 5;
                                const float width =
                                    cell - 14 - (solo ? 0 : textSpace) - (columns == 1 && !solo ? 52 : 0);
                                const float h = solo ? 12 : 7;
                                fill({{left, top}, {width, h}}, border);
                                fill({{left, top}, {width * track.progress(), h}}, c);
                            }
                            fill({{20, 76}, {1240, 1}}, border);
                            label(24, 84, frozen ? violet : muted,
                                  frozen          ? "ANALYSIS / FROZEN   SPACE RESUME   F / ESC CLOSE"
                                  : s.inspected() ? "LIVE INSPECTION   SPACE FREEZE   F / ESC CLOSE"
                                                  : "WASD MOVE   R REWIND   E INTERACT   F INSPECT   P PAUSE",
                                  15);
                            label(600, 84, amber, notice(s.notice()), 13);
                            const auto left = t.getRemainingRewinds();
                            label(820, 84,
                                  left ? (*left == 0   ? red
                                          : *left == 1 ? amber
                                                       : cyan)
                                       : muted,
                                  left ? (*left == 0 ? "REWIND LOCKED"
                                                     : "REWINDS " + std::to_string(*left) + " LEFT")
                                       : "REWINDS UNLIMITED",
                                  14);
                            auto gateColor = authorized ? green : amber;
                            const char *gateLabel = authorized ? "EXTRACTION READY" : "EXIT / TASKS PENDING";
                            if (guidedTraining){
                                gateColor = cyan;
                                gateLabel = authorized ? "TRAINING / REACH EXIT" : "TRAINING / IN PROGRESS";
                            } else if (doorDiagnostics){
                                gateColor = w.isDoorOpen() ? green : red;
                                gateLabel = w.isDoorOpen() ? "SECURITY DOOR / OPEN" : "SECURITY DOOR / LOCKED";
                            }
                            fill({{990, 85}, {8, 8}}, gateColor);
                            label(1008, 82, gateColor, gateLabel, 15);
                        }
                    }
                    auto drawWorld = [&](const Viewport &worldView, bool suppressOverlay){
                        AllegroViewScope scope(worldView);
                        fill(worldView.logical, al_map_rgb(15, 25, 35));
                        WallGrid walls;
                        for (auto p : s.level().walls)
                            walls.emplace(p.x, p.y);
                        drawStaticScene(assets_, w, walls, s.level().environment, s.sceneProps(),
                                        s.level().chapter == 0 || hasCampaignDevices(s.level()),
                                        s.level().chapter == 1 && s.level().id == 5, s.level().chapter,
                                        s.level().id, int(s.finaleVariant().value_or(Ending::A)));
                        // Only authored, explicitly marked regions appear in the world.
                        if (!s.objectivesReady()){
                            const auto &task = s.level().runtime.objectives[s.runtime().completed()];
                            if (task.markRegion)
                                for (const auto &rule : task.requirements){
                                    if (rule.kind != LevelConditionKind::PlayerRegion)
                                        continue;
                                    const float t = float(w.getTileSize());
                                    const auto r = rule.region;
                                    const float x = r.position.x * t + 3, y = r.position.y * t + 3;
                                    const float right = (r.position.x + r.size.x) * t - 3,
                                                bottom = (r.position.y + r.size.y) * t - 3;
                                    const float pulse =
                                        .5f +
                                        .5f * std::sin(float(std::fmod(worldVisualTime_, 2.0)) * 3.14159265f);
                                    const auto color =
                                        tint({94, 226, 247, static_cast<std::uint8_t>(115 + 85 * pulse)});
                                    al_draw_filled_rectangle(x, y, right, bottom, tint({94, 226, 247, 18}));
                                    for (float xx : {x, right})
                                        for (float yy : {y, bottom}){
                                            const float dx = xx == x ? 10.f : -10.f,
                                                        dy = yy == y ? 10.f : -10.f;
                                            al_draw_line(xx, yy, xx + dx, yy, color, 2.f);
                                            al_draw_line(xx, yy, xx, yy + dy, color, 2.f);
                                        }
                                }
                        }
                        const auto exit = centered(w.getExitZone(), w.getExitZone().size * 1.6f);
                        bitmap(assets_, "mechanism_exit_idle", exit);
                        const bool safe = authorized && (s.level().chapter != 99 || w.isDoorOpen());
                        if (safe){
                            const float pulse =
                                .5f - .5f * std::cos(float(std::fmod(worldVisualTime_, 2.0)) * 3.14159265f);
                            bitmap(assets_, "mechanism_exit_active", exit,
                                   {255, 255, 255, static_cast<std::uint8_t>(145 + 110 * pulse)});
                            const auto r = w.getExitZone();
                            const auto c = r.position + r.size * .5f;
                            al_draw_rounded_rectangle(
                                r.position.x + 2, r.position.y + 2, r.position.x + r.size.x - 2,
                                r.position.y + r.size.y - 2, 3, 3,
                                tint({69, 225, 155, static_cast<std::uint8_t>(65 + 115 * pulse)}), 1.5f);
                            const float u = std::min(r.size.x, r.size.y);
                            al_draw_line(c.x - u * .12f, c.y + u * .03f, c.x, c.y - u * .10f,
                                         tint({175, 255, 205}), 1.8f);
                            al_draw_line(c.x, c.y - u * .10f, c.x + u * .12f, c.y + u * .03f,
                                         tint({175, 255, 205}), 1.8f);
                        }
                        w.getMechanismManager().visitObjects([&](const GameObject &object){
                            if (auto *p = dynamic_cast<const PressurePlate *>(&object)){
                                std::string id = "mechanism_plate_";
                                if (p->getActorFilter() == PlateActorFilter::PlayerOnly)
                                    id += "player_";
                                else if (p->getActorFilter() == PlateActorFilter::EchoOnly)
                                    id += "echo_";
                                bitmap(assets_, id + (p->isActive() ? "active" : "idle"), p->getBounds());
                                if (p->acceptsCrates()){
                                    const auto r = p->getBounds();
                                    // Small brass studs distinguish cargo-enabled plates without an overlay badge.
                                    for (float u : {.1f, .83f})
                                        for (float v : {.1f, .83f})
                                            fill(
                                                {r.position + Vec2f{r.size.x * u, r.size.y * v}, r.size * .07f},
                                                al_map_rgb(186, 149, 85));
                                }
                            } else if (auto *sw = dynamic_cast<const Switch *>(&object)){
                                const auto &b = sw->getBounds();
                                if (s.untimed()){
                                    const auto id = "trace_" + sw->getID();
                                    const float side = tile * 1.55f;
                                    const auto c = b.position + b.size * .5f;
                                    al_draw_filled_ellipse(c.x, c.y + side * .41f, side * .46f, side * .11f,
                                                           al_map_rgba_f(0, 0, 0, .42f));
                                    bitmap(assets_, id, centered(b, {side, side}),
                                           sw->isActive() ? Color::White : Color{208, 218, 230});
                                    return;
                                }
                                // Distinct textured equipment communicates purpose without floating labels.
                                const char *terminal = nullptr;
                                if ((s.level().chapter >= 1 && s.level().chapter <= 9) ||
                                    s.level().chapter == 10){
                                    if (sw->getID() == "monitor_terminal")
                                        terminal = "terminal_monitor";
                                    else if (sw->getID() == "maintenance_terminal")
                                        terminal = "terminal_service";
                                    else if (sw->getID() == "archive_terminal" ||
                                             sw->getID() == "record_terminal")
                                        terminal = "terminal_archive";
                                }
                                if (terminal){
                                    const float t = b.size.x;
                                    const bool monitor = sw->getID() == "monitor_terminal";
                                    const bool station = s.level().chapter == 1 && s.level().id == 5;
                                    if (station)
                                        terminal = sw->getID() == "maintenance_terminal" ? "station_service"
                                                                                         : "station_archive";
                                    auto *image = assets_.bitmap(terminal);
                                    const float iw = float(al_get_bitmap_width(image)),
                                                ih = float(al_get_bitmap_height(image));
                                    const float scale = std::min(t *
                                                                     (station   ? 2.25f
                                                                      : monitor ? 1.7f
                                                                                : 1.36f) /
                                                                     iw,
                                                                 t * (station ? 1.65f : 1.36f) / ih);
                                    const auto shell = centered(b, {iw * scale, ih * scale});
                                    // Low-key reflected light from the console base; no HUD brackets.
                                    const float pulse = .5f + .5f * std::sin(float(worldVisualTime_) * 3.f);
                                    const auto center =
                                        shell.position + Vec2f{shell.size.x * .5f, shell.size.y * .86f};
                                    const auto base =
                                        sw->isActive() ? Color{105, 225, 177, 255} : Color{94, 226, 247, 255};
                                    for (int i = 4; i >= 1; --i){
                                        const float spread = float(i) / 4.f;
                                        auto c = base;
                                        c.a = static_cast<std::uint8_t>(5 + 9 * pulse);
                                        al_draw_filled_ellipse(center.x, center.y,
                                                               shell.size.x * (.30f + .24f * spread),
                                                               t * (.06f + .13f * spread), tint(c));
                                    }
                                    bitmap(assets_, terminal, shell);
                                    return;
                                }
                                const auto sprite = centered(b, {b.size.y * 1.35f, b.size.y * 1.35f});
                                bitmap(assets_, sw->isActive() ? "mechanism_switch_on" : "mechanism_switch_off",
                                       sprite);
                                // Recessed lamp on the existing face: green/blue remains
                                // readable at small scales without changing the housing.
                                const auto c = b.position + b.size * .5f;
                                fill({c + Vec2f{-b.size.x * .14f, b.size.y * .18f},
                                      {b.size.x * .28f, b.size.y * .085f}},
                                     al_map_rgb(9, 17, 24));
                                fill({c + Vec2f{-b.size.x * .11f, b.size.y * .195f},
                                      {b.size.x * .22f, b.size.y * .055f}},
                                     sw->isActive() ? al_map_rgb(100, 255, 173) : al_map_rgb(92, 166, 255));
                                // Both 64x64 switch sprites have the same visible alpha bounds
                                // (15,4)-(49,60); outline the housing, not the transparent padding.
                                drawEchoOnlyOutline(
                                    {sprite.position +
                                         Vec2f{sprite.size.x * 15.f / 64.f, sprite.size.y * 4.f / 64.f},
                                     {sprite.size.x * 34.f / 64.f, sprite.size.y * 56.f / 64.f}},
                                    sw->getActorFilter());
                            } else if (auto *lock = dynamic_cast<const SequenceLock *>(&object)){
                                drawSequenceLock(*lock, assets_, s.inspectionPolicy());
                            } else if (auto *relay = dynamic_cast<const TimedSwitch *>(&object)){
                                drawTimedSwitch(*relay);
                            } else if (auto *laser = dynamic_cast<const LaserBarrier *>(&object)){
                                drawLaserBarrier(*laser);
                            } else if (auto *door = dynamic_cast<const Door *>(&object)){
                                const float desired = door->isOpen() ? 0.f : 1.f;
                                auto &extension = extensions_.try_emplace(door->getID(), desired).first->second;
                                const float step = (frozen || paused) ? 0.f : delta / .16f;
                                extension += std::clamp(desired - extension, -step, step);
                                const float travel = extension * extension * (3 - 2 * extension);
                                const auto visual = w.getMechanismManager().getVisualState(door->getID());
                                for (const auto &b : door->getBounds()){
                                    const bool horizontal = doorHorizontal(*door, b, walls, tile);
                                    bitmap(assets_,
                                           std::string("mechanism_door_") +
                                               (horizontal ? "horizontal_" : "vertical_") +
                                               (door->isOpen() ? "open" : "closed"),
                                           b);
                                    doorLights(*door, b, horizontal, visual, travel, s.inspectionPolicy());
                                }
                            }
                        });
                        for (const auto &gate : w.getPassageGates()){
                            bool northSouth = false;
                            if (hasRailLabels(s.level())){
                                const auto pos = gate.bounds().position;
                                // Single-tile filters take their orientation from the corridor walls.
                                northSouth =
                                    std::any_of(s.level().walls.begin(), s.level().walls.end(), [&](Vec2i p){
                                        return (p.x + 1) * tile == pos.x && p.y * tile == pos.y;
                                    });
                                auto *font = assets_.font("data", 12);
                                const auto kind = gate.kind();
                                if (!isDirectional(kind))
                                    bitmap(assets_,
                                           kind == PassageKind::EchoOnly ? "facility_floor_grate"
                                                                         : "facility_floor_clean",
                                           gate.bounds());
                                const char *tag = kind == PassageKind::PlayerOnly ? "PLAYER"
                                                  : kind == PassageKind::EchoOnly ? "ECHO"
                                                  : kind == PassageKind::Right    ? "EAST"
                                                  : kind == PassageKind::Left     ? "WEST"
                                                  : kind == PassageKind::Up       ? "NORTH"
                                                                                  : "SOUTH";
                                float width = float(al_get_text_width(font, tag)) + 8;
                                float x = northSouth ? pos.x - width - 3 : pos.x + (tile - width) * .5f;
                                float y = northSouth ? pos.y + 11 : pos.y - 23;
                                fill({{x, y}, {width, 17}}, tint({8, 17, 26, 240}));
                                al_draw_text(font, tint(passageColor(kind)), x + 4, y + 1, 0, tag);
                            }
                            drawPassageGate(gate, tile,
                                            static_cast<unsigned>(s.timeline().getCurrentTickCount()),
                                            northSouth);
                        }
                        // Recessed guide rails and a single moving armoured body. The
                        // travel direction is independent of the body's orientation.
                        for (const auto &barrier : w.getMovingBarriers()){
                            const auto a = barrier.startBounds(), b = barrier.endBounds();
                            const auto ac = a.position + a.size * .5f, bc = b.position + b.size * .5f;
                            const bool horizontalTravel = ac.y == bc.y;
                            const float gauge =
                                std::min(tile * .30f, (horizontalTravel ? a.size.y : a.size.x) * .30f);
                            const auto across = horizontalTravel ? Vec2f{0, 1} : Vec2f{1, 0};
                            // No sleepers or bright ladder-like crossbars.
                            for (float offset : {-gauge, gauge}){
                                const auto shift = across * offset;
                                const auto l = ac + shift, end = bc + shift;
                                al_draw_line(l.x, l.y, end.x, end.y, tint({10, 16, 21, 155}), 3.f);
                                al_draw_line(l.x, l.y, end.x, end.y, tint({126, 139, 148, 85}), 1.f);
                            }
                            const auto r = barrier.bounds();
                            const bool horizontalBody =
                                r.size.x == r.size.y ? horizontalTravel : r.size.x > r.size.y;
                            const std::string id = std::string("mechanism_moving_barrier_") +
                                                   (horizontalBody ? "horizontal_" : "vertical_") +
                                                   (barrier.blocked()  ? "blocked"
                                                    : barrier.moving() ? "moving"
                                                                       : "idle");
                            // Three-slice along the long axis. Keep both mechanical end
                            // housings proportional and stretch only the central armour.
                            const float length = horizontalBody ? r.size.x : r.size.y;
                            const float width = horizontalBody ? r.size.y : r.size.x;
                            const float cap = std::min(length * .28f, width * .625f);
                            const auto drawSlice = [&](float offset, float extent, float uvOffset,
                                                       float uvExtent){
                                const FloatRect dest =
                                    horizontalBody ? FloatRect{r.position + Vec2f{offset, 0}, {extent, width}}
                                                   : FloatRect{r.position + Vec2f{0, offset}, {width, extent}};
                                const FloatRect uv = horizontalBody ? FloatRect{{uvOffset, 0}, {uvExtent, 1}}
                                                                    : FloatRect{{0, uvOffset}, {1, uvExtent}};
                                region(assets_, id, dest, uv);
                            };
                            drawSlice(0, cap, 0, .25f);
                            drawSlice(cap, length - 2 * cap, .25f, .5f);
                            drawSlice(length - cap, cap, .75f, .25f);
                            const auto c = r.position + r.size * .5f;
                            const auto lamp = barrier.blocked()  ? al_map_rgb(255, 207, 80)
                                              : barrier.moving() ? al_map_rgb(108, 242, 255)
                                                                 : al_map_rgb(139, 155, 169);
                            // Two small inset indicators near the armour ends.
                            for (float offset : {-(length * .5f - cap * .48f), length * .5f - cap * .48f}){
                                const auto p = c + (horizontalBody ? Vec2f{offset, 0} : Vec2f{0, offset});
                                const Vec2f size =
                                    horizontalBody ? Vec2f{2.5f, width * .15f} : Vec2f{width * .15f, 2.5f};
                                fill(centered({p, {0, 0}}, size + Vec2f{2, 2}), al_map_rgb(10, 18, 24));
                                fill(centered({p, {0, 0}}, size), lamp);
                            }
                        }
                        for (const auto &crate : w.getCrates()){
                            const auto r = crate.bounds();
                            fill({r.position + Vec2f{3, 4}, r.size}, tint({0, 0, 0, 90}));
                            region(assets_, "world_prop_0", r,
                                   {{11.f / 128, 4.f / 128}, {106.f / 128, 120.f / 128}});
                        }
                        // Sequence inputs need identifiable labels even when an Echo-only
                        // source cannot offer an ordinary player interaction prompt.
                        const auto &manager = w.getMechanismManager();
                        std::set<MechanismID> labeled;
                        if (revealsLogic(s.inspectionPolicy())){
                            for (const auto &definition : s.level().sequenceLocks)
                                for (const auto &id : definition.sequence)
                                    labeled.insert(id);
                            for (const auto &module : s.level().signalModules)
                                for (const auto &input : module.condition.inputs)
                                    labeled.insert(input.source);
                        }
                        if (authoredExtraction)
                            labeled.clear(); // Discover connections through inspection, not map labels.
                        // Faceplate names identify the controls without revealing their wiring.
                        if (hasRailLabels(s.level()))
                            for (const auto &plate : s.level().plates)
                                labeled.insert(plate.id);
                        if (zeroRoom){
                            for (const auto &sw : s.level().switches)
                                if (sw.id.find("_terminal") == std::string::npos)
                                    labeled.insert(sw.id);
                            for (const auto &relay : s.level().timedSwitches)
                                labeled.insert(relay.id);
                        }
                        for (const auto &id : labeled){
                            const auto *trigger = manager.findTrigger(id);
                            const auto *sw = dynamic_cast<const Switch *>(trigger);
                            const auto *plate = dynamic_cast<const PressurePlate *>(trigger);
                            const auto *relay = dynamic_cast<const TimedSwitch *>(trigger);
                            if (!sw && !plate && !relay)
                                continue;
                            const auto b = sw      ? sw->getBounds()
                                           : plate ? plate->getBounds()
                                                   : relay->getBounds();
                            const auto center = b.position + b.size * .5f;
                            auto *font = assets_.font("data", 13);
                            std::string name = zeroRoom ? id : manager.getShortDisplayName(id);
                            if (zeroRoom)
                                for (char &ch : name)
                                    ch = ch == '_' ? ' ' : char(std::toupper(static_cast<unsigned char>(ch)));
                            const float width = float(al_get_text_width(font, name.c_str())) + 10.f;
                            const float x = std::clamp(center.x - width * .5f, 0.f,
                                                       std::max(0.f, views.world.logical.size.x - width));
                            const float below =
                                s.untimed() ? center.y + tile * .8f : b.position.y + b.size.y + 9.f;
                            const bool above = zeroRoom && (id == "call" || id == "signature");
                            const float y = !above && below + 19.f <= views.world.logical.size.y
                                                ? below
                                                : std::max(0.f, b.position.y - 28.f);
                            fill({{x, y}, {width, 19.f}}, tint({9, 19, 30, 232}));
                            al_draw_text(font, trigger->isActive() ? green : al_map_rgb(190, 151, 249),
                                         x + width * .5f, y + 2, ALLEGRO_ALIGN_CENTER, name.c_str());
                        }
                        auto departure = RewindPose::capture(s.player());
                        departure.moving = false;
                        actors_.draw(s.player(), s.echo(), visualRewind_, views.world.logical.size,
                                     reducedRewind || extraction >= 0.f, worldVisualTime_,
                                     extraction >= 0.f ? &departure : nullptr, suppressOverlay);
                        if (!paused && !frozen && !s.inspected() && s.state() == State::Playing)
                            if (auto p = w.getNearbyInteractionPosition(s.player().getBounds())){
                                const float ww = views.world.logical.size.x, hh = views.world.logical.size.y;
                                const float pw = 164, ph = 34;
                                if (ww >= pw + 4 && hh >= ph + 4){
                                    const float x = std::clamp(p->x - pw * .5f, 2.f, ww - pw - 2.f),
                                                y = std::clamp(p->y - 44 - ph, 2.f, hh - ph - 2.f);
                                    fill({{x, y}, {pw, ph}}, tint({9, 19, 30, 242}));
                                    fill({{x, y}, {3, ph}}, cyan);
                                    al_draw_text(assets_.font("data", 15), cyan, x + pw * .5f, y + 8,
                                                 ALLEGRO_ALIGN_CENTER,
                                                 s.untimed() ? "E / RECALL" : "E / INTERACT");
                                }
                            }
                    };
                    if (extraction < 0.f && visualRewind_.isActive() && !reducedRewind &&
                        temporal_.ensure(views.world.clip().size)){
                        temporal_.capture(views.world, drawWorld);
                        temporal_.draw(views.world, visualRewind_);
                    } else
                        drawWorld(views.world, false);
                    const auto actor = s.player().getBounds();
                    drawAnalysisField(views.world, actor.position + actor.size * .5f,
                                      analysisBlend_ * analysisBlend_ * (3 - 2 * analysisBlend_), now,
                                      reducedRewind);
                    if (!paused && s.state() == State::Playing){
                        if (s.inspected() && displayed_ != s.inspected()){
                            displayed_ = s.inspected();
                            opacity_ = 0;
                        }
                        if (displayed_ && !s.inspectionInRange(*displayed_)){
                            displayed_.reset();
                            opacity_ = 0;
                        }
                        if (s.inspected())
                            opacity_ = std::min(1.f, opacity_ + delta / .12f);
                        else{
                            opacity_ = std::max(0.f, opacity_ - delta / .12f);
                            if (opacity_ == 0)
                                displayed_.reset();
                        }
                        AllegroViewScope scope(views.canvas);
                        drawInspection(assets_, s, views, displayed_, opacity_);
                    } else{
                        displayed_.reset();
                        opacity_ = 0;
                    }
                    {
                        AllegroViewScope scope(views.tutorial);
                        fill(views.tutorial.logical, al_map_rgb(16, 33, 52));
                        fill({{24, 650}, {1232, 56}}, al_map_rgb(16, 33, 52));
                        const bool objective = s.level().showBasicHints;
                        const bool note = !objective && !s.previewingHiddenInspection() &&
                                          !s.level().mechanicHint.empty() &&
                                          (guidedTraining || !(doorDiagnostics ? w.isDoorOpen() : authorized));
                        const auto accent =
                            objective ? ((doorDiagnostics ? w.isDoorOpen() : authorized) ? green : amber)
                                      : al_map_rgb(175, 133, 255);
                        fill({{24, 650}, {4, 56}}, accent);
                        auto heading =
                            objective ? std::string("OBJECTIVE")
                            : note    ? std::string(guidedTraining ? "TRAINING GUIDE" : "FIELD NOTE")
                                      : "SECTOR / " + (s.level().chapter == 10
                                                           ? std::string("H") + (s.level().id < 10 ? "0" : "") +
                                                                 std::to_string(s.level().id)
                                                           : LevelID{s.level().chapter, s.level().id}.str());
                        auto message = objective || note ? hint(s) : s.level().name;
                        const auto &runtime = s.level().runtime;
                        const auto &progress = s.runtime();
                        // In hidden lab previews suppress authored notes and events, not mandatory objectives.
                        if (!s.previewingHiddenInspection() && progress.activeEvent()){
                            message = runtime.events[*progress.activeEvent()].text;
                            heading = "EVENT";
                        } else if (!s.previewingHiddenInspection() && progress.hint() &&
                                   (s.untimed() || guidedTraining || !s.objectivesReady())){
                            message = runtime.hints[*progress.hint()].text;
                            heading = guidedTraining ? "TRAINING GUIDE" : "FIELD NOTE";
                        } else if (!runtime.objectives.empty()){
                            message = s.objectivesReady() ? "ALL OBJECTIVES COMPLETE / REACH EXIT"
                                                          : runtime.objectives[progress.completed()].text;
                            heading = "TASK " + std::to_string(progress.completed()) + " / " +
                                      std::to_string(runtime.objectives.size());
                        }
                        text(42, 663, accent, heading, 17);
                        int fontSize = 21;
                        auto *font = assets_.font("ui", fontSize);
                        while (fontSize > 15 && al_get_text_width(font, message.c_str()) > 1040)
                            font = assets_.font("ui", --fontSize);
                        while (!message.empty() && al_get_text_width(font, message.c_str()) > 1040)
                            message.pop_back();
                        al_draw_text(font, white, 190, 660, 0, message.c_str());
                        text(190, 686, white,
                             frozen          ? "TIME FROZEN  |  SPACE RESUME  |  F / ESC CLOSE"
                             : s.inspected() ? "LIVE INSPECTION  |  SPACE FREEZE  |  F / ESC CLOSE"
                             : s.untimed()
                                 ? "WASD MOVE  |  E RECALL  |  F INSPECT  |  P / ESC PAUSE"
                                 : "WASD MOVE  |  E INTERACT  |  F INSPECT  |  R REWIND  |  P / ESC PAUSE",
                             16);
                    }
                }

            private:
                AllegroAssetManager &assets_;
                AllegroActorRenderer actors_;
                TemporalScene temporal_;
                RewindEffect visualRewind_;
                int visualLoop_ = 0;
                std::unordered_map<MechanismID, float> extensions_;
                double lastDraw_ = al_get_time(), worldVisualTime_ = 0;
                std::optional<MechanismID> displayed_;
                float opacity_ = 0, analysisBlend_ = 0;
        };
    }

    int runAllegroGameplay(AllegroPlatform &platform, AllegroAssetManager &assets, int tutorial,
                           bool developerLab, bool direct, bool vsync, const std::filesystem::path &assetRoot,
                           bool accountTest, std::optional<InspectionPolicy> preview, int launchChapter,
                           int previewOperation){
        using M = MenuPage;
        using A = AllegroGameMenu::Action;
        GameplaySession session(1, developerLab, preview);
        GameplayRenderer renderer(assets);
        MenuFlow flow(developerLab);
        AllegroGameMenu menu(assets, vsync);
        // No audition clips are registered in the game.
        audio::AudioEvents soundEvents;
        audio::AudioManager sound(assetRoot / "audio", audio::makeAllegroBackend());
        NarrativePlayback narrative(trainingNarrative(flow.catalog()));
        AllegroNarrativeRenderer narrativeRenderer(assets);
        audio::GameplayAudio effects(sound);
        audio::Score score(sound);
        std::string uiCue;
        std::optional<MechanismID> terminalPending;
        double terminalBegan = 0, coreGuard = 0;
        constexpr double terminalDuration = 2.2;
        bool narrativeInputGuard = false;
        double narrativeGuardUntil = 0;
        // Fade the outgoing scene to black, switch only at full black, then reveal.
        // Updates and ESC are gated for the entire transition.
        enum class NarrativeFade { Idle, Out, In };
        NarrativeFade narrativeFade = NarrativeFade::Idle;
        double fadeBegan = 0;
        std::function<void()> fadeAction;
        constexpr double fadeOutSeconds = .30, fadeInSeconds = .48;
        auto revealNarrative = [&] {
            if (auto *scene = narrative.scene(); scene && !scene->background.empty())
                assets.bitmap(scene->background);
            narrativeFade = NarrativeFade::In;
            fadeBegan = al_get_time();
            platform.clearNarrativeInput();
        };
        auto fadeTo = [&](std::function<void()> action){
            if (narrativeFade != NarrativeFade::Idle)
                return;
            fadeAction = std::move(action);
            narrativeFade = NarrativeFade::Out;
            fadeBegan = al_get_time();
            platform.clearNarrativeInput();
        };
        auto drawNarrativeFade = [&] {
            if (narrativeFade == NarrativeFade::Idle)
                return;
            const bool out = narrativeFade == NarrativeFade::Out;
            const float t = std::clamp(
                float((al_get_time() - fadeBegan) / (out ? fadeOutSeconds : fadeInSeconds)), 0.f, 1.f);
            const float eased = t * t * (3.f - 2.f * t);
            const auto size = platform.displaySize();
            al_draw_filled_rectangle(0, 0, float(size.x), float(size.y),
                                     al_map_rgba_f(0, 0, 0, out ? eased : 1.f - eased));
        };
        const auto legacy = profileStorage(assetRoot, accountTest);
        const bool persistent = !direct && !developerLab;
        AccountManager accounts(legacy);
        SettingsManager settings(legacy, persistent);
        flow.display = settings.display();
        bool observedFullscreen = platform.fullscreen();
        auto flushSettings = [&] {
            const auto &old = settings.personal();
            if (flow.personal.volume != old.volume || flow.personal.reducedRewind != old.reducedRewind){
                if (!settings.setPersonal(flow.personal)){
                    flow.personal = settings.personal();
                    flow.status = "Unable to save personal settings.";
                }
            }
            if (platform.fullscreen() != observedFullscreen){
                observedFullscreen = platform.fullscreen();
                flow.display.mode = observedFullscreen ? DisplayMode::Borderless : DisplayMode::Windowed;
            }
            const auto &d = settings.display();
            if (flow.display.mode != d.mode || flow.display.vsync != d.vsync){
                if (!settings.setDisplay(flow.display)){
                    flow.display = settings.display();
                    flow.status = "Unable to save display settings.";
                }
            }
        };
        if (accountTest)
            std::cout << "Account test mode: isolated credential store\n";
        al_set_window_title(platform.display(), "Chrono Heist");
        VolumeDrag volumeDrag;
        auto go = [&](M page){
            volumeDrag.cancel();
            if (flow.accountPage())
                flow.auth.clear();
            flow.show(page);
            flow.auth.passwordOnly = page == M::ChangePassword || page == M::DeleteAccount;
            platform.setTextEntry(flow.accountPage());
            platform.setPaused(page != M::Playing);
            platform.discardCatchup();
        };
        auto back = [&] {
            volumeDrag.cancel();
            flushSettings();
            if (flow.accountPage())
                flow.auth.clear();
            flow.back();
            platform.setTextEntry(flow.accountPage());
            if (flow.page() == M::Authentication){
                flow.auth.setName(accounts.rememberedName());
                flow.auth.remember = !flow.auth.values[0].empty();
            }
            platform.setPaused(flow.page() != M::Playing);
            platform.discardCatchup();
        };
        bool measureVictoryDraw = false, warmVictoryPending = false, victoryTransition = false;
        float warmVictoryScale = 0.f;
        double victoryTransitionBegan = 0.0;
        constexpr double victoryTransitionDuration = 3.0;
        constexpr double victoryRevealDuration = .65;
        double victoryRevealBegan = -1.0;
        bool presentingFinale = false;
        auto start = [&](LevelID id, bool bypass = false){
            if (!bypass && !flow.unlocked(id))
                return;
            const bool finale = id.chapter == 9 && id.stage == 3;
            auto variant = narrative.story().resolvedEnding();
            if (finale && developerLab && previewOperation >= 0 && previewOperation < 4)
                variant = static_cast<Ending>(previewOperation);
            if (finale && !flow.developer() && (!variant || !LevelCatalog::finale(flow.catalog(), *variant))){
                flow.status = "Core authorization is not available.";
                return;
            }
            // Never mark a mission played when its mandatory art cannot be prepared.
            try{
                renderer.prepare(id, variant.value_or(Ending::A));
            } catch (const std::runtime_error &e){
                if (bypass)
                    throw;
                std::cerr << "[assets] " << e.what() << '\n';
                flow.status = "Mission unavailable. Check game assets.";
                return;
            }
            if (!flow.markPlayed(id, bypass)){
                flow.status = "Unable to save progress. Operation not started.";
                return;
            }
            if (finale && variant && LevelCatalog::finale(flow.catalog(), *variant)){
                if (!session.selectFinale(*variant))
                    return;
            } else if (!session.selectLevel(id))
                return;
            effects.reset();
            soundEvents.enter(session);
            victoryTransition = false;
            victoryRevealBegan = -1.0;
            flow.status.clear();
            warmVictoryPending = true;
            renderer.reset();
            go(M::Playing);
            if (finale && flow.resumeFinale(session, narrative)){
                presentingFinale = true;
                warmVictoryPending = false;
                go(M::Victory);
                revealNarrative();
                return;
            }
            narrative.lifecycle(session);
            if (narrative.active())
                revealNarrative();
        };
        auto selectOperation = [&](LevelID target){
            if (!flow.unlocked(target))
                return;
            if (flow.developer()){
                start(target);
                return;
            }
            narrative.leaveLevel();
            session.closeInspection();
            flow.chapter = target.chapter;
            go(M::Levels);
            flow.selectSector(target);
        };
        auto restart = [&] {
            if (!flow.markPlayed({session.level().chapter, session.level().id})){
                flow.status = "Unable to save progress. Operation not restarted.";
                return;
            }
            victoryTransition = false;
            victoryRevealBegan = -1.0;
            session.restart();
            uiCue = "restart";
            effects.reset();
            soundEvents.enter(session);
            flow.status.clear();
            warmVictoryPending = true;
            renderer.reset();
            go(M::Playing);
            narrative.lifecycle(session);
            if (narrative.active())
                revealNarrative();
        };
        auto auth = [&] {
            narrative.resetSession();
            narrativeInputGuard = false;
            victoryTransition = false;
            go(M::Authentication);
            flow.auth.clear();
            flow.auth.setName(accounts.rememberedName());
            flow.auth.remember = !flow.auth.values[0].empty();
        };
        auto enterProfile = [&] {
            flow.agent = accounts.name();
            flow.status.clear();
            flow.switchTimelineProfile(
                persistent ? std::optional<std::filesystem::path>(accounts.progressPath()) : std::nullopt);
            narrative.restoreStory(flow.timelineStory());
            settings.switchProfile(accounts.progressPath());
            flow.personal = settings.personal();
            go(M::Main);
        };
        flow.personal = settings.personal();
        if (direct){
            accounts.guest();
            start({launchChapter, tutorial}, true);
        } else
            auth();
        std::cout << "PASS: Local authentication and profile storage initialized\n";
        auto activate = [&](const AllegroGameMenu::Button &b, int direction = 1){
            if (!b.enabled){
                uiCue = "denied";
                return;
            }
            if ((flow.page() == M::Pause || flow.page() == M::Failure) && flow.saveError &&
                (b.action == A::Main || b.action == A::Restart || b.action == A::Back) &&
                !flow.saveStory(narrative.story())){
                flow.status = "Unable to save operation records. Try again.";
                return;
            }
            if (flow.page() == M::Victory &&
                (b.action == A::Next || b.action == A::Training || b.action == A::Restart ||
                 b.action == A::Main || b.action == A::Back)){
                if (flow.saveError && !flow.complete({session.level().chapter, session.level().id},
                                                     &narrative.story(), session.completionStats())){
                    flow.status = "Unable to save progress. Try again.";
                    return;
                }
            }
            const auto priorPage = flow.page();
            if (b.action == A::Back || b.action == A::AuthBack)
                uiCue = "back";
            else if (b.action == A::Adjust || b.action == A::Defaults)
                uiCue = "setting";
            else if (b.action == A::Tab || b.action == A::TrainingPage)
                uiCue = "page";
            else if (b.action >= A::Archive && b.action <= A::ReviewIntel)
                uiCue = "archive";
            else if (b.action >= A::TimelineOpen && b.action <= A::TimelineName)
                uiCue = "timeline";
            else if (b.action == A::Debrief)
                uiCue = "debrief";
            else if (b.action != A::None)
                uiCue = "select";
            switch (b.action){
                case A::Start:
                    go(M::Start);
                    break;
                case A::Resume:
                    selectOperation(flow.resume());
                    break;
                case A::Chapters: {
                    go(M::Chapters);
                    const int target = flow.campaignFocus();
                    const auto bs = menu.buttons(flow, session, platform);
                    for (std::size_t i = 0; i < bs.size(); ++i)
                        if (bs[i].action == A::Chapter && bs[i].value == target && bs[i].enabled){
                            flow.selected = i;
                            break;
                        }
                    break;
                }
                case A::TrainingCenter:
                    go(M::Levels);
                    flow.openTraining();
                    break;
                case A::Archive:
                    go(M::Archive);
                    break;
                case A::ReviewIntel:
                    if (auto stats = session.completionStats())
                        flow.reviewIntel(*stats);
                    break;
                case A::ArchiveSection:
                    flow.selectArchiveSection(b.value);
                    break;
                case A::ArchivePage:
                    flow.changeArchivePage(b.value);
                    break;
                case A::DocumentPage:
                    flow.changeDocumentPage(b.value);
                    break;
                case A::TimelineOpen:
                    if (b.value >= 0)
                        flow.openTimeline(std::size_t(b.value));
                    break;
                case A::TimelineRequest:
                    if (flow.requestTimeline(TimelinePanel(b.value)))
                        platform.setTextEntry(flow.timelinePanel() == TimelinePanel::Rename);
                    break;
                case A::TimelineBranch:
                    if (b.value >= 0)
                        flow.requestTimeline(TimelinePanel::Branch, std::size_t(b.value));
                    break;
                case A::TimelineName:
                    break;
                case A::TimelineConfirm:
                    if (flow.confirmTimeline()){
                        effects.reset();
                        uiCue = "timeline";
                        narrative.restoreStory(flow.timelineStory());
                        session.closeInspection();
                        platform.setTextEntry(false);
                        platform.discardCatchup();
                    }
                    break;
                case A::ArchiveRecord:
                    if (b.value >= 0)
                        flow.openArchiveRecord(std::size_t(b.value));
                    break;
                case A::TrainingPage:
                    flow.changeTrainingPage(b.value);
                    break;
                case A::RequiredTraining:
                    if (flow.unlocked({0, b.value})){
                        go(M::Levels);
                        flow.openTraining();
                        flow.selectSector({0, b.value});
                    }
                    break;
                case A::Chapter:
                    if (flow.chapterAccessible(b.value)){
                        flow.chapter = b.value;
                        go(M::Levels);
                        if (auto target = flow.selectionTarget(b.value))
                            flow.selectSector(*target);
                    }
                    break;
                case A::Level:
                    break; // Selection only; launch is a separate action.
                case A::LaunchLevel:
                    start({flow.chapter, b.value});
                    break;
                case A::Training:
                    if (flow.saveError && !flow.complete({session.level().chapter, session.level().id},
                                                         &narrative.story(), session.completionStats())){
                        flow.status = "Unable to save progress. Try again.";
                        break;
                    }
                    if (auto target = flow.optionalTraining())
                        selectOperation(*target);
                    break;
                case A::Controls:
                    go(M::Controls);
                    break;
                case A::About:
                    go(M::About);
                    break;
                case A::Settings:
                    flow.settings();
                    platform.setPaused(true);
                    platform.discardCatchup();
                    break;
                case A::NewGame:
                    go(M::NewGame);
                    break;
                case A::Reset:
                    if (flow.newGame()){
                        narrative.restoreStory(flow.timelineStory());
                        session.closeInspection();
                        go(M::Start);
                    } else
                        flow.status = "Unable to reset progress. Existing progress retained.";
                    break;
                case A::Exit:
                    go(M::Exit);
                    break;
                case A::Quit:
                    platform.requestClose();
                    break;
                case A::Back:
                    back();
                    break;
                case A::Restart:
                    restart();
                    break;
                case A::Main:
                    effects.reset();
                    narrative.leaveLevel();
                    session.closeInspection();
                    go(M::Main);
                    break;
                case A::Debrief:
                    if (flow.page() == M::Victory && narrative.hasCompletion())
                        fadeTo([&] { narrative.beginCompletion(); });
                    break;
                case A::Next: {
                    if (flow.saveError && !flow.complete({session.level().chapter, session.level().id},
                                                         &narrative.story(), session.completionStats())){
                        flow.status = "Unable to save progress. Try again.";
                        break;
                    }
                    const auto next = flow.nextLevel({session.level().chapter, session.level().id});
                    if (next && flow.unlocked(*next))
                        selectOperation(*next);
                    else if (!next)
                        restart();
                    break;
                }
                case A::Tab:
                    volumeDrag.cancel();
                    flushSettings();
                    flow.selectSettingsTab(b.value);
                    break;
                case A::Adjust:
                    if (b.value >= 0 && b.value < 4)
                        flow.personal.volume[std::size_t(b.value)] =
                            std::clamp(flow.personal.volume[std::size_t(b.value)] + 10 * direction, 0, 100);
                    else if (b.value == 4){
                        if (!platform.setFullscreen(!platform.fullscreen()))
                            std::cerr << "WARNING: fullscreen toggle failed\n";
                    } else if (b.value == 5)
                        flow.display.vsync = !flow.display.vsync;
                    else if (b.value == 6)
                        flow.personal.reducedRewind = !flow.personal.reducedRewind;
                    flushSettings();
                    break;
                case A::Defaults:
                    flow.personal = PersonalSettings{};
                    flow.display = DisplaySettings{};
                    if (platform.fullscreen() && !platform.setFullscreen(false))
                        flow.display.mode = DisplayMode::Borderless;
                    flushSettings();
                    break;
                case A::Field:
                    break;
                case A::Remember:
                    flow.auth.remember = !flow.auth.remember;
                    break;
                case A::Register:
                    go(M::Registration);
                    break;
                case A::AuthBack:
                    auth();
                    break;
                case A::Login: {
                    std::string error;
                    if (accounts.login(flow.auth.values[0], flow.auth.values[1], error)){
                        accounts.rememberName(flow.auth.remember);
                        enterProfile();
                    } else{
                        flow.auth.message = error;
                        flow.auth.error = true;
                        std::fill(flow.auth.values[1].begin(), flow.auth.values[1].end(), '\0');
                        flow.auth.values[1].clear();
                        flow.auth.cursors[1] = 0;
                        flow.selected = 1;
                    }
                    break;
                }
                case A::CreateAccount: {
                    if (flow.auth.values[1] != flow.auth.values[2]){
                        flow.auth.message = "Access codes do not match.";
                        flow.auth.error = true;
                        break;
                    }
                    std::string error;
                    const auto name = flow.auth.values[0];
                    if (accounts.registerAccount(name, flow.auth.values[1], error)){
                        auth();
                        flow.auth.setName(name);
                        flow.auth.message = "Agent created. Sign in to continue.";
                        flow.selected = 1;
                    } else{
                        flow.auth.message = error;
                        flow.auth.error = true;
                    }
                    break;
                }
                case A::Guest:
                    accounts.guest();
                    enterProfile();
                    break;
                case A::Profile:
                    go(M::Profile);
                    break;
                case A::Logout:
                    flushSettings();
                    accounts.logout();
                    flow.agent.clear();
                    flow.switchProfile(std::nullopt);
                    flow.personal = PersonalSettings{};
                    settings.switchProfile(legacy);
                    flow.personal = settings.personal();
                    auth();
                    break;
                case A::ChangePassword:
                    if (!flow.agent.empty())
                        go(M::ChangePassword);
                    break;
                case A::DeleteAccount:
                    if (!flow.agent.empty())
                        go(M::DeleteAccount);
                    break;
                case A::ApplyPassword: {
                    if (flow.auth.values[1] != flow.auth.values[2]){
                        flow.auth.message = "New access codes do not match.";
                        flow.auth.error = true;
                        break;
                    }
                    std::string error;
                    if (accounts.changePassword(flow.auth.values[0], flow.auth.values[1], error)){
                        go(M::Profile);
                        flow.status = "Access code updated.";
                    } else{
                        flow.auth.message = error;
                        flow.auth.error = true;
                    }
                    break;
                }
                case A::ConfirmDelete: {
                    std::string error;
                    if (accounts.deleteAccount(flow.auth.values[0], error)){
                        flow.agent.clear();
                        flow.switchProfile(std::nullopt);
                        settings.switchProfile(legacy);
                        flow.personal = settings.personal();
                        auth();
                        flow.auth.message = "Agent deleted.";
                        flow.status.clear();
                    } else{
                        flow.auth.message = error;
                        flow.auth.error = true;
                    }
                    break;
                }
                case A::None:
                    break;
            }
            if ((flow.accountPage() && flow.auth.error) || flow.saveError ||
                (b.action == A::Login && flow.page() == priorPage))
                uiCue = "denied";
            else if (uiCue == "select" && priorPage != flow.page())
                uiCue = "confirm";
        };
        auto finishNarrative = [&] {
            if (presentingFinale){
                presentingFinale = false;
                if (!flow.complete({9, 3}, &narrative.story(), session.completionStats()))
                    flow.status = "Could not save the ending. Return to retry.";
            }
            if (victoryTransition)
                victoryTransitionBegan = al_get_time();
            if (flow.page() == M::Victory){
                menu.setDebriefState(narrative.hasCompletion(), narrative.completionPending());
                flow.selected = 0;
            }
        };
        auto advanceNarrative = [&](bool skip){
            auto perform = [&, skip] {
                const bool wasChoice = narrative.choice() != nullptr;
                if (skip)
                    narrative.skip();
                else
                    narrative.advance();
                if (!narrative.active())
                    finishNarrative();
                else if (!wasChoice && narrative.choice()){
                    narrativeInputGuard = true;
                    narrativeGuardUntil = al_get_time() + .25;
                    platform.clearNarrativeInput();
                }
            };
            if (skip ? narrative.skipEndsPlayback() : narrative.advanceEndsPlayback())
                fadeTo(perform);
            else
                perform();
        };
        auto confirmChoice = [&](std::size_t index){
            if (!narrative.choiceAvailable(index)){
                uiCue = "denied";
                return;
            }
            auto perform = [&, index] {
                const auto *choice = narrative.choice();
                if (!choice || narrative.historyOpen() || !narrative.choiceAvailable(index) ||
                    index >= choice->options.size())
                    return;
                if (!flow.confirmStoryChoice(narrative.story(), choice->decision,
                                             choice->options[index].value)){
                    flow.status = "Unable to save decision. Try again.";
                    return;
                }
                if (narrative.choose(index)){
                    uiCue = "confirm";
                    if (!narrative.active())
                        finishNarrative();
                    narrativeInputGuard = true;
                    narrativeGuardUntil = al_get_time() + .25;
                    platform.clearNarrativeInput();
                }
            };
            if (narrative.choiceEndsPlayback(index))
                fadeTo(perform);
            else
                perform();
        };
        auto updateGame = [&](const PlatformFrame &frame, float dt){
            if (narrativeFade != NarrativeFade::Idle){
                const double elapsed = al_get_time() - fadeBegan;
                if (narrativeFade == NarrativeFade::Out && elapsed >= fadeOutSeconds){
                    auto action = std::move(fadeAction);
                    fadeAction = {};
                    if (action)
                        action();
                    revealNarrative();
                } else if (narrativeFade == NarrativeFade::In && elapsed >= fadeInSeconds){
                    narrativeFade = NarrativeFade::Idle;
                    narrativeInputGuard = true;
                    narrativeGuardUntil = al_get_time() + .25;
                    platform.clearNarrativeInput();
                }
                return;
            }
            if (narrativeInputGuard){
                if (al_get_time() < narrativeGuardUntil || platform.narrativeControlsHeld())
                    return;
                narrativeInputGuard = false;
                platform.clearNarrativeInput();
                return;
            }
            if (narrative.active()){
                narrative.update(dt);
                const auto view = ViewportLayout::calculate(platform.displaySize(), {1280, 720}).menu;
                if (frame.tab){
                    narrative.toggleHistory();
                    narrativeRenderer.resetHistoryScroll();
                } else if (frame.leftClick){
                    if (auto pos = view.fromPixel(frame.clickPosition)){
                        if (AllegroNarrativeRenderer::historyButton.contains(*pos)){
                            narrative.toggleHistory();
                            narrativeRenderer.resetHistoryScroll();
                        } else if (AllegroNarrativeRenderer::skipButton.contains(*pos))
                            advanceNarrative(true);
                        else if (!narrative.historyOpen()){
                            if (const auto *choice = narrative.choice()){
                                if (AllegroNarrativeRenderer::confirmChoiceButton.contains(*pos))
                                    confirmChoice(narrative.selectedChoice());
                                else
                                    for (std::size_t i = 0; i < choice->options.size(); ++i)
                                        if (AllegroNarrativeRenderer::choiceButton(i).contains(*pos)){
                                            narrative.focusChoice(i);
                                            break;
                                        }
                            } else
                                advanceNarrative(false);
                        }
                    }
                } else if (narrative.historyOpen()){
                    if (frame.menuUp)
                        narrativeRenderer.scroll(1);
                    if (frame.menuDown)
                        narrativeRenderer.scroll(-1);
                } else if (narrative.choice()){
                    if (frame.menuUp)
                        narrative.moveChoice(-1);
                    else if (frame.menuDown)
                        narrative.moveChoice(1);
                    else if (frame.confirm)
                        confirmChoice(narrative.selectedChoice());
                } else if (frame.toggleView || frame.confirm)
                    advanceNarrative(false);
                return;
            }
            if (flow.page() == M::Playing){
                if (victoryTransition){
                    if (al_get_time() - victoryTransitionBegan >= victoryTransitionDuration){
                        uiCue = "victory";
                        measureVictoryDraw = true;
                        victoryTransition = false;
                        victoryRevealBegan = al_get_time();
                        go(M::Victory);
                        if (session.finaleVariant() && narrative.beginCompletion()){
                            presentingFinale = true;
                            revealNarrative();
                        }
                    }
                    return;
                }
                InputFrame movement = frame.movement;
                bool rewindRequested = frame.rewind;
                const auto &manager = session.world().getMechanismManager();
                const bool finishingTerminal = terminalPending.has_value();
                const bool confirming = narrative.corePreview().has_value();
                if (confirming){
                    if (frame.pause || platform.paused()){
                        uiCue = "cancel";
                        narrative.cancelCore();
                        platform.clearNarrativeInput();
                        return;
                    }
                    if (frame.confirm && !narrative.coreAllowed())
                        uiCue = "denied";
                    if (!frame.confirm || al_get_time() < coreGuard || !narrative.coreAllowed())
                        return;
                    platform.clearNarrativeInput();
                    movement = {};
                    rewindRequested = false;
                } else if (terminalPending){
                    if (platform.paused()){
                        terminalPending.reset();
                        platform.clearNarrativeInput();
                        session.closeInspection();
                        go(M::Pause);
                        return;
                    }
                    const auto transfer =
                        transferState(al_get_time() - terminalBegan, terminalDuration, frame.pause);
                    if (transfer == TransferState::Cancelled){
                        terminalPending.reset();
                        platform.clearNarrativeInput();
                        return;
                    }
                    if (transfer == TransferState::Reading)
                        return;
                    const auto target = manager.nearbyInteractionID(session.player().getBounds());
                    movement = {};
                    rewindRequested = false;
                    movement.interact = target == terminalPending;
                    terminalPending.reset();
                    platform.clearNarrativeInput();
                } else{
                    if (platform.paused() || frame.pause){
                        session.closeInspection();
                        go(M::Pause);
                        return;
                    }
                    if (movement.interact && !rewindRequested && !session.analysisFrozen() && !frame.inspect &&
                        !frame.toggleView && (hasCampaignDevices(session.level()))){
                        const auto target = manager.nearbyInteractionID(session.player().getBounds());
                        if (target && (*target == "monitor_terminal" || *target == "maintenance_terminal" ||
                                       *target == "archive_terminal" || *target == "record_terminal")){
                            if (manager.getSignal(*target)){
                                uiCue = "denied";
                                return;
                            } // Already retrieved; do not toggle off.
                            terminalPending = target;
                            terminalBegan = al_get_time();
                            platform.clearNarrativeInput();
                            return;
                        }
                    }
                }
                if (!confirming && !finishingTerminal && frame.tab && !frame.inspect)
                    session.cycleInspection();
                if (!confirming && !finishingTerminal &&
                    session.handleAnalysisInput(frame.inspect, frame.toggleView)){
                    platform.discardCatchup();
                    return; // Never simulate on the freeze/resume edge.
                }
                if (session.analysisFrozen())
                    return; // UI still ticks; E/R pulses are consumed, not queued.
                const auto station = narrative.corePreview();
                const auto target = movement.interact
                                        ? manager.nearbyInteractionID(session.player().getBounds())
                                        : std::optional<MechanismID>{};
                const bool oldSignal = target && manager.getSignal(*target);
                const auto *relay =
                    target ? dynamic_cast<const TimedSwitch *>(manager.findTrigger(*target)) : nullptr;
                const int previousTicks = relay ? relay->getRemainingTicks() : 0;
                const bool discontinuity = narrative.tick(session, movement, rewindRequested, confirming);
                soundEvents.observe(session, rewindRequested);
                if (station)
                    uiCue = manager.getSignal(*station) ? "accepted" : "denied";
                else if (narrative.corePreview())
                    uiCue = "verify";
                else if (target && !rewindRequested && !finishingTerminal && !discontinuity &&
                         manager.getSignal(*target) == oldSignal)
                    uiCue = relay && relay->getRemainingTicks() > previousTicks ? "timed" : "denied";
                if (narrative.corePreview()){
                    coreGuard = al_get_time() + .35;
                    platform.clearNarrativeInput();
                    session.closeInspection();
                    return;
                }
                flow.syncStoryAccess(narrative.story());
                if (session.state() != State::Victory && !flow.saveStory(narrative.story())){
                    flow.status = "Unable to save operation records. Try again.";
                    if (!narrative.active() && session.state() == State::Playing){
                        session.closeInspection();
                        go(M::Pause);
                        return;
                    }
                }
                if (narrative.active())
                    revealNarrative();
                if (session.state() != State::Playing){
                    if (session.state() == State::Victory){
                        const auto begin = al_get_time();
                        if (session.finaleVariant() && !flow.developer() && !flow.saveFinaleVictory(session))
                            flow.status = "Recovery unavailable. Finish playback to save.";
                        if (!session.finaleVariant() &&
                            !flow.complete({session.level().chapter, session.level().id}, &narrative.story(),
                                           session.completionStats()))
                            flow.status = "Unable to save completion. Select next to retry.";
                        std::clog << "[Victory] completion/save: " << (al_get_time() - begin) * 1000.0
                                  << " ms\n";
                        menu.setDebriefState(narrative.hasCompletion(), narrative.completionPending());
                        victoryTransition = true;
                        victoryTransitionBegan = al_get_time();
                        platform.discardCatchup();
                    } else
                        go(M::Failure);
                    return;
                }
                if (discontinuity){
                    if (session.rewindEffect().isActive())
                        renderer.reset();
                    platform.discardCatchup();
                }
                return;
            }
            if (flow.page() == M::Victory && victoryRevealBegan >= 0 &&
                al_get_time() - victoryRevealBegan < victoryRevealDuration)
                return;
            if (flow.page() == M::Pause && frame.pause){
                activate({{}, "", "", A::Back});
                return;
            }
            if (flow.page() == M::Archive && flow.timelinePanel() == TimelinePanel::Rename){
                const auto bs = menu.buttons(flow, session, platform);
                if (bs.empty())
                    return;
                flow.selected = std::min(flow.selected, bs.size() - 1);
                const auto view = ViewportLayout::calculate(platform.displaySize(), {1280, 720}).menu;
                if (frame.leftClick){
                    if (auto pos = view.fromPixel(frame.clickPosition))
                        for (std::size_t i = 0; i < bs.size(); ++i)
                            if (bs[i].rect.contains(*pos)){
                                flow.selected = i;
                                activate(bs[i]);
                                return;
                            }
                    return;
                }
                if (bs[flow.selected].action == A::TimelineName)
                    flow.timelineName.edit(0, frame.textEdits);
                if (frame.arrowUp)
                    flow.selected = (flow.selected + bs.size() - 1) % bs.size();
                else if (frame.arrowDown || frame.tab)
                    flow.selected = (flow.selected + 1) % bs.size();
                else if (frame.confirm){
                    if (bs[flow.selected].action == A::TimelineName)
                        flow.selected = (flow.selected + 1) % bs.size();
                    else
                        activate(bs[flow.selected]);
                }
                return;
            }
            if (flow.accountPage()){
                const auto bs = menu.buttons(flow, session, platform);
                if (bs.empty())
                    return;
                flow.selected = std::min(flow.selected, bs.size() - 1);
                const auto view = ViewportLayout::calculate(platform.displaySize(), {1280, 720}).menu;
                if (frame.leftClick){
                    if (auto pos = view.fromPixel(frame.clickPosition))
                        for (std::size_t i = 0; i < bs.size(); ++i)
                            if (bs[i].rect.contains(*pos)){
                                flow.selected = i;
                                activate(bs[i]);
                                return;
                            }
                    return;
                }
                const auto &before = bs[flow.selected];
                if (before.action == A::Field)
                    flow.auth.edit(std::size_t(before.value), frame.textEdits);
                if (frame.arrowUp)
                    flow.selected = (flow.selected + bs.size() - 1) % bs.size();
                else if (frame.arrowDown || frame.tab)
                    flow.selected = (flow.selected + 1) % bs.size();
                else if (frame.confirm){
                    if (before.action == A::Field)
                        flow.selected = (flow.selected + 1) % bs.size();
                    else
                        activate(before);
                }
                return;
            }
            if (flow.page() == M::Settings && frame.tab){
                volumeDrag.cancel();
                flushSettings();
                flow.selectSettingsTab(flow.settingsTab + 1);
                return;
            }
            const auto view = ViewportLayout::calculate(platform.displaySize(), {1280, 720}).menu;
            const bool audio = flow.page() == M::Settings && flow.settingsTab == 0;
            if (!audio || !volumeDrag.active(frame.pointerEpoch)){
                if (volumeDrag.index >= 0){
                    volumeDrag.cancel();
                    flushSettings();
                }
            }
            if (volumeDrag.index >= 0 && !frame.leftClick){
                if (frame.leftHeld || frame.leftReleased)
                    flow.personal.volume[std::size_t(volumeDrag.index)] =
                        VolumeDrag::value(view, frame.leftReleased ? frame.releasePosition : frame.mouse);
                if (!frame.leftHeld || frame.leftReleased){
                    volumeDrag.cancel();
                    flushSettings();
                }
                return;
            }
            if (flow.page() == M::Levels){
                if ((flow.chapter == 0 || flow.trainingPageCount() > 1) &&
                    (frame.menuLeft || frame.menuRight)){
                    flow.changeTrainingPage(frame.menuLeft ? -1 : 1);
                    return;
                }
                const auto ls = flow.visibleLevels();
                const auto count =
                    flow.levelNavigationCount(); // Rows plus cross-track and optional mission return.
                flow.selected = std::min(flow.selected, count - 1);
                if (frame.menuUp)
                    flow.selected = (flow.selected + count - 1) % count;
                if (frame.menuDown)
                    flow.selected = (flow.selected + 1) % count;
                const auto levelButtons = menu.buttons(flow, session, platform);
                if (frame.leftClick){
                    if (auto pos = view.fromPixel(frame.clickPosition))
                        for (std::size_t i = 0; i < levelButtons.size(); ++i){
                            const auto &b = levelButtons[i];
                            if (!b.rect.contains(*pos))
                                continue;
                            if (b.action == A::Level){
                                flow.selected = i;
                                uiCue = b.enabled ? "select" : "denied";
                            } else
                                activate(b);
                            return;
                        }
                    return;
                }
                if (frame.confirm){
                    if (flow.selected >= ls.size())
                        activate(levelButtons[flow.selected]);
                    else if (flow.unlocked({flow.chapter, ls[flow.selected]->id}))
                        start({flow.chapter, ls[flow.selected]->id});
                    else if (levelButtons.size() > count && levelButtons.back().action == A::RequiredTraining)
                        activate(levelButtons.back());
                    else
                        uiCue = "denied";
                }
                return;
            }
            const auto bs = menu.buttons(flow, session, platform);
            if (bs.empty())
                return;
            flow.selected = std::min(flow.selected, bs.size() - 1);
            if (flow.page() == M::Settings){
                if (frame.menuUp)
                    flow.moveSettings(-1, bs.size());
                if (frame.menuDown)
                    flow.moveSettings(1, bs.size());
                if (flow.selected < 4){
                    if (frame.menuLeft || frame.menuRight){
                        flow.selectSettingsTab(flow.settingsTab + (frame.menuLeft ? -1 : 1));
                        return;
                    }
                    if (frame.confirm){
                        flow.selected = 4;
                        return;
                    }
                }
            } else if (flow.page() == M::Chapters || flow.page() == M::Archive){
                if (flow.page() == M::Archive && flow.currentArchiveRecord() &&
                    (frame.menuLeft || frame.menuRight || frame.wheelPage)){
                    flow.changeDocumentPage(frame.menuLeft ? -1 : frame.menuRight ? 1 : frame.wheelPage);
                    return;
                }
                if (flow.page() == M::Archive && flow.timelinePanel() == TimelinePanel::List &&
                    !flow.currentArchiveRecord() && (frame.menuLeft || frame.menuRight)){
                    if (flow.reviewingIntel()){
                        flow.changeArchivePage(frame.menuLeft ? -1 : 1);
                        return;
                    }
                    flow.selectArchiveSection((int(flow.archiveSection()) + (frame.menuLeft ? 4 : 1)) % 5);
                    return;
                }
                const int direction = frame.menuUp ? -1 : frame.menuDown ? 1 : 0;
                if (direction || !bs[flow.selected].enabled){
                    for (std::size_t i = 0; i < bs.size(); ++i){
                        flow.selected = (flow.selected + bs.size() + (direction < 0 ? -1 : 1)) % bs.size();
                        if (bs[flow.selected].enabled)
                            break;
                    }
                }
            } else{
                if (frame.menuUp)
                    flow.selected = (flow.selected + bs.size() - 1) % bs.size();
                if (frame.menuDown)
                    flow.selected = (flow.selected + 1) % bs.size();
            }
            if (frame.leftClick){
                volumeDrag.cancel();
                if (auto pos = view.fromPixel(frame.clickPosition))
                    for (std::size_t i = 0; i < bs.size(); ++i)
                        if (bs[i].rect.contains(*pos)){
                            if (flow.page() == M::Chapters && !bs[i].enabled){
                                uiCue = "denied";
                                return;
                            }
                            flow.selected = i;
                            const auto &b = bs[i];
                            if (audio && b.action == A::Adjust && b.value >= 0 && b.value < 4){
                                if (pos->x >= VolumeDrag::trackX - 20 &&
                                    pos->x <= VolumeDrag::trackX + VolumeDrag::trackWidth + 20){
                                    volumeDrag.begin(b.value, frame.pointerEpoch);
                                    flow.personal.volume[std::size_t(b.value)] =
                                        VolumeDrag::value(view, frame.leftReleased ? frame.releasePosition
                                                                : frame.leftHeld   ? frame.mouse
                                                                                   : frame.clickPosition);
                                    if (!frame.leftHeld || frame.leftReleased)
                                        volumeDrag.cancel();
                                }
                            } else
                                activate(b);
                            return;
                        }
            }
            if (flow.page() == M::Settings && (frame.menuLeft || frame.menuRight) &&
                bs[flow.selected].action == A::Adjust){
                activate(bs[flow.selected], frame.menuLeft ? -1 : 1);
                return;
            }
            if (frame.confirm)
                activate(bs[flow.selected]);
            else if (frame.toggleView && (flow.page() == M::Victory || flow.page() == M::Failure))
                activate(bs.front());
        };
        // Debounce the brief selection. Issue at most one speculative load per
        // presented frame on the display thread. Launch also works without a dwell.
        std::array<std::string_view, 3> pendingArt{};
        std::size_t nextArt = pendingArt.size();
        double warmAfter = 0;
        auto previousSelection = std::make_tuple(M::Playing, -1, std::size_t(0), -1);
        auto warmSelection = [&] {
            const auto current = std::make_tuple(flow.page(), flow.chapter, std::size_t(flow.selected),
                                                 flow.page() == M::Archive ? int(flow.archiveSection())
                                                                           : int(flow.trainingPage()));
            if (current == previousSelection && nextArt == pendingArt.size())
                return;
            previousSelection = current;
            std::array<std::string_view, 3> wanted{};
            if (flow.page() == M::Levels){
                const auto levels = flow.visibleLevels();
                if (flow.selected < levels.size()){
                    LevelID id{flow.chapter, levels[flow.selected]->id};
                    if (flow.unlocked(id)){
                        auto variant = narrative.story().resolvedEnding().value_or(Ending::A);
                        if (developerLab && previewOperation >= 0 && previewOperation < 4)
                            variant = Ending(previewOperation);
                        wanted = GameplayRenderer::sheets(id, variant);
                    }
                }
            } else if (flow.page() == M::Archive && flow.archiveSection() != ArchiveSection::Timeline &&
                       flow.archiveSection() != ArchiveSection::Achievements){
                wanted = {"ui_archive_papers", "ui_archive_clip", "ui_archive_screen"};
            }
            if (wanted != pendingArt){
                pendingArt = wanted;
                warmAfter = al_get_time() + .16;
                nextArt = 0;
            }
            if (nextArt < pendingArt.size() && al_get_time() >= warmAfter){
                auto id = pendingArt[nextArt++];
                if (!id.empty()){
                    try{
                        assets.bitmap(id);
                    } catch (const std::runtime_error &e){
                        std::cerr << "[prefetch] " << e.what() << '\n';
                    }
                }
            }
        };
        platform.run(
            [&](const PlatformFrame &frame, float dt){
                const auto previousDoc = flow.documentPage();
                const auto previousVolume = flow.personal.volume;
                const auto previousTab = flow.settingsTab;
                updateGame(frame, dt);
                if (flow.page() == M::Archive && previousDoc != flow.documentPage())
                    uiCue = "archive";
                if (flow.page() == M::Settings &&
                    (previousVolume != flow.personal.volume || previousTab != flow.settingsTab))
                    uiCue = "setting";
                const bool frozen = flow.page() == M::Playing && session.analysisFrozen();
                const auto page = flow.page();
                if (page != M::Pause && page != M::Settings){
                    const bool mission =
                        page == M::Playing || page == M::Victory || page == M::Failure || flow.reviewingIntel();
                    const auto room = mission ? audio::location(session.level().chapter, session.level().id)
                                      : page == M::Archive ? "archive"
                                      : page == M::About   ? "credits"
                                                           : "menu";
                    score.present(audio::moment(room, narrative.scene() ? narrative.scene()->id : "",
                                                narrative.beatIndex()));
                }
                const auto mode = !platform.focused() || flow.page() == M::Pause ? audio::Mode::Paused
                                  : narrative.active()                           ? audio::Mode::Dialogue
                                  : frozen                                       ? audio::Mode::Frozen
                                                                                 : audio::Mode::Active;
                sound.update(flow.personal.volume, mode, dt);
                menu.setAudioReady(sound.ready());
                soundEvents.presentation(
                    int(flow.page()), int(flow.selected), frozen, terminalPending.value_or(""),
                    narrative.scene() && narrative.channel() != NarrativeChannel::Local ? narrative.scene()->id
                                                                                        : "");
                effects.dispatch(soundEvents.take(), mode, platform.focused(), dt, uiCue);
                uiCue.clear();
            },
            [&](const RuntimeInput &input, bool paused){
                assets.beginFrame();
                warmSelection();
                if (!input.leftHeld())
                    flushSettings();
                if (narrative.active()){
                    narrativeRenderer.draw(narrative, platform.displaySize(), flow.saveError);
                    drawNarrativeFade();
                    return;
                }
                if (flow.page() == M::Playing && paused && narrative.corePreview())
                    narrative.cancelCore();
                if (flow.page() == M::Playing && paused && !terminalPending && !victoryTransition &&
                    narrativeFade == NarrativeFade::Idle){
                    session.closeInspection();
                    go(M::Pause);
                }
                if (flow.page() == M::Playing){
                    const auto view = ViewportLayout::calculate(platform.displaySize(), {1280, 720}).menu;
                    if (view.valid() && (warmVictoryPending || warmVictoryScale != view.scale)){
                        const auto begin = al_get_time();
                        renderer.prepare(session);
                        menu.warmVictoryFrame(flow, session, platform, input);
                        warmVictoryPending = false;
                        warmVictoryScale = view.scale;
                        platform.discardCatchup();
                        std::clog << "[Victory] gameplay-entry warmup: " << (al_get_time() - begin) * 1000.0
                                  << " ms\n";
                    }
                }
                if (flow.page() == M::Playing || flow.page() == M::Pause)
                    renderer.draw(
                        session, platform.displaySize(), flow.page() == M::Pause, flow.personal.reducedRewind,
                        victoryTransition
                            ? float((al_get_time() - victoryTransitionBegan) / victoryTransitionDuration)
                            : -1.f);
                if (flow.page() == M::Playing && narrative.corePreview()){
                    const auto view = ViewportLayout::calculate(platform.displaySize(), {1280, 720}).menu;
                    if (view.valid())
                        drawCoreOrder(assets, view, narrative);
                    return;
                }
                if (flow.page() == M::Playing && terminalPending){
                    const auto view = ViewportLayout::calculate(platform.displaySize(), {1280, 720}).menu;
                    if (view.valid()){
                        const float t =
                            std::clamp(float((al_get_time() - terminalBegan) / terminalDuration), 0.f, 1.f);
                        const auto *profile =
                            terminalProfile({session.level().chapter, session.level().id}, *terminalPending);
                        drawTransfer(assets, view, profile, t);
                    }
                    return;
                }
                if (flow.page() == M::Playing && victoryTransition){
                    menu.drawVictoryTransition(
                        session, platform,
                        float((al_get_time() - victoryTransitionBegan) / victoryTransitionDuration),
                        flow.personal.reducedRewind);
                    drawNarrativeFade();
                    return;
                }
                if (flow.page() != M::Playing){
                    const bool measure = measureVictoryDraw && flow.page() == M::Victory;
                    const auto begin = measure ? al_get_time() : 0.0;
                    const auto misses = menu.victoryCacheMisses();
                    menu.draw(flow, session, platform, input, flow.page() == M::Pause);
                    if (flow.page() == M::Victory && victoryRevealBegan >= 0){
                        const float t = std::clamp(
                            float((al_get_time() - victoryRevealBegan) / victoryRevealDuration), 0.f, 1.f);
                        const auto size = platform.displaySize();
                        al_draw_filled_rectangle(0, 0, float(size.x), float(size.y),
                                                 al_map_rgba_f(0, 0, 0, 1.f - t * t * (3.f - 2.f * t)));
                        if (t >= 1.f)
                            victoryRevealBegan = -1.0;
                    }
                    if (measure){
                        std::clog << "[Victory] first result draw: " << (al_get_time() - begin) * 1000.0
                                  << " ms; typography misses: " << (menu.victoryCacheMisses() - misses) << "\n";
                        measureVictoryDraw = false;
                    }
                }
                drawNarrativeFade();
            },
            [&] {
                if (narrative.corePreview()){
                    uiCue = "cancel";
                    narrative.cancelCore();
                    platform.clearNarrativeInput();
                    return true;
                }
                if (terminalPending){
                    terminalPending.reset();
                    platform.clearNarrativeInput();
                    return true;
                }
                if (narrativeInputGuard || narrativeFade != NarrativeFade::Idle)
                    return true;
                if (narrative.active()){
                    if (narrative.historyOpen())
                        narrative.toggleHistory();
                    return true;
                }
                if (victoryTransition || (flow.page() == M::Victory && victoryRevealBegan >= 0))
                    return true;
                if (flow.page() == M::Victory){
                    activate({{}, "", "", A::Main});
                    return true;
                }
                if (flow.page() == M::Playing && session.closeInspection()){
                    platform.discardCatchup();
                    return true;
                }
                activate({{}, "", "", A::Back});
                return true;
            },
            true);
        flushSettings();
        return 0;
    }
} // namespace chrono

#ifdef CHRONO_AUDIO_BENCH
#include "AudioBench.inl"
#endif
#ifdef CHRONO_VISUAL_GATE
// Test-only entry point shares the private world renderer, without opening a player profile.
#include "VisualGate.inl"
#endif
