#pragma once
#include "Narrative/TerminalProfile.h"

#include <algorithm>
#include <string>
#include <vector>

namespace chrono {
    // Logical 1280 x 720 units. Reserve all rows before the first reveal so the
    // progress bar and cancel control never move while the terminal is active.
    enum class TransferState { Reading, Cancelled, Complete };

    inline TransferState transferState(double elapsed, double duration, bool cancelled){
        if (cancelled)
            return TransferState::Cancelled;
        return elapsed < duration ? TransferState::Reading : TransferState::Complete;
    }

    // Use actual font advances. Keep UTF-8 code points intact when a token is
    // wider than a line. Only the last available line may be ellipsized.
    template<class Measure>
    std::vector<std::string> terminalLines(std::string_view text, float width, int limit, Measure measure){
        std::vector<std::string> lines;
        auto next = [](std::string_view s, std::size_t p){
            ++p;
            while (p < s.size() && (static_cast<unsigned char>(s[p]) & 0xc0) == 0x80)
                ++p;
            return p;
        };
        while (!text.empty() && limit-- > 0){
            if (text.find('\n') == std::string_view::npos && measure(std::string(text)) <= width){
                lines.emplace_back(text);
                break;
            }
            std::size_t end = 0, word = 0;
            while (end < text.size() && text[end] != '\n'){
                auto n = next(text, end);
                if (measure(std::string(text.substr(0, n))) > width)
                    break;
                if (text[end] == ' ')
                    word = end;
                end = n;
            }
            if (end < text.size() && !limit){
                const std::string dots = "...";
                if (measure(dots) > width)
                    break;
                std::string last;
                for (std::size_t p = 0; p < end;){
                    auto n = next(text, p);
                    auto candidate = std::string(text.substr(0, n));
                    if (measure(candidate + dots) > width)
                        break;
                    last = std::move(candidate);
                    p = n;
                }
                lines.push_back(last + dots);
                break;
            }
            if (end < text.size() && text[end] != '\n' && text[end] != ' ' && word)
                end = word;
            lines.emplace_back(text.substr(0, end));
            text.remove_prefix(end);
            while (!text.empty() && text.front() == ' ')
                text.remove_prefix(1);
            if (!text.empty() && text.front() == '\n')
                text.remove_prefix(1);
        }
        return lines;
    }

    struct TerminalBand {
            float top, bottom;
    };

    struct TerminalLayout {
            float top, header, title, panel, panelHeight, stride, progress, footer, bottom;
            int rows;
            float lineHeight;
            static constexpr float left = 348, width = 584, gutter = 16, column = (width - gutter) / 2;
            static constexpr float portrait = 126, details = 160;
            static constexpr float advance = column + gutter;
            static constexpr float gap = 8;

            TerminalBand scan() const{
                return {row(0) + lineHeight + gap, row(2) - gap};
            }

            TerminalBand chart() const{
                return {row(0), row(4) - gap};
            }

            TerminalBand withheld() const{
                return {row(2) - gap, row(2) + lineHeight + gap};
            }

            float row(int i) const{
                return panel + 16 + i * stride;
            }
    };

    inline TerminalLayout terminalLayout(TerminalKind kind, float header, float title, float line){
        const int rows = kind == TerminalKind::Control || kind == TerminalKind::Private ? 3 : 5;
        const float stride = line + (rows == 3 ? 18 : 9);
        const float content = 32 + line + (rows - 1) * stride;
        const float height = 26 + header + 10 + title + 22 + content + 22 + 8 + 20 + line + 26;
        const float top = (720 - height) * .5f;
        const float heading = top + 26;
        const float name = heading + header + 10;
        const float panel = name + title + 22;
        const float progress = panel + content + 22;
        return {top, heading, name, panel, content, stride, progress, progress + 28, top + height, rows, line};
    }
} // namespace chrono
