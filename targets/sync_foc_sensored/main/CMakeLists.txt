add_executable(e_foc.sync_foc_sensored.main)

add_subdirectory(instantiations)

target_include_directories(e_foc.sync_foc_sensored.main PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_LIST_DIR}/../../../../>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
)

target_link_libraries(e_foc.sync_foc_sensored.main PUBLIC
    e_foc.platform_abstraction_impl
    e_foc.sync_foc_sensored.main.inst
    numerical.controllers.implementations
)

target_sources(e_foc.sync_foc_sensored.main PRIVATE
    Main.cpp
)

if(TARGET_MCU_VENDOR STREQUAL "st")
    e_foc_st_target_linker_scripts(e_foc.sync_foc_sensored.main APPLICATION)
    halst_target_bringup(e_foc.sync_foc_sensored.main)
elseif(TARGET_MCU_VENDOR STREQUAL "ti")
    e_foc_ti_target_linker_scripts(e_foc.sync_foc_sensored.main APPLICATION)
    hal_ti_target_bringup(e_foc.sync_foc_sensored.main)
elseif(E_FOC_TARGET_PLATFORM STREQUAL "qemu")
    e_foc_link_qemu_runtime(e_foc.sync_foc_sensored.main)
    e_foc_qemu_target_linker_scripts(e_foc.sync_foc_sensored.main APPLICATION)
endif()

if(DEFINED TARGET_MCU_VENDOR OR E_FOC_TARGET_PLATFORM STREQUAL "qemu")
    emil_generate_artifacts(TARGET e_foc.sync_foc_sensored.main MAP BIN HEX)
endif()
