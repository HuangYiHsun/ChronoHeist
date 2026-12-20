#pragma once
#include <algorithm>
#include <array>
#include <string>
#include <vector>
#include <utility>

namespace chrono {
    // ASCII account format matches AccountManager's original credential rules.
    enum class TextEdit { Backspace = -1, Delete = -2, Left = -3, Right = -4, Home = -5, End = -6 };

    class AccountForm {
        public:
            std::array<std::string, 3> values{};
            std::array<std::size_t, 3> cursors{};
            bool remember = false, passwordOnly = false;
            std::string message;
            bool error = false;

            void clear(){
                for (auto &value : values){
                    std::fill(value.begin(), value.end(), '\0');
                    value.clear();
                }
                cursors.fill(0);
                remember = false;
                passwordOnly = false;
                message.clear();
                error = false;
            }

            void setName(std::string name){
                values[0] = std::move(name);
                cursors[0] = values[0].size();
            }

            void edit(std::size_t field, const std::vector<int> &events){
                if (field >= values.size())
                    return;
                auto &value = values[field];
                auto &cursor = cursors[field];
                cursor = std::min(cursor, value.size());
                for (int c : events){
                    switch (static_cast<TextEdit>(c)){
                        case TextEdit::Backspace:
                            if (cursor > 0){
                                value.erase(--cursor, 1);
                            }
                            break;
                        case TextEdit::Delete:
                            if (cursor < value.size())
                                value.erase(cursor, 1);
                            break;
                        case TextEdit::Left:
                            if (cursor > 0)
                                --cursor;
                            break;
                        case TextEdit::Right:
                            if (cursor < value.size())
                                ++cursor;
                            break;
                        case TextEdit::Home:
                            cursor = 0;
                            break;
                        case TextEdit::End:
                            cursor = value.size();
                            break;
                        default:
                            if (c < 32 || c > 126 || value.size() >= (field == 0 && !passwordOnly ? 24u : 64u))
                                break;
                            if (field == 0 && !passwordOnly &&
                                !((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
                                  c == '_' || c == '-'))
                                break;
                            value.insert(cursor++, 1, static_cast<char>(c));
                            break;
                    }
                }
            }

            std::string visible(std::size_t field, bool cursor) const{
                if (field >= values.size())
                    return {};
                std::string result =
                    field == 0 && !passwordOnly ? values[field] : std::string(values[field].size(), '*');
                if (cursor)
                    result.insert(std::min(cursors[field], result.size()), 1, '|');
                return result;
            }
    };
}
