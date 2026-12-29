cmake_minimum_required(VERSION 3.20)
project(tonex_simulator C)

set(CMAKE_C_STANDARD 11)
set(SRC ${CMAKE_CURRENT_SOURCE_DIR}/../source)
set(UI ${SRC}/main/ui_generated_800x480land)

file(GLOB_RECURSE LVGL_SOURCES ${SRC}/components/lvgl__lvgl/src/*.c)
file(GLOB UI_SOURCES ${UI}/*.c)

add_executable(simulator main.c test_tools.c test_main.c test_save.c test_presets.c test_stage.c test_knobs.c test_settings.c test_features.c test_robust.c test_personas.c manual_shots.c fake_controller.c fake_main_screen.c
    ${SRC}/main/display_menu.c ${SRC}/main/display_widgets.c ${SRC}/main/display_tool.c ${SRC}/main/display_scene_card.c ${SRC}/main/display_scene_row.c ${SRC}/main/display_save.c
    ${SRC}/main/display_korean.c ${SRC}/main/display_preset_list.c ${SRC}/main/display_performance.c ${SRC}/main/display_setlist.c ${SRC}/main/display_lock.c ${SRC}/main/display_language.c ${SRC}/main/display_device.c ${SRC}/main/display_reset.c ${SRC}/main/display_details.c ${SRC}/main/display_keyboard.c ${SRC}/main/hangul_input.c ${SRC}/main/display_case.c ${SRC}/main/ui_language.c ${SRC}/main/setlist.c
    ${SRC}/main/display_dialog.c ${SRC}/main/display_cabinet.c ${SRC}/main/display_mic_field.c ${SRC}/main/display_mic_icon.c ${SRC}/main/display_speaker.c ${SRC}/main/mic_perspective.c ${SRC}/main/display_backup.c
    ${SRC}/main/tone_scenes.c ${SRC}/main/tone_memory.c ${SRC}/main/event_log.c ${SRC}/main/display_tone_sync.c ${SRC}/main/solo_boost.c fake_nvs.c ${SRC}/main/display_param.c ${SRC}/main/display_plate.c ${SRC}/main/display_slider.c ${SRC}/main/display_dial.c ${SRC}/main/display_knobs.c ${SRC}/main/display_knob_zoom.c ${SRC}/main/display_knob_tap.c ${SRC}/main/display_toggle.c
    ${SRC}/main/display_skin.c ${SRC}/main/display_front.c ${SRC}/main/display_chain.c ${SRC}/main/display_stage.c ${SRC}/main/display_main.c ${SRC}/main/display_skin_list.c ${SRC}/main/display_help.c ${SRC}/main/display_help_korean.c ${SRC}/main/display_help_english.c ${SRC}/main/display_eq.c ${SRC}/main/display_dynamics.c ${SRC}/main/display_echo.c ${SRC}/main/display_echo_graph.c ${SRC}/main/note_time.c ${SRC}/main/display_value_box.c ${SRC}/main/display_eq_graph.c ${SRC}/main/display_graph_tag.c ${SRC}/main/eq_curve.c ${SRC}/main/display_main_top.c ${SRC}/main/tone_backup.c ${SRC}/main/tone_origin.c ${SRC}/main/images/ui_images.c
    ${SRC}/main/fonts/ui_font_korean_20.c ${SRC}/main/fonts/ui_font_korean_24.c ${SRC}/main/fonts/ui_font_16.c ${SRC}/main/fonts/ui_font_30.c ${SRC}/main/fonts/ui_font_34.c ${SRC}/main/fonts/ui_font_48.c
    ${SRC}/main/fonts/ui_font_digits_160.c ${UI_SOURCES} ${LVGL_SOURCES})
# stubs first, so they replace the ESP-IDF headers
target_include_directories(simulator PRIVATE stubs . ${UI} ${SRC}/main ${SRC}/components/lvgl__lvgl)
file(STRINGS ${SRC}/CMakeLists.txt VERSION_LINE REGEX "PROJECT_VER")
string(REGEX REPLACE ".*\"(.*)\".*" "\\1" APP_VERSION ${VERSION_LINE})
target_compile_definitions(simulator PRIVATE APP_VERSION="${APP_VERSION}" LV_CONF_INCLUDE_SIMPLE LV_LVGL_H_INCLUDE_SIMPLE _CRT_SECURE_NO_WARNINGS)

# firmware modules that need no display
add_executable(module_tests module_tests.c ${SRC}/main/message_reassembler.c ${SRC}/main/tone_snapshot.c
    ${SRC}/main/tone_scenes.c ${SRC}/main/tone_memory.c ${SRC}/main/tone_sync.c ${SRC}/main/event_log.c ${SRC}/main/restart_reason.c ${SRC}/main/skin_match.c ${SRC}/main/skin_words.c ${SRC}/main/skin_names.c ${SRC}/main/skin_choice.c ${SRC}/main/midi_actions.c ${SRC}/main/bluetooth_name.c ${SRC}/main/tone_backup.c ${SRC}/main/tone_origin.c ${SRC}/main/tap_tempo.c ${SRC}/main/eq_curve.c ${SRC}/main/mic_perspective.c ${SRC}/main/note_time.c ${SRC}/main/solo_boost.c ${SRC}/main/setlist.c ${SRC}/main/ui_language.c ${SRC}/main/midi_parser.c ${SRC}/main/utf8_text.c math_tests.c skin_tests.c setlist_tests.c sync_tests.c flow_tests.c midi_tests.c utf8_tests.c hangul_tests.c ${SRC}/main/hangul_input.c fake_nvs.c)
target_include_directories(module_tests PRIVATE stubs ${SRC}/main)

# firmware update over WiFi
add_executable(update_tests update_tests.c ${SRC}/main/firmware_update.c)
target_include_directories(update_tests PRIVATE stubs_ota stubs ${SRC}/main)

# data from the pedal. usb_tests.c includes usb_tonex_one.c
add_executable(usb_tests usb_tests.c usb_stubs.c fake_nvs.c ${SRC}/main/usb_tonex_common.c ${SRC}/main/tonex_params.c ${SRC}/main/message_reassembler.c
    ${SRC}/main/utf8_text.c ${SRC}/main/tone_snapshot.c ${SRC}/main/tone_backup.c ${SRC}/main/tone_origin.c ${SRC}/main/tone_scenes.c ${SRC}/main/tone_memory.c ${SRC}/main/tone_sync.c ${SRC}/main/solo_boost.c ${SRC}/main/event_log.c ${SRC}/main/ui_language.c)
target_include_directories(usb_tests PRIVATE stubs_usb stubs . ${SRC}/main ${SRC}/components/lvgl__lvgl)
target_compile_definitions(usb_tests PRIVATE LV_CONF_INCLUDE_SIMPLE LV_LVGL_H_INCLUDE_SIMPLE _CRT_SECURE_NO_WARNINGS)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(SDL2 REQUIRED)
    target_link_libraries(simulator PRIVATE SDL2::SDL2 m)
    target_compile_definitions(usb_tests PRIVATE _GNU_SOURCE)
    target_link_libraries(usb_tests PRIVATE m)
    target_link_libraries(module_tests PRIVATE m)

    enable_testing()
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/pictures")
    foreach(target module_tests update_tests usb_tests)
        add_test(NAME ${target} COMMAND ${target})
    endforeach()
    add_test(NAME ui COMMAND simulator --test "${CMAKE_CURRENT_BINARY_DIR}/pictures")
    add_test(NAME personas COMMAND simulator --personas 1)
    set_tests_properties(ui personas PROPERTIES WORKING_DIRECTORY "${SRC}/..")
endif()

option(SANITIZE "stop at each wrong memory access" OFF)
if(SANITIZE)
    foreach(target simulator module_tests update_tests usb_tests)
        if(MSVC)
            target_compile_options(${target} PRIVATE /fsanitize=address /Zi)
            target_link_options(${target} PRIVATE /INCREMENTAL:NO /DEBUG)
        else()
            target_compile_options(${target} PRIVATE -fsanitize=address -fno-omit-frame-pointer -g)
            target_link_options(${target} PRIVATE -fsanitize=address)
        endif()
    endforeach()
endif()

if(MSVC)
    target_compile_options(usb_tests PRIVATE /utf-8 /wd5287 /FI${CMAKE_CURRENT_SOURCE_DIR}/stubs/msvc_compat.h)
    target_compile_options(update_tests PRIVATE /utf-8 /FI${CMAKE_CURRENT_SOURCE_DIR}/stubs/msvc_compat.h)
    target_compile_options(simulator PRIVATE /utf-8 /wd5287 /FI${CMAKE_CURRENT_SOURCE_DIR}/stubs/msvc_compat.h)
    target_compile_options(module_tests PRIVATE /utf-8 /FI${CMAKE_CURRENT_SOURCE_DIR}/stubs/msvc_compat.h)
endif()
