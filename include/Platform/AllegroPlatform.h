#pragma once

#include "Platform/RuntimeInput.h"

#include <allegro5/allegro.h>
#include <memory>
#include <functional>

namespace chrono {
    // Owns the process-wide Allegro installation. Only one instance is supported.
    class AllegroSystem {
        public:
            AllegroSystem();
            ~AllegroSystem();
            AllegroSystem(const AllegroSystem &) = delete;
            AllegroSystem &operator=(const AllegroSystem &) = delete;

        private:
            void shutdown() noexcept;
            bool core_ = false, keyboard_ = false, mouse_ = false;
            bool image_ = false, font_ = false, ttf_ = false, primitives_ = false;
    };

    struct PlatformFrame {
            InputFrame movement;
            bool rewind = false;
            bool inspect = false;
            bool leftClick = false;
            Vec2i mouse{};
            Vec2i clickPosition{};
            bool toggleView = false;
            bool pause = false, menuUp = false, menuDown = false, confirm = false, tab = false;
            bool menuLeft = false, menuRight = false;
            bool leftHeld = false, leftReleased = false;
            Vec2i releasePosition{};
            std::size_t pointerEpoch = 0;
            bool arrowUp = false, arrowDown = false;
            std::vector<int> textEdits{};
            int wheelPage = 0;
    };

    // Fixed-step updates drive the simulation; managed menus remain responsive when paused.
    // The caller must keep the AllegroSystem alive until the platform and assets are destroyed.
    class AllegroPlatform {
        public:
            using Update = std::function<void(const PlatformFrame &, float)>;
            using Draw = std::function<void(const RuntimeInput &, bool)>;
            AllegroPlatform(AllegroSystem &system, int width, int height, bool vsync = false);
            ~AllegroPlatform() = default;
            AllegroPlatform(const AllegroPlatform &) = delete;
            AllegroPlatform &operator=(const AllegroPlatform &) = delete;
            void run(const Update &update, const Draw &draw, const std::function<bool()> &consumeEscape = {},
                     bool managedMenus = false);

            bool focused() const{
                return input_.focused();
            }

            bool paused() const{
                return paused_;
            }

            void setPaused(bool value){
                if (paused_ != value){
                    paused_ = value;
                    resetClock_ = true;
                }
            }

            void requestClose(){
                running_ = false;
            }

            // Called by update after a level/loop reset to drop remaining catch-up ticks.
            void discardCatchup(){
                resetClock_ = true;
            }

            bool narrativeControlsHeld() const{
                ALLEGRO_KEYBOARD_STATE keys{};
                al_get_keyboard_state(&keys);
                ALLEGRO_MOUSE_STATE mouse{};
                al_get_mouse_state(&mouse);
                return al_key_down(&keys, ALLEGRO_KEY_SPACE) || al_key_down(&keys, ALLEGRO_KEY_ENTER) ||
                       al_key_down(&keys, ALLEGRO_KEY_PAD_ENTER) || al_key_down(&keys, ALLEGRO_KEY_ESCAPE) ||
                       al_mouse_button_down(&mouse, 1);
            }

            void clearNarrativeInput(){
                input_.clear();
                resetClock_ = true;
            }

            void setTextEntry(bool enabled){
                if (textEntry_ != enabled){
                    input_.discardTextEdits();
                    textEntry_ = enabled;
                }
            }

            Vec2i displaySize() const;
            bool fullscreen() const;
            bool setFullscreen(bool enabled);
            int reportedVsync() const;

            ALLEGRO_DISPLAY *display() const{
                return display_.get();
            }

        private:
            void refreshMouse();
            void handleEvent(const ALLEGRO_EVENT &event, const std::function<bool()> &consumeEscape);
            // Reverse destruction: queue first, timer, display. The caller owns the system.
            std::unique_ptr<ALLEGRO_DISPLAY, decltype(&al_destroy_display)> display_{nullptr,
                                                                                     al_destroy_display};
            std::unique_ptr<ALLEGRO_TIMER, decltype(&al_destroy_timer)> timer_{nullptr, al_destroy_timer};
            std::unique_ptr<ALLEGRO_EVENT_QUEUE, decltype(&al_destroy_event_queue)> queue_{
                nullptr, al_destroy_event_queue};
            RuntimeInput input_;
            bool displayLost_ = false, drawingHalted_ = false;
            bool running_ = true, paused_ = false, resetClock_ = false, managedMenus_ = false,
                 textEntry_ = false;
    };

} // namespace chrono
