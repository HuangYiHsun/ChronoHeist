#pragma once
#include <cstddef>

namespace MenuNavigation {
    constexpr std::size_t step(std::size_t current, std::size_t count, bool forward){
        if (count == 0)
            return 0;
        current %= count;
        return forward ? (current + 1) % count : (current == 0 ? count - 1 : current - 1);
    }
}
