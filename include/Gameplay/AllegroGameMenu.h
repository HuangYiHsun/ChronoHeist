#pragma once
#include "Gameplay/MenuFlow.h"
#include "Gameplay/AllegroTypographyRenderer.h"
#include "Gameplay/GameplaySession.h"
#include "Platform/AllegroPlatform.h"
#include "Platform/AllegroAssetManager.h"

#include <vector>

namespace chrono {
    class AllegroGameMenu {
        public:
            AllegroGameMenu(AllegroAssetManager &assets, bool vsync)
                : assets_(assets), vsync_(vsync), typography_(assets), victoryTypography_(assets){}
            enum class Action {
                None,
                Start,
                Resume,
                Chapters,
                TrainingCenter,
                Archive,
                ArchiveSection,
                ArchivePage,
                DocumentPage,
                ArchiveRecord,
                ReviewIntel,
                TimelineOpen,
                TimelineRequest,
                TimelineBranch,
                TimelineConfirm,
                TimelineName,
                RequiredTraining,
                TrainingPage,
                Chapter,
                Level,
                LaunchLevel,
                Training,
                Controls,
                About,
                Settings,
                NewGame,
                Reset,
                Exit,
                Quit,
                Back,
                Restart,
                Main,
                Next,
                Debrief,
                Tab,
                Adjust,
                Defaults,
                Field,
                Login,
                Register,
                CreateAccount,
                Guest,
                Remember,
                Profile,
                Logout,
                AuthBack,
                ChangePassword,
                DeleteAccount,
                ApplyPassword,
                ConfirmDelete
            };

            struct Button {
                    FloatRect rect;
                    std::string label;
                    std::string detail;
                    Action action;
                    int value = 0;
                    bool enabled = true;
            };

            std::vector<Button> buttons(const MenuFlow &flow, const GameplaySession &session,
                                        const AllegroPlatform &platform) const;

            void setAudioReady(bool ready){
                audioReady_ = ready;
            }

            void setDebriefState(bool available, bool pending){
                debriefAvailable_ = available;
                debriefPending_ = pending;
            }

            void prepareVictory(const MenuFlow &, const GameplaySession &, const AllegroPlatform &);
            void warmVictoryFrame(const MenuFlow &, const GameplaySession &, const AllegroPlatform &,
                                  const RuntimeInput &);
            void drawVictoryTransition(const GameplaySession &, const AllegroPlatform &, float progress,
                                       bool reduced);

            std::size_t victoryCacheMisses() const{
                return victoryTypography_.cacheMisses();
            }

            void draw(const MenuFlow &flow, const GameplaySession &session, const AllegroPlatform &platform,
                      const RuntimeInput &input, bool overlay);

        private:
            AllegroAssetManager &assets_;
            bool vsync_;
            bool audioReady_ = false;
            bool debriefAvailable_ = false, debriefPending_ = false;
            AllegroTypographyRenderer typography_, victoryTypography_;
            // Keep the current result working set together even after visiting menus.
            std::string preparedLevel_;
            float preparedScale_ = 0.f;
            bool preparedPersistent_ = false;
            MenuPage previous_ = MenuPage::Playing;
            double entered_ = 0;
    };
} // namespace chrono
