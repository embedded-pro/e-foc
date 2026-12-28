#pragma once

#include "core/platform_abstraction/interfaces/Drivers.hpp"
#include <gmock/gmock.h>

namespace drivers
{
    class InterlockInputsMock
        : public InterlockInputs
    {
    public:
        MOCK_METHOD(void, Use, (InterlockUse use), (override));
        MOCK_METHOD(InterlockInputState, EnableInput, (), (const, override));
        MOCK_METHOD(InterlockInputState, ExternalFaultInput, (), (const, override));
        MOCK_METHOD(void, OnEnableLost, (const infra::Function<void()>& onLost), (override));
    };
}
