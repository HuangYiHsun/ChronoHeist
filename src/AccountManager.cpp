#include "AccountManager.h"

#include <array>
#include <fstream>
#include <system_error>
#include <utility>
#include <algorithm>
#include "Security/PasswordHasher.h"
namespace fs = std::filesystem;

namespace {
    constexpr unsigned iterations = 600000;
    using Salt = std::array<unsigned char, 16>;
    using Hash = std::array<unsigned char, 32>;

    struct Credential {
            Salt salt{};
            Hash hash{};
    };

    std::string canonical(std::string s){
        if (s.size() < 3 || s.size() > 24)
            return {};
        for (char &c : s){
            if (c >= 'A' && c <= 'Z')
                c = static_cast<char>(c - 'A' + 'a');
            if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
                return {};
        }
        return s;
    }

    bool validPassword(const std::string &p){
        return p.size() >= 8 && p.size() <= 64 &&
               std::all_of(p.begin(), p.end(), [](unsigned char c){ return c >= 32 && c <= 126; });
    }

    bool randomSalt(Salt &s){
        return chrono::security::randomSalt(s);
    }

    bool derive(const std::string &p, const Salt &salt, Hash &out){
        try{
            out = chrono::security::pbkdf2Sha256(p, {reinterpret_cast<const char *>(salt.data()), salt.size()},
                                                 iterations);
            return true;
        } catch (...){
            return false;
        }
    }

    template<class T> std::string hex(const T &bytes){
        std::string s;
        const char *digits = "0123456789abcdef";
        for (auto c : bytes){
            s += digits[c >> 4];
            s += digits[c & 15];
        }
        return s;
    }

    template<class T> bool unhex(const std::string &s, T &bytes){
        if (s.size() != 2 * bytes.size())
            return false;
        auto digit = [](char c) -> int {
            if (c >= '0' && c <= '9')
                return c - '0';
            if (c >= 'a' && c <= 'f')
                return c - 'a' + 10;
            return -1;
        };
        for (std::size_t i = 0; i < bytes.size(); ++i){
            int a = digit(s[2 * i]), b = digit(s[2 * i + 1]);
            if (a < 0 || b < 0)
                return false;
            bytes[i] = static_cast<unsigned char>(a * 16 + b);
        }
        return true;
    }

    fs::path folder(const fs::path &root, const std::string &name){
        return root / ("agent_" + name);
    }

    bool read(const fs::path &path, Credential &c){
        // Recover the previous credential only if an interrupted rename left no primary.
        std::error_code ec;
        auto source = path;
        if (!fs::exists(path, ec) && !ec)
            source += ".bak";
        std::ifstream in(source);
        std::string tag, s, h, extra;
        unsigned n = 0;
        return bool(in >> tag >> n >> s >> h) && tag == "PBKDF2-SHA256-V1" && n == iterations &&
               unhex(s, c.salt) && unhex(h, c.hash) && !(in >> extra) && in.eof();
    }

    bool verify(const fs::path &file, const std::string &password){
        Credential c;
        Hash h{};
        if (!validPassword(password) || !read(file, c) || !derive(password, c.salt, h))
            return false;
        unsigned diff = 0;
        for (std::size_t i = 0; i < h.size(); ++i)
            diff |= h[i] ^ c.hash[i];
        return diff == 0;
    }

    bool write(const fs::path &file, const Credential &c){
        auto tmp = file;
        tmp += ".tmp";
        std::ofstream out(tmp, std::ios::trunc);
        out << "PBKDF2-SHA256-V1 " << iterations << ' ' << hex(c.salt) << ' ' << hex(c.hash) << '\n';
        out.close();
        if (!out)
            return false;
        auto bak = file;
        bak += ".bak";
        std::error_code ec;
        if (fs::exists(file, ec)){
            if (ec)
                return false;
            fs::rename(file, bak, ec);
            if (ec)
                return false;
        } else if (ec)
            return false;
        fs::rename(tmp, file, ec);
        if (ec){
            std::error_code restore;
            if (!fs::exists(file, restore) && !restore)
                fs::rename(bak, file, restore);
            return false;
        }
        fs::remove(bak, ec);
        return true;
    }
}

AccountManager::AccountManager(fs::path legacyProgress)
    : legacy_(std::move(legacyProgress)), root_(legacy_.parent_path() / "profiles"){}

bool AccountManager::registerAccount(const std::string &name, const std::string &password, std::string &error){
    const auto id = canonical(name);
    if (id.empty()){
        error = "Use 3-24 letters, digits, _ or -.";
        return false;
    }
    if (!validPassword(password)){
        error = "Use 8-64 printable ASCII characters.";
        return false;
    }
    std::error_code ec;
    fs::create_directories(root_, ec);
    if (ec){
        error = "Cannot create account storage.";
        return false;
    }
    const auto dir = folder(root_, id);
    if (!fs::create_directory(dir, ec)){
        error = ec ? "Cannot create account." : "Agent ID already exists.";
        return false;
    }
    Credential c;
    if (!randomSalt(c.salt) || !derive(password, c.salt, c.hash)){
        fs::remove_all(dir, ec);
        error = "Authentication service unavailable.";
        return false;
    }
    if (!write(dir / "credential.dat", c)){
        fs::remove_all(dir, ec);
        error = "Cannot save account.";
        return false;
    }
    error.clear();
    return true;
}

bool AccountManager::login(const std::string &name, const std::string &password, std::string &error){
    const auto id = canonical(name);
    if (id.empty() || !verify(folder(root_, id) / "credential.dat", password)){
        error = "Invalid agent ID or access code.";
        return false;
    }
    name_ = id;
    guest_ = false;
    error.clear();
    return true;
}

bool AccountManager::changePassword(const std::string &oldPassword, const std::string &newPassword,
                                    std::string &error){
    if (name_.empty() || !verify(folder(root_, name_) / "credential.dat", oldPassword)){
        error = "Incorrect current access code.";
        return false;
    }
    if (!validPassword(newPassword)){
        error = "Use 8-64 printable ASCII characters.";
        return false;
    }
    Credential c;
    if (!randomSalt(c.salt) || !derive(newPassword, c.salt, c.hash) ||
        !write(folder(root_, name_) / "credential.dat", c)){
        error = "Cannot update access code.";
        return false;
    }
    error.clear();
    return true;
}

bool AccountManager::deleteAccount(const std::string &password, std::string &error){
    if (name_.empty() || !verify(folder(root_, name_) / "credential.dat", password)){
        error = "Incorrect access code.";
        return false;
    }
    Salt nonce;
    if (!randomSalt(nonce)){
        error = "Cannot remove account.";
        return false;
    }
    std::error_code ec;
    const auto retired = root_ / ("deleted_" + hex(nonce));
    fs::rename(folder(root_, name_), retired, ec);
    if (ec){
        error = "Cannot remove account.";
        return false;
    }
    fs::remove_all(retired, ec);
    rememberName(false);
    logout();
    error.clear();
    return true;
}

void AccountManager::logout(){
    name_.clear();
    guest_ = false;
}

void AccountManager::guest(){
    logout();
    guest_ = true;
}

fs::path AccountManager::progressPath() const{
    return name_.empty() ? legacy_ : folder(root_, name_) / "progress.dat";
}

std::string AccountManager::rememberedName() const{
    std::ifstream in(root_ / "remember.dat");
    std::string s;
    in >> s;
    return canonical(s);
}

void AccountManager::rememberName(bool remember) const{
    std::error_code ec;
    if (!remember){
        fs::remove(root_ / "remember.dat", ec);
        return;
    }
    if (name_.empty())
        return;
    std::ofstream out(root_ / "remember.dat", std::ios::trunc);
    out << name_ << '\n';
}
