#pragma once
#include <filesystem>
#include <optional>
#include <stdexcept>

namespace chrono {
    inline std::filesystem::path resolveRuntimeAssets(const std::optional<std::filesystem::path> &explicitRoot,
                                                      const std::filesystem::path &cwd,
                                                      const std::filesystem::path &resources){
        namespace fs = std::filesystem;
        const auto valid = [](const fs::path &p){
            std::error_code ec;
            return fs::is_directory(p, ec) && fs::is_regular_file(p / "fonts/ui.ttf", ec);
        };
        if (explicitRoot){
            if (!valid(*explicitRoot))
                throw std::runtime_error("Explicit assets directory is missing or incomplete: " +
                                         explicitRoot->string());
            return fs::absolute(*explicitRoot).lexically_normal();
        }
        // A source checkout with the standard build/bin layout must use its original
        // profile even when the executable is launched from Explorer or another cwd.
        if (!resources.empty()){
            auto bin = fs::absolute(resources).lexically_normal();
            if (bin.filename().empty())
                bin = bin.parent_path();
            const auto build = bin.parent_path(), checkout = build.parent_path();
            std::error_code ec;
            if (bin.filename() == "bin" && fs::is_regular_file(build / "CMakeCache.txt", ec) &&
                fs::is_regular_file(checkout / "CMakeLists.txt", ec) && valid(checkout / "assets"))
                return checkout / "assets";
            if (valid(bin / "assets"))
                return bin / "assets";
        }
        if (valid(cwd / "assets"))
            return fs::absolute(cwd / "assets").lexically_normal();
        throw std::runtime_error(
            "Assets not found. Run from the checkout or pass the assets directory explicitly.");
    }
} // namespace chrono
