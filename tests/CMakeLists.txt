cmake_minimum_required(VERSION 3.20)
project(vise_advance_control_tests LANGUAGES C CXX)

if(NOT WIN32 OR NOT MSVC)
    message(FATAL_ERROR "advance_control offline tests require Windows and MSVC")
endif()

add_compile_options(/utf-8)
add_compile_definitions(UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)

get_filename_component(AC_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
enable_testing()

add_executable(advance_keymap_test
    keymap_test.cpp
    "${AC_ROOT}/advance_control/keymap.cpp")
target_compile_features(advance_keymap_test PRIVATE cxx_std_17)
target_include_directories(advance_keymap_test PRIVATE "${AC_ROOT}/advance_control")
target_link_libraries(advance_keymap_test PRIVATE user32)
add_test(NAME keymap COMMAND advance_keymap_test
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")

add_executable(advance_keymap_template_test
    keymap_template_check.cpp
    "${AC_ROOT}/advance_control/keymap.cpp")
target_compile_features(advance_keymap_template_test PRIVATE cxx_std_17)
target_include_directories(advance_keymap_template_test PRIVATE "${AC_ROOT}/advance_control")
target_link_libraries(advance_keymap_template_test PRIVATE user32)
add_test(NAME keymap_template COMMAND advance_keymap_template_test
    WORKING_DIRECTORY "${AC_ROOT}")

add_executable(advance_player_state_test player_state_test.cpp)
target_compile_features(advance_player_state_test PRIVATE cxx_std_20)
target_include_directories(advance_player_state_test PRIVATE
    "${AC_ROOT}/custom-plugins"
    "${AC_ROOT}/sdk/include")
add_test(NAME player_state COMMAND advance_player_state_test)

add_executable(advance_radio_guard_test radio_guard_test.cpp)
target_compile_features(advance_radio_guard_test PRIVATE cxx_std_20)
target_include_directories(advance_radio_guard_test PRIVATE "${AC_ROOT}")
add_test(NAME radio_guard COMMAND advance_radio_guard_test)

add_executable(advance_cursor_test cursor_test.cpp)
target_compile_features(advance_cursor_test PRIVATE cxx_std_17)
target_include_directories(advance_cursor_test PRIVATE "${AC_ROOT}/advance_control")
add_test(NAME cursor COMMAND advance_cursor_test)

set(AC_MINHOOK_DIR "${AC_ROOT}/custom-plugins/third_party/minhook")
add_executable(advance_game_menu_test
    game_menu_test.cpp
    "${AC_ROOT}/advance_control/ac_game_menu.cpp"
    "${AC_ROOT}/advance_control/ac_map.cpp"
    "${AC_MINHOOK_DIR}/src/buffer.c"
    "${AC_MINHOOK_DIR}/src/hook.c"
    "${AC_MINHOOK_DIR}/src/trampoline.c"
    "${AC_MINHOOK_DIR}/src/hde/hde32.c"
    "${AC_MINHOOK_DIR}/src/hde/hde64.c")
target_compile_features(advance_game_menu_test PRIVATE cxx_std_20)
target_compile_definitions(advance_game_menu_test PRIVATE MH_STATIC)
target_include_directories(advance_game_menu_test PRIVATE
    "${AC_ROOT}/advance_control"
    "${AC_ROOT}/sdk/include"
    "${AC_ROOT}/core/include"
    "${AC_ROOT}/custom-plugins"
    "${AC_MINHOOK_DIR}/include"
    "${AC_MINHOOK_DIR}/src")
target_link_libraries(advance_game_menu_test PRIVATE user32)
add_test(NAME game_menu_direct COMMAND advance_game_menu_test direct)
add_test(NAME game_menu_fallback COMMAND advance_game_menu_test fallback)

# gameui_test.cpp 直接包含 ac_gameui.cpp 以访问文件内匿名命名空间的桥/缓存，
# 注入假 GameUI 表验证状态 toast 的 debug 门控，不增加生产导出。
add_executable(advance_gameui_test gameui_test.cpp)
target_compile_features(advance_gameui_test PRIVATE cxx_std_20)
target_include_directories(advance_gameui_test PRIVATE
    "${AC_ROOT}/advance_control"
    "${AC_ROOT}/sdk/include"
    "${AC_ROOT}/core/include"
    "${AC_ROOT}/custom-plugins"
    "${AC_ROOT}/custom-plugins/third_party/minhook/include"
    "${AC_ROOT}/custom-plugins/third_party/minhook/src")
target_link_libraries(advance_gameui_test PRIVATE user32)
add_test(NAME gameui COMMAND advance_gameui_test)
