add_library(e_foc.supervision STATIC)

target_include_directories(e_foc.supervision PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_LIST_DIR}/../../>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
)

target_link_libraries(e_foc.supervision PUBLIC
    e_foc.foc.interfaces
    e_foc.foc.math
    e_foc.platform_abstraction
    e_foc.services.non_volatile_memory
    e_foc.state_machine
    infra.timer
    numerical.filters.passive
    services.tracer
)

target_sources(e_foc.supervision PRIVATE
    BusVoltageLimitMonitor.hpp
    BusVoltageLimitMonitor.cpp
    EncoderFreezeMonitor.hpp
    EncoderFreezeMonitor.cpp
    EncoderPlausibilityMonitor.hpp
    EncoderPlausibilityMonitor.cpp
    FollowingErrorMonitor.hpp
    FollowingErrorMonitor.cpp
    I2tThermalModel.hpp
    I2tThermalModel.cpp
    InterlockMonitor.hpp
    InterlockMonitor.cpp
    MotorOverload.hpp
    MotorOverload.cpp
    OverTemperature.hpp
    OverTemperature.cpp
    OverspeedMonitor.hpp
    OverspeedMonitor.cpp
    PeakCurrent.hpp
    PeakCurrent.cpp
    PhaseLossMonitor.hpp
    PhaseLossMonitor.cpp
    PositionLimitMonitor.hpp
    PositionLimitMonitor.cpp
    SustainedCondition.hpp
    SustainedCondition.cpp
    TargetReachedMonitor.hpp
    TargetReachedMonitor.cpp
)

add_subdirectory(test)
