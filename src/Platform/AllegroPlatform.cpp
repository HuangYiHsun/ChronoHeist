#include "Platform/AllegroPlatform.h"
#include "Platform/FixedStepClock.h"
#include "Gameplay/AccountForm.h"

#include <allegro5/allegro_font.h>
#include <allegro5/allegro_image.h>
#include <allegro5/allegro_ttf.h>
#include <allegro5/allegro_primitives.h>
#include <optional>
#include <iostream>
#include <stdexcept>

namespace chrono {
    namespace {
        void require(bool result, const char *message){
            if (!result)
                throw std::runtime_error(message);
        }

        std::optional<Key> mapKey(int key){
            switch (key){
                case ALLEGRO_KEY_W:
                    return Key::W;
                case ALLEGRO_KEY_A:
                    return Key::A;
                case ALLEGRO_KEY_S:
                    return Key::S;
                case ALLEGRO_KEY_D:
                    return Key::D;
                case ALLEGRO_KEY_E:
                    return Key::E;
                case ALLEGRO_KEY_R:
                    return Key::R;
                case ALLEGRO_KEY_F:
                    return Key::F;
                case ALLEGRO_KEY_P:
                    return Key::P;
                case ALLEGRO_KEY_ESCAPE:
                    return Key::Escape;
                case ALLEGRO_KEY_SPACE:
                    return Key::Space;
                case ALLEGRO_KEY_F11:
                    return Key::F11;
                case ALLEGRO_KEY_UP:
                    return Key::Up;
                case ALLEGRO_KEY_DOWN:
                    return Key::Down;
                case ALLEGRO_KEY_ENTER:
                case ALLEGRO_KEY_PAD_ENTER:
                    return Key::Enter;
                case ALLEGRO_KEY_TAB:
                    return Key::Tab;
                case ALLEGRO_KEY_LEFT:
                    return Key::Left;
                case ALLEGRO_KEY_RIGHT:
                    return Key::Right;
                default:
                    return std::nullopt;
            }
        }
    }

    AllegroSystem::AllegroSystem(){
        try{
            require(core_ = al_init(), "Allegro core initialization failed");
            require(keyboard_ = al_install_keyboard(), "Keyboard installation failed");
            require(mouse_ = al_install_mouse(), "Mouse installation failed");
            require(image_ = al_init_image_addon(), "Image addon initialization failed");
            require(font_ = al_init_font_addon(), "Font addon initialization failed");
            require(ttf_ = al_init_ttf_addon(), "TTF addon initialization failed");
            require(primitives_ = al_init_primitives_addon(), "Primitives addon initialization failed");
        } catch (...){
            shutdown();
            throw;
        }
    }

    AllegroSystem::~AllegroSystem(){
        shutdown();
    }

    void AllegroSystem::shutdown() noexcept{
        if (primitives_)
            al_shutdown_primitives_addon();
        if (ttf_)
            al_shutdown_ttf_addon();
        if (font_)
            al_shutdown_font_addon();
        if (image_)
            al_shutdown_image_addon();
        if (mouse_)
            al_uninstall_mouse();
        if (keyboard_)
            al_uninstall_keyboard();
        if (core_)
            al_uninstall_system();
    }

    AllegroPlatform::AllegroPlatform(AllegroSystem &, int width, int height, bool vsync){
        al_set_new_display_flags(ALLEGRO_WINDOWED | ALLEGRO_RESIZABLE);
        al_set_new_display_option(ALLEGRO_VSYNC, vsync ? 1 : 2, ALLEGRO_SUGGEST);
        display_.reset(al_create_display(width, height));
        require(bool(display_), "Display creation failed");
        al_set_window_title(display_.get(), "Chrono Heist");
        timer_.reset(al_create_timer(FixedStepClock::stepSeconds));
        require(bool(timer_), "Timer creation failed");
        queue_.reset(al_create_event_queue());
        require(bool(queue_), "Event queue creation failed");
        al_register_event_source(queue_.get(), al_get_display_event_source(display_.get()));
        al_register_event_source(queue_.get(), al_get_keyboard_event_source());
        al_register_event_source(queue_.get(), al_get_mouse_event_source());
        al_register_event_source(queue_.get(), al_get_timer_event_source(timer_.get()));
        refreshMouse();
    }

    Vec2i AllegroPlatform::displaySize() const{
        return {al_get_display_width(display_.get()), al_get_display_height(display_.get())};
    }

    bool AllegroPlatform::fullscreen() const{
        return (al_get_display_flags(display_.get()) & ALLEGRO_FULLSCREEN_WINDOW) != 0;
    }

    int AllegroPlatform::reportedVsync() const{
        return al_get_display_option(display_.get(), ALLEGRO_VSYNC);
    }

    void AllegroPlatform::refreshMouse(){
        ALLEGRO_MOUSE_STATE state{};
        al_get_mouse_state(&state);
        input_.setMousePosition({state.x, state.y});
    }

    bool AllegroPlatform::setFullscreen(bool enabled){
        if (fullscreen() == enabled)
            return true;
        const bool supported = al_set_display_flag(display_.get(), ALLEGRO_FULLSCREEN_WINDOW, enabled);
        resetClock_ = true;
        input_.cancelPointer();
        refreshMouse();
        return supported && fullscreen() == enabled;
    }

    void AllegroPlatform::handleEvent(const ALLEGRO_EVENT &event, const std::function<bool()> &consumeEscape){
        switch (event.type){
            case ALLEGRO_EVENT_DISPLAY_CLOSE:
                running_ = false;
                break;
            case ALLEGRO_EVENT_DISPLAY_LOST:
                displayLost_ = true;
                input_.clear();
                resetClock_ = true;
                break;
            case ALLEGRO_EVENT_DISPLAY_FOUND:
                displayLost_ = false;
                resetClock_ = true;
                break;
            case ALLEGRO_EVENT_DISPLAY_HALT_DRAWING:
                drawingHalted_ = true;
                input_.clear();
                resetClock_ = true;
                al_acknowledge_drawing_halt(display_.get());
                break;
            case ALLEGRO_EVENT_DISPLAY_RESUME_DRAWING:
                al_acknowledge_drawing_resume(display_.get());
                drawingHalted_ = false;
                resetClock_ = true;
                break;
            case ALLEGRO_EVENT_DISPLAY_RESIZE:
                if (!al_acknowledge_resize(display_.get()))
                    std::cerr << "WARNING: display resize acknowledgement failed\n";
                input_.cancelPointer(); // A click/drag from the old geometry is stale.
                refreshMouse();
                resetClock_ = true;
                break;
            case ALLEGRO_EVENT_DISPLAY_SWITCH_OUT:
                input_.setFocused(false);
                paused_ = true;
                resetClock_ = true;
                break;
            case ALLEGRO_EVENT_DISPLAY_SWITCH_IN:
                input_.setFocused(true);
                refreshMouse();
                resetClock_ = true;
                break;
            case ALLEGRO_EVENT_KEY_DOWN:
            case ALLEGRO_EVENT_KEY_UP:
                if (auto key = mapKey(event.keyboard.keycode)){
                    if (*key == Key::Enter)
                        input_.setEnter(event.keyboard.keycode == ALLEGRO_KEY_PAD_ENTER,
                                        event.type == ALLEGRO_EVENT_KEY_DOWN);
                    else
                        input_.setKey(*key, event.type == ALLEGRO_EVENT_KEY_DOWN);
                    if (input_.takePress(Key::Escape) && (!consumeEscape || !consumeEscape()))
                        running_ = false;
                    if (input_.takePress(Key::F11) && !setFullscreen(!fullscreen()))
                        std::cerr << "WARNING: fullscreen toggle not supported\n";
                    if (!managedMenus_ && input_.takePress(Key::P)){
                        paused_ = !paused_;
                        // Reset timing and drop pending actions, but keep P held so
                        // repeat KEY_DOWN cannot toggle again before KEY_UP.
                        resetClock_ = true;
                    }
                }
                break;
            case ALLEGRO_EVENT_KEY_CHAR:
                if (textEntry_){
                    switch (event.keyboard.keycode){
                        case ALLEGRO_KEY_BACKSPACE:
                            input_.appendTextEdit(int(TextEdit::Backspace));
                            break;
                        case ALLEGRO_KEY_DELETE:
                            input_.appendTextEdit(int(TextEdit::Delete));
                            break;
                        case ALLEGRO_KEY_LEFT:
                            input_.appendTextEdit(int(TextEdit::Left));
                            break;
                        case ALLEGRO_KEY_RIGHT:
                            input_.appendTextEdit(int(TextEdit::Right));
                            break;
                        case ALLEGRO_KEY_HOME:
                            input_.appendTextEdit(int(TextEdit::Home));
                            break;
                        case ALLEGRO_KEY_END:
                            input_.appendTextEdit(int(TextEdit::End));
                            break;
                        default:
                            if (event.keyboard.unichar >= 32 && event.keyboard.unichar <= 126)
                                input_.appendTextEdit(event.keyboard.unichar);
                            break;
                    }
                }
                break;
            case ALLEGRO_EVENT_MOUSE_AXES:
            case ALLEGRO_EVENT_MOUSE_BUTTON_DOWN:
            case ALLEGRO_EVENT_MOUSE_BUTTON_UP:
                if (event.type == ALLEGRO_EVENT_MOUSE_AXES)
                    input_.wheel(event.mouse.dz);
                input_.setMousePosition({event.mouse.x, event.mouse.y});
                if (event.type != ALLEGRO_EVENT_MOUSE_AXES && event.mouse.button == 1)
                    input_.setLeftButton(event.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN);
                break;
            default:
                break;
        }
    }

    void AllegroPlatform::run(const Update &update, const Draw &draw,
                              const std::function<bool()> &consumeEscape, bool managedMenus){
        managedMenus_ = managedMenus;
        FixedStepClock clock;
        double last = al_get_time();
        al_start_timer(timer_.get());
        try{
            while (running_){
                ALLEGRO_EVENT event{};
                al_wait_for_event(queue_.get(), &event);
                bool redraw = event.type == ALLEGRO_EVENT_TIMER;
                handleEvent(event, consumeEscape);
                // Bound event draining so input floods cannot starve simulation.
                for (int i = 0; running_ && i < 255 && al_get_next_event(queue_.get(), &event); ++i){
                    redraw = redraw || event.type == ALLEGRO_EVENT_TIMER;
                    handleEvent(event, consumeEscape);
                }
                if (!running_)
                    break;
                const double now = al_get_time();
                const double elapsed = now - last;
                last = now;
                // Update callbacks can also prepare textures. Wait for both recovery
                // signals when the driver reports overlapping interruptions.
                if (displayLost_ || drawingHalted_){
                    clock.reset();
                    continue;
                }
                if ((!managedMenus_ && paused_) || resetClock_){
                    clock.reset();
                    input_.takePress(Key::E);
                    input_.takePress(Key::R);
                    input_.takePress(Key::F);
                    input_.takePress(Key::Space);
                    input_.cancelPointer();
                    input_.takePress(Key::P);
                    input_.takePress(Key::Up);
                    input_.takePress(Key::Down);
                    input_.takePress(Key::W);
                    input_.takePress(Key::S);
                    input_.takePress(Key::A);
                    input_.takePress(Key::D);
                    input_.discardTextEdits();
                    input_.takePress(Key::Enter);
                    input_.takePress(Key::Tab);
                    input_.takePress(Key::Left);
                    input_.takePress(Key::Right);
                    resetClock_ = false;
                } else{
                    const int steps = clock.advance(elapsed);
                    for (int i = 0; i < steps; ++i){
                        PlatformFrame frame{input_.takeFrame(),          input_.takePress(Key::R),
                                            input_.takePress(Key::F),    input_.takeLeftPress(),
                                            input_.mousePosition(),      input_.leftPressPosition(),
                                            input_.takePress(Key::Space)};
                        frame.wheelPage = input_.takeWheelPage();
                        frame.leftHeld = input_.leftHeld();
                        frame.leftReleased = input_.takeLeftRelease();
                        frame.releasePosition = input_.leftReleasePosition();
                        frame.pointerEpoch = input_.pointerEpoch();
                        frame.pause = input_.takePress(Key::P);
                        const bool up = input_.takePress(Key::Up), w = input_.takePress(Key::W);
                        const bool down = input_.takePress(Key::Down), s = input_.takePress(Key::S);
                        const bool left = input_.takePress(Key::Left), a = input_.takePress(Key::A);
                        const bool right = input_.takePress(Key::Right), d = input_.takePress(Key::D);
                        frame.arrowUp = up;
                        frame.arrowDown = down;
                        frame.textEdits = input_.takeTextEdits();
                        frame.menuUp = up || w;
                        frame.menuDown = down || s;
                        frame.menuLeft = left || a;
                        frame.menuRight = right || d;
                        frame.confirm = input_.takePress(Key::Enter);
                        frame.tab = input_.takePress(Key::Tab);
                        update(frame, static_cast<float>(FixedStepClock::stepSeconds));
                        if (resetClock_ || !running_){
                            clock.reset();
                            resetClock_ = false;
                            last = al_get_time();
                            break;
                        }
                    }
                }
                if (redraw && !(al_get_display_flags(display_.get()) & ALLEGRO_MINIMIZED)){
                    al_set_target_backbuffer(display_.get());
                    ALLEGRO_TRANSFORM identity;
                    al_identity_transform(&identity);
                    al_use_transform(&identity);
                    al_reset_clipping_rectangle();
                    draw(input_, paused_);
                    al_flip_display();
                }
            }
        } catch (...){
            al_stop_timer(timer_.get());
            throw;
        }
        al_stop_timer(timer_.get());
    }

} // namespace chrono
