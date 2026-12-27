# The board carries the microcontroller on the pins of the NUCLEO-G474RE
set(E_FOC_ST_PIN_MAP NUCLEO-G474RE PARENT_SCOPE)

# Shared by the application and the bootloader
add_library(e_foc.external_flash STATIC)

target_include_directories(e_foc.external_flash PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_LIST_DIR}/../../../..>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
)

target_link_libraries(e_foc.external_flash PUBLIC
    hal.cortex_m
    hal_st.stm32fxxx
    hal_st.synchronous_stm32fxxx
    services.synchronous_flash
    services.synchronous_peripheral
)

target_sources(e_foc.external_flash PRIVATE
    ExternalFlash.cpp
    ExternalFlash.hpp
)

add_library(e_foc.platform_abstraction_${E_FOC_TARGET_BOARD} INTERFACE)

target_include_directories(e_foc.platform_abstraction_${E_FOC_TARGET_BOARD} INTERFACE
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_LIST_DIR}/../../../..>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
)

target_link_libraries(e_foc.platform_abstraction_${E_FOC_TARGET_BOARD} INTERFACE
    e_foc.boards
    e_foc.external_flash
)

target_sources(e_foc.platform_abstraction_${E_FOC_TARGET_BOARD} INTERFACE
    ../NUCLEO-G474RE/PinsAndPeripherals.hpp
    BoardPeripherals.hpp
    OverVoltageTrip.hpp
    PowerStageNtc.hpp
)

set_property(GLOBAL PROPERTY E_FOC_BOOTLOADER_LDSCRIPTS "${CMAKE_CURRENT_LIST_DIR}/ldscripts")
set(E_FOC_ST_BOARD_SOURCES "${CMAKE_CURRENT_LIST_DIR}/BoardPeripherals.cpp" "${CMAKE_CURRENT_LIST_DIR}/OverVoltageTrip.cpp" "${CMAKE_CURRENT_LIST_DIR}/PowerStageNtc.cpp" PARENT_SCOPE)
