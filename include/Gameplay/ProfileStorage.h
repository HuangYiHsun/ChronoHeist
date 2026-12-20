#pragma once
#include <filesystem>

namespace chrono {
    // Assets are located beside the checkout/package save directory. Test storage
    // is isolated, and direct level / developer diagnostics do not persist anything.
    inline std::filesystem::path profileStorage(const std::filesystem::path &assets, bool test){
        auto assetDir = std::filesystem::absolute(assets).lexically_normal();
        if (assetDir.filename().empty())
            assetDir = assetDir.parent_path();
        auto root = assetDir.parent_path() / "save";
        if (test)
            root /= "am7-account-test";
        return root / "progress.dat";
    }
}
