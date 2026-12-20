#pragma once

#include "Core/Types.h"
#include "InputFrame.h"

#include <array>
#include <cstddef>
#include <vector>
#include <utility>

namespace chrono {
    enum class Key { W, A, S, D, E, R, F, P, Escape, Space, F11, Up, Down, Enter, Tab, Left, Right, Count };

    // Held movement and latched edges are distinct. A press/release between ticks
    // still produces exactly one interaction pulse. OS key repeats do not retrigger.
    class RuntimeInput {
        public:
            void setKey(Key key, bool down){
                if (!focused_)
                    return;
                const auto i = static_cast<std::size_t>(key);
                if (down && !held_[i])
                    pressed_[i] = true;
                held_[i] = down;
            }

            void setEnter(bool numeric, bool down){
                if (!focused_)
                    return;
                enterHeld_[numeric ? 1 : 0] = down;
                setKey(Key::Enter, enterHeld_[0] || enterHeld_[1]);
            }

            bool held(Key key) const{
                return held_[static_cast<std::size_t>(key)];
            }

            bool takePress(Key key){
                const auto i = static_cast<std::size_t>(key);
                const bool result = pressed_[i];
                pressed_[i] = false;
                return result;
            }

            InputFrame takeFrame(){
                return {held(Key::W), held(Key::S), held(Key::A), held(Key::D), takePress(Key::E)};
            }

            // Ordered edit events; capped to avoid unbounded buffering on an event flood.
            void appendTextEdit(int code){
                if (focused_ && edits_.size() < 256)
                    edits_.push_back(code);
            }

            std::vector<int> takeTextEdits(){
                std::vector<int> result;
                result.swap(edits_);
                return result;
            }

            void discardTextEdits(){
                edits_.clear();
            }

            void wheel(int delta){
                if (focused_ && delta)
                    wheel_ = delta > 0 ? -1 : 1;
            }

            int takeWheelPage(){
                const int page = wheel_;
                wheel_ = 0;
                return page;
            }

            void setMousePosition(Vec2i position){
                mousePosition_ = position;
            }

            Vec2i mousePosition() const{
                return mousePosition_;
            }

            void setLeftButton(bool down){
                if (!focused_)
                    return;
                if (down && !leftHeld_){
                    leftPressed_ = true;
                    leftReleased_ = false; // A newer gesture supersedes an older release.
                    leftPressPosition_ = mousePosition_;
                }
                if (!down && leftHeld_){
                    leftReleased_ = true;
                    leftReleasePosition_ = mousePosition_;
                }
                leftHeld_ = down;
            }

            Vec2i leftPressPosition() const{
                return leftPressPosition_;
            }

            Vec2i leftReleasePosition() const{
                return leftReleasePosition_;
            }

            bool takeLeftRelease(){
                const bool result = leftReleased_;
                leftReleased_ = false;
                return result;
            }

            std::size_t pointerEpoch() const{
                return pointerEpoch_;
            }

            void cancelPointer(){
                wheel_ = 0;
                leftHeld_ = leftPressed_ = leftReleased_ = false;
                ++pointerEpoch_;
            }

            bool leftHeld() const{
                return leftHeld_;
            }

            bool takeLeftPress(){
                const bool result = leftPressed_;
                leftPressed_ = false;
                return result;
            }

            void clear(){
                held_.fill(false);
                enterHeld_.fill(false);
                pressed_.fill(false);
                cancelPointer();
                discardTextEdits();
            }

            void setFocused(bool focused){
                if (focused != focused_)
                    clear();
                focused_ = focused;
            }

            bool focused() const{
                return focused_;
            }

        private:
            static constexpr auto keyCount = static_cast<std::size_t>(Key::Count);
            std::vector<int> edits_;
            std::array<bool, 2> enterHeld_{};
            std::array<bool, keyCount> held_{};
            std::array<bool, keyCount> pressed_{};
            Vec2i mousePosition_{}, leftPressPosition_{}, leftReleasePosition_{};
            std::size_t pointerEpoch_ = 0;
            bool leftReleased_ = false;
            int wheel_ = 0;
            bool leftHeld_ = false;
            bool leftPressed_ = false;
            bool focused_ = true;
    };

} // namespace chrono
