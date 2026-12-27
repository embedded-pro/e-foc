#pragma once

#include "can-lite/categories/firmware_upgrade/FirmwareStaging.hpp"
#include <optional>

namespace application
{
    class BoardStaging
    {
    public:
        std::optional<services::FirmwareStaging> Staging()
        {
            return std::nullopt;
        }
    };
}
