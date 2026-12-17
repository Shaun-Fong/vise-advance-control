cmake_minimum_required(VERSION 3.20)
project(vise_advance_control LANGUAGES C CXX)

# Standalone build for advance_control.asi:
#
#   cmake -S custom-plugins -B build-zhc/custom-plugins
#   cmake --build build-zhc/custom-plugins --config Release --target advance_control_asi
#
# The build drops advance_control.asi back into this source directory so it can
# be copied straight into <runner>/bin/plugins/.

set(VISE_CUSTOM_OUTPUT_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

function(vise_custom_asi target output_name)
    set_target_properties(${target} PROPERTIES
        PREFIX ""
        OUTPUT_NAME "${output_name}"
        CXX_EXTENSIONS OFF
        RUNTIME_OUTPUT_DIRECTORY "${VISE_CUSTOM_OUTPUT_DIR}"
        LIBRARY_OUTPUT_DIRECTORY "${VISE_CUSTOM_OUTPUT_DIR}")

    get_property(_vise_custom_configs GLOBAL PROPERTY GENERATED_CONFIGS)
    if(NOT _vise_custom_configs)
        set(_vise_custom_configs ${CMAKE_CONFIGURATION_TYPES})
    endif()
    foreach(_vise_custom_cfg IN LISTS _vise_custom_configs)
        string(TOUPPER "${_vise_custom_cfg}" _vise_custom_cfg_upper)
        set_target_properties(${target} PROPERTIES
            "RUNTIME_OUTPUT_DIRECTORY_${_vise_custom_cfg_upper}" "${VISE_CUSTOM_OUTPUT_DIR}"
            "LIBRARY_OUTPUT_DIRECTORY_${_vise_custom_cfg_upper}" "${VISE_CUSTOM_OUTPUT_DIR}")
    endforeach()

    if(WIN32)
        set_target_properties(${target} PROPERTIES SUFFIX ".asi")
        target_compile_definitions(${target} PRIVATE
            UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
        if(MSVC)
            target_compile_options(${target} PRIVATE
                $<$<COMPILE_LANGUAGE:CXX>:/W4 /permissive- /utf-8>
                $<$<COMPILE_LANGUAGE:C>:/W3 /utf-8>)
        endif()
    else()
        set_target_properties(${target} PROPERTIES SUFFIX ".so")
    endif()
endfunction()

add_library(advance_control_asi SHARED
    ../advance_control/advance_control.cpp
    ../advance_control/ac_util.cpp
    ../advance_control/ac_input.cpp
    ../advance_control/ac_camera.cpp
    ../advance_control/ac_state.cpp
    ../advance_control/ac_icon.cpp
    ../advance_control/ac_phone.cpp
    ../advance_control/ac_map.cpp
    ../advance_control/ac_gameui.cpp
    ../advance_control/ac_game_menu.cpp
    ../advance_control/ac_gfx.cpp
    ../advance_control/ac_menu.cpp
    ../advance_control/keymap.cpp
    third_party/minhook/src/buffer.c
    third_party/minhook/src/hook.c
    third_party/minhook/src/trampoline.c
    third_party/minhook/src/hde/hde32.c
    third_party/minhook/src/hde/hde64.c)

target_include_directories(advance_control_asi PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../sdk/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/../core/include"
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../advance_control"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/minhook/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/minhook/src")

target_compile_definitions(advance_control_asi PRIVATE MH_STATIC)
target_compile_features(advance_control_asi PRIVATE cxx_std_20)
target_link_libraries(advance_control_asi PRIVATE user32 xinput psapi)

vise_custom_asi(advance_control_asi advance_control)
