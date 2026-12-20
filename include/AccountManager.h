#pragma once
#include <filesystem>
#include <string>

// Local authentication only: not a security boundary against the OS user.
class AccountManager {
    public:
        explicit AccountManager(std::filesystem::path legacyProgress);
        bool registerAccount(const std::string &name, const std::string &password, std::string &error);
        bool login(const std::string &name, const std::string &password, std::string &error);
        bool changePassword(const std::string &oldPassword, const std::string &newPassword, std::string &error);
        bool deleteAccount(const std::string &password, std::string &error);
        void logout();
        void guest();

        bool isGuest() const{
            return guest_;
        }

        const std::string &name() const{
            return name_;
        }

        std::filesystem::path progressPath() const;
        std::string rememberedName() const;
        void rememberName(bool remember) const;

    private:
        std::filesystem::path legacy_, root_;
        std::string name_;
        bool guest_ = false;
};
