#pragma once

#include "Mechanism.h"
#include "MechanismData.h"

#include <vector>

class Door final : public Mechanism {
    public:
        Door(const DoorData &data, std::vector<chrono::FloatRect> bounds);

        void reset() override;

        void setActive(bool active) override;

        bool isActive() const override;

        bool isOpen() const;

        bool isBlocked(const chrono::FloatRect &bounds) const override;

        const LogicCondition &getCondition() const;

        const std::vector<chrono::FloatRect> &getBounds() const;

        DoorStyle getStyle() const;

    private:
        std::vector<chrono::FloatRect> bounds_;

        LogicCondition condition_;

        DoorStyle style_;

        bool open_ = false;
};
