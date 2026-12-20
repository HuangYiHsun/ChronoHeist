#pragma once

struct InputFrame {
        bool up = false;
        bool down = false;
        bool left = false;
        bool right = false;

        // True for exactly one simulation tick
        // when the interaction key is pressed.
        bool interact = false;
};
