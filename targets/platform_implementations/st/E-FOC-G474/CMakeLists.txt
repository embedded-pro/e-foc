# The board carries the microcontroller on the pins of the NUCLEO-G474RE
set(E_FOC_ST_PIN_MAP NUCLEO-G474RE PARENT_SCOPE)

add_library(e_foc.platform_abstraction_${E_FOC_TARGET_BOARD} INTERFACE)

target_include_directories(e_foc.platform_abstraction_${E_FOC_TARGET_BOARD} INTERFACE
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_LIST_DIR}/../../../..>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
)

target_link_libraries(e_foc.platform_abstraction_${E_FOC_TARGET_BOARD} INTERFACE
    e_foc.boards
    hal_st.stm32fxxx
    hal_st.synchronous_stm32fxxx
)

target_sources(e_foc.platform_abstraction_${E_FOC_TARGET_BOARD} INTERFACE
    ../NUCLEO-G474RE/PinsAndPeripherals.hpp
)
