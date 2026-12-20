#include "Gameplay/AllegroGameplay.h"
#include "Levels/LevelCatalog.h"
#include "Gameplay/ProfileStorage.h"
#include "Platform/RuntimeAssets.h"

#include <filesystem>
#include <memory>
#include "SettingsManager.h"

#include <optional>
#include "Platform/AllegroPlatform.h"
#include "Platform/AllegroViewport.h"
#include "Platform/AllegroAssetManager.h"

#include <allegro5/allegro_font.h>
#include <allegro5/allegro_ttf.h>
#include <allegro5/allegro_primitives.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>

int main(int argc, char **argv){
    try{
        using namespace chrono;
        std::optional<std::filesystem::path> explicitRoot;
        bool vsync = false, auditOnly = false, diagnostic = false, developerLab = false;
        int tutorial = 1, previewOperation = -1;
        std::optional<int> chapter;
        bool direct = false, accountTest = false;
        std::optional<bool> vsyncOverride;
        std::optional<InspectionPolicy> preview;
        for (int i = 1; i < argc; ++i){
            const std::string arg = argv[i];
            if (arg == "--vsync")
                vsyncOverride = true;
            else if (arg == "--no-vsync")
                vsyncOverride = false;
            else if (arg == "--audit-assets")
                auditOnly = true;
            else if (arg == "--diagnostic")
                diagnostic = true;
            else if (arg == "--account-test")
                accountTest = true;
            else if (arg == "--dev"){
                developerLab = true;
                direct = true;
            } else if (arg == "--variant"){
                if (++i >= argc || std::string(argv[i]).size() != 1 || argv[i][0] < 'A' || argv[i][0] > 'D')
                    throw std::invalid_argument("--variant expects A, B, C or D");
                previewOperation = argv[i][0] - 'A';
            } else if (arg == "--inspection"){
                if (++i >= argc)
                    throw std::invalid_argument("--inspection requires full, partial or restricted");
                const std::string value = argv[i];
                if (value == "full")
                    preview = InspectionPolicy::Full;
                else if (value == "partial")
                    preview = InspectionPolicy::Partial;
                else if (value == "restricted")
                    preview = InspectionPolicy::Restricted;
                else
                    throw std::invalid_argument("Invalid --inspection policy");
            } else if (arg == "--chapter"){
                if (++i >= argc)
                    throw std::invalid_argument("--chapter requires a number");
                const std::string value = argv[i];
                if (value.empty() || value.size() > 2 ||
                    value.find_first_not_of("0123456789") != std::string::npos)
                    throw std::invalid_argument("Invalid chapter");
                chapter = std::stoi(value);
            } else if (arg == "--level"){
                if (++i >= argc)
                    throw std::invalid_argument("--level requires a stage number");
                const std::string value = argv[i];
                if (value.empty() || value.size() > 2 ||
                    value.find_first_not_of("0123456789") != std::string::npos)
                    throw std::invalid_argument("Invalid --level number");
                tutorial = std::stoi(value);
                direct = true;
            } else if (arg == "--help" || arg == "-h"){
                std::cout
                    << "ChronoHeist [assets-directory] [--vsync | --no-vsync] [--dev] [--chapter N (dev only)] [--variant A|B|C|D (dev 9-3)] [--level N] [--inspection full|partial|restricted (dev only)] [--diagnostic | --audit-assets | --account-test]\n";
                return 0;
            } else if (!arg.empty() && arg.front() == '-')
                throw std::invalid_argument("Unknown option: " + arg);
            else if (explicitRoot)
                throw std::invalid_argument("Only one assets directory may be specified");
            else
                explicitRoot = arg;
        }
        if (previewOperation >= 0 &&
            (!developerLab || chapter != 9 || tutorial != 3 || accountTest || diagnostic || auditOnly))
            throw std::invalid_argument("--variant requires --dev --chapter 9 --level 3");
        if (preview && (!developerLab || diagnostic || auditOnly))
            throw std::invalid_argument("--inspection requires --dev gameplay");
        const auto launchCatalog = LevelCatalog::create(developerLab);
        if (chapter && !developerLab)
            throw std::invalid_argument("--chapter requires --dev");
        const int launchChapter = chapter.value_or(developerLab ? 99 : 0);
        if (std::none_of(launchCatalog.levels.begin(), launchCatalog.levels.end(), [&](const LevelData &level){
                return level.chapter == launchChapter && level.id == tutorial &&
                       (developerLab || (!level.placeholder && tutorial == 1));
            }))
            throw std::invalid_argument("--level is not registered in the requested chapter");
        AllegroSystem system;
        std::unique_ptr<ALLEGRO_PATH, decltype(&al_destroy_path)> resourcePath(
            al_get_standard_path(ALLEGRO_RESOURCES_PATH), al_destroy_path);
        const std::filesystem::path resources = std::filesystem::u8path(
            resourcePath ? al_path_cstr(resourcePath.get(), ALLEGRO_NATIVE_PATH_SEP) : "");
        const auto root = resolveRuntimeAssets(explicitRoot, std::filesystem::current_path(), resources);
        const bool persistent = !direct && !diagnostic && !auditOnly;
        SettingsManager startup(profileStorage(root, accountTest), persistent);
        vsync = vsyncOverride.value_or(startup.display().vsync);
        AllegroPlatform platform(system, 960, 540, vsync);
        if (persistent && startup.display().mode != DisplayMode::Windowed && !platform.setFullscreen(true))
            std::cerr << "WARNING: saved display mode could not be applied\n";
        AllegroAssetManager assets(root);
        if (!auditOnly && !diagnostic){
            assets.prepareMenu();
            return runAllegroGameplay(platform, assets, tutorial, developerLab, direct, vsync, root,
                                      accountTest, preview, launchChapter, previewOperation);
        }
        const int oldFlags = al_get_new_bitmap_flags();
        assets.loadAllBitmaps();
        auto *firstBitmap = assets.bitmap("world_floor_0");
        assets.loadAllBitmaps();
        if (assets.bitmapCount() != bitmapCatalog.size() || firstBitmap != assets.bitmap("world_floor_0") ||
            oldFlags != al_get_new_bitmap_flags())
            throw std::runtime_error("Bitmap cache or creation flags mismatch");
        for (const auto &face : fontCatalog){
            auto *small = assets.font(face.id, 18);
            auto *large = assets.font(face.id, 24);
            if (small == large || small != assets.font(face.id, 18) || al_get_font_line_height(small) <= 0 ||
                al_get_font_line_height(large) <= 0)
                throw std::runtime_error("Font cache mismatch: " + std::string(face.id));
        }
        if (assets.fontCount() != fontCatalog.size() * 2)
            throw std::runtime_error("Unexpected font cache size");
        std::cout << "PASS: " << assets.bitmapCount() << " PNG (including 9 legacy walls); "
                  << fontCatalog.size() << " TTF roles; " << assets.fontCount()
                  << " font sizes cached; bitmap dimensions and cache checks\n";
        if (auditOnly)
            return 0;
        auto *font = assets.font("ui", 24);
        std::uint64_t ticks = 0, interactions = 0, rewinds = 0, inspections = 0, clicks = 0, rejected = 0;
        constexpr Vec2f worldSize{1280.f, 720.f}; // Chapter 0 Level 1 dimensions (diagnostic only)
        Vec2f position = worldSize * 0.5f;
        bool menu = false, moving = false;
        std::string facing = "s";
        unsigned walkTick = 0;
        std::cout << "PASS: Allegro viewport diagnostic initialized; display " << platform.displaySize().x
                  << 'x' << platform.displaySize().y << "; VSync requested=" << vsync
                  << "; reported=" << platform.reportedVsync() << '\n';
        platform.run(
            [&](const PlatformFrame &frame, float dt){
                ++ticks;
                const auto &m = frame.movement;
                Vec2f direction{float(m.right) - float(m.left), float(m.down) - float(m.up)};
                const float length = std::sqrt(direction.x * direction.x + direction.y * direction.y);
                moving = length > 0.f;
                if (moving){
                    position += direction / length * (250.f * dt);
                    facing = direction.y < 0.f ? "n" : direction.y > 0.f ? "s" : "";
                    if (direction.x < 0.f)
                        facing += "w";
                    else if (direction.x > 0.f)
                        facing += "e";
                    walkTick = (walkTick + 1) % (6 * walkFrameCount);
                } else
                    walkTick = 0;
                position.x = std::clamp(position.x, 16.f, worldSize.x - 16.f);
                position.y = std::clamp(position.y, 16.f, worldSize.y - 16.f);
                if (m.interact)
                    ++interactions;
                if (frame.rewind){
                    ++rewinds;
                    position = worldSize * 0.5f;
                    moving = false;
                    walkTick = 0;
                    facing = "s";
                }
                if (frame.inspect)
                    ++inspections;
                if (frame.toggleView)
                    menu = !menu;
                if (frame.leftClick){
                    const auto layout = ViewportLayout::calculate(platform.displaySize(), worldSize);
                    if ((menu ? layout.menu : layout.canvas).fromPixel(frame.clickPosition))
                        ++clicks;
                    else
                        ++rejected;
                }
            },
            [&](const RuntimeInput &input, bool paused){
                const auto size = platform.displaySize();
                const auto layout = ViewportLayout::calculate(size, worldSize);
                const auto white = al_map_rgb(220, 230, 240), cyan = al_map_rgb(110, 220, 240);
                const auto green = al_map_rgb(69, 225, 155), yellow = al_map_rgb(240, 190, 70);
                al_clear_to_color(al_map_rgb(0, 0, 0));
                if (!layout.canvas.valid())
                    return;
                auto text = [&](float x, float y, ALLEGRO_COLOR color, const std::string &value){
                    al_draw_text(font, color, x, y, 0, value.c_str());
                };
                auto fill = [](const FloatRect &r, ALLEGRO_COLOR c){
                    al_draw_filled_rectangle(r.position.x, r.position.y, r.position.x + r.size.x,
                                             r.position.y + r.size.y, c);
                };
                const std::string status = std::string(paused ? "PAUSED" : "RUNNING") +
                                           (input.focused() ? " | FOCUSED" : " | UNFOCUSED") +
                                           " | Ticks: " + std::to_string(ticks);
                const std::string display = std::to_string(size.x) + " x " + std::to_string(size.y) +
                                            (platform.fullscreen() ? " | FULLSCREEN WINDOW" : " | WINDOWED") +
                                            " | VSync requested: " + (vsync ? "ON" : "OFF") +
                                            " / reported: " + std::to_string(platform.reportedVsync());
                const std::string counts =
                    "E: " + std::to_string(interactions) + "  R: " + std::to_string(rewinds) +
                    "  F: " + std::to_string(inspections) + "  Inside clicks: " + std::to_string(clicks) +
                    "  Outside clicks: " + std::to_string(rejected);
                auto cursor = [&](const Viewport &view){
                    if (auto p = view.fromPixel(input.mousePosition())){
                        al_draw_circle(p->x, p->y, 10.f, input.leftHeld() ? yellow : cyan, 2.f);
                    }
                };
                if (menu){
                    AllegroViewScope view(layout.menu);
                    fill(layout.menu.logical, al_map_rgb(14, 24, 34));
                    text(20, 8, cyan,
                         "ASSET GALLERY - " + std::to_string(bitmapCatalog.size()) +
                             " PNG | SPACE: gameplay | F11: fullscreen");
                    auto *small = assets.font("ui", 18);
                    for (std::size_t i = 0; i < bitmapCatalog.size(); ++i){
                        const auto &spec = bitmapCatalog[i];
                        const float x = 8.f + float(i % 12) * 106.f;
                        const float y = 42.f + float(i / 12) * 85.f;
                        const float factor = std::min(94.f / spec.width, 58.f / spec.height);
                        const float w = spec.width * factor, h = spec.height * factor;
                        // Contrasting background makes transparent edges visible.
                        al_draw_filled_rectangle(x, y, x + 100, y + 62, al_map_rgb(39, 49, 62));
                        al_draw_scaled_bitmap(assets.bitmap(spec.id), 0, 0, float(spec.width),
                                              float(spec.height), x + (100 - w) / 2, y + (62 - h) / 2, w, h, 0);
                        const std::string label =
                            std::to_string(i + 1) + " " +
                            std::filesystem::path(std::string(spec.path)).stem().string().substr(0, 10);
                        al_draw_text(small, spec.legacy ? yellow : white, x, y + 62, 0, label.c_str());
                    }
                    text(20, 650, green, "All PNGs loaded; yellow labels = legacy wall set");
                    text(20, 680, white, display);
                    cursor(layout.menu);
                    return;
                }
                {
                    AllegroViewScope view(layout.hud);
                    fill(layout.hud.logical, al_map_rgb(20, 38, 52));
                    text(16, 4, cyan, "DIAGNOSTIC | HUD VIEW - 1280 x 105  |  " + display);
                    text(16, 36, paused ? yellow : green, status);
                    text(16, 68, white, counts);
                    cursor(layout.hud);
                }
                {
                    AllegroViewScope view(layout.world);
                    fill(layout.world.logical, al_map_rgb(14, 24, 34));
                    for (int x = 0; x <= 1280; x += 40)
                        al_draw_line(float(x), 0, float(x), 720, al_map_rgb(29, 46, 60), 1);
                    for (int y = 0; y <= 720; y += 40)
                        al_draw_line(0, float(y), 1280, float(y), al_map_rgb(29, 46, 60), 1);
                    al_draw_rectangle(1, 1, 1279, 719, cyan, 2);
                    text(24, 12, white, "WORLD VIEW - 1280 x 720 | 40px tiles | WASD move / R reset");
                    for (int i = 0; i < 8; ++i){
                        al_draw_scaled_bitmap(assets.bitmap("world_floor_" + std::to_string(i)), 0, 0, 128, 128,
                                              24.f + i * 80.f, 95, 72, 72, 0);
                        al_draw_scaled_bitmap(assets.bitmap("player_" + std::string(spriteDirections[i])), 0, 0,
                                              64, 64, 24.f + i * 80.f, 180, 64, 64, 0);
                    }
                    for (std::size_t i = 0; i < fontCatalog.size(); ++i){
                        const auto &face = fontCatalog[i];
                        const std::string sample = std::string(face.id) + " | Chrono Heist 012345";
                        al_draw_text(assets.font(face.id, 24), white, 24, 265.f + float(i) * 32.f, 0,
                                     sample.c_str());
                    }
                    auto *sprite = assets.bitmap((moving ? "walk_" : "player_") + facing);
                    const float sourceX = moving ? float(walkTick / 6 * spriteFrameSize) : 0.f;
                    al_draw_scaled_bitmap(sprite, sourceX, 0, 64, 64, position.x - 32, position.y - 32, 64, 64,
                                          0);
                    al_draw_rectangle(position.x - 16, position.y - 16, position.x + 16, position.y + 16,
                                      paused ? yellow : green, 1);
                    // Intentional overdraw at bottom: must never cover the tutorial panel.
                    al_draw_filled_rectangle(1180, 704, 1260, 748, yellow);
                    if (auto p = layout.world.fromPixel(input.mousePosition())){
                        text(24, 48, cyan,
                             "World mouse: " + std::to_string(int(p->x)) + ", " + std::to_string(int(p->y)));
                    }
                    cursor(layout.world);
                }
                {
                    AllegroViewScope view(layout.tutorial);
                    fill(layout.tutorial.logical, al_map_rgb(20, 38, 52));
                    text(16, 642, cyan,
                         "TUTORIAL VIEW - legacy y: 636..720 | SPACE: asset gallery | F11: fullscreen");
                    text(16, 676, white,
                         "P: pause / resume | ESC: exit | Resize freely | Black bars reject clicks");
                    cursor(layout.tutorial);
                }
            });
        std::cout << "PASS: Platform closed normally. Ticks: " << ticks << '\n';
        return 0;
    } catch (const std::exception &e){
        std::cerr << "FAIL: " << e.what() << '\n';
        return 1;
    }
}
