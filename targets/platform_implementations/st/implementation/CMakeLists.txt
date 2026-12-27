add_library(e_foc.platform_abstraction_${E_FOC_TARGET_PLATFORM})

target_include_directories(e_foc.platform_abstraction_${E_FOC_TARGET_PLATFORM} PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_LIST_DIR}/../../../..>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
)

target_link_libraries(e_foc.platform_abstraction_${E_FOC_TARGET_PLATFORM} PUBLIC
    e_foc.platform_abstraction
    drivers.eeprom
    e_foc.foc.math
    e_foc.services.cli
    infra.event
    infra.timer
    services.tracer
    services.util.watchdog
    e_foc.error_handling_cortex_m
    e_foc.platform_abstraction_cortex_m_common
    e_foc.platform_abstraction_${E_FOC_TARGET_BOARD}
    e_foc.motor_board
)

target_compile_definitions(e_foc.platform_abstraction_${E_FOC_TARGET_PLATFORM} PUBLIC
    HARDWARE_PINS_AND_PERIPHERALS_HEADER="targets/platform_implementations/${E_FOC_TARGET_PLATFORM}/${E_FOC_ST_PIN_MAP}/PinsAndPeripherals.hpp"
    BOARD_PERIPHERALS_HEADER="targets/platform_implementations/${E_FOC_TARGET_PLATFORM}/${E_FOC_TARGET_BOARD}/BoardPeripherals.hpp"
)

target_sources(e_foc.platform_abstraction_${E_FOC_TARGET_PLATFORM} PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/../../error_handling_cortex_m/FaultHandler.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../${E_FOC_ST_PIN_MAP}/PinsAndPeripherals.cpp
    ${E_FOC_ST_BOARD_SOURCES}
    AdcTriggeredByPwmStm.hpp
    CutPowerStage.cpp
    PlatformFactoryImpl.cpp
    PlatformFactoryImpl.hpp
)

if(EMIL_INCLUDE_SEGGER_RTT)
    target_compile_definitions(e_foc.platform_abstraction_${E_FOC_TARGET_PLATFORM} PUBLIC E_FOC_CONSOLE_ON_RTT)
endif()
