add_library(e_foc.platform_abstraction)
emil_build_for(e_foc.platform_abstraction)

add_subdirectory(interfaces)

target_include_directories(e_foc.platform_abstraction PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_LIST_DIR}/../..>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
)

target_link_libraries(e_foc.platform_abstraction PUBLIC
    can_lite.core
    can_lite.categories.firmware_upgrade.session
    services.util
    hal.interfaces
    hal.synchronous_interfaces
    infra.util
    infra.event
    infra.stream
    infra.timer
    e_foc.foc.interfaces
    e_foc.foc.math
    e_foc.platform_abstraction.interfaces
)

target_sources(e_foc.platform_abstraction PRIVATE
    AdcPhaseCurrentMeasurement.hpp
    BoardProtection.hpp
    DecimatingThreePhaseInverter.hpp
    DecimatingThreePhaseInverter.cpp
    DriveInterlock.hpp
    EncoderZero.hpp
    FlashOnSynchronousFlash.cpp
    FlashOnSynchronousFlash.hpp
    NoEncoderIndex.hpp
    NtcThermistor.cpp
    NtcThermistor.hpp
    LowSideShuntWindow.hpp
    PlatformDiagnostics.hpp
    PlatformDiagnostics.cpp
    PlatformFactory.hpp
    PlatformFactory.cpp
    PowerStageTrip.hpp
    QuadratureEncoderDecorator.hpp
)
add_subdirectory(test)
add_subdirectory(test_doubles)
