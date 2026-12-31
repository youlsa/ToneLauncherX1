cmake_minimum_required(VERSION 3.20)
project(tonex_simulator C)

set(CMAKE_C_STANDARD 11)
set(SRC ${CMAKE_CURRENT_SOURCE_DIR}/../source)
set(UI ${SRC}/main/ui_generated_800x480land)

file(GLOB_RECURSE LVGL_SOURCES ${SRC}/components/lvgl__lvgl/src/*.c)
file(GLOB UI_SOURCES ${UI}/*.c)

add_executable(simulator skin_partition.c ${SRC}/main/skin_image.c main.c test_ws349.c test_tools.c test_main.c test_save.c test_presets.c test_stage.c test_knobs.c test_settings.c test_features.c test_robust.c test_personas.c manual_shots.c fake_controller.c fake_main_screen.c
    ${SRC}/main/display_menu.c ${SRC}/main/display_notice.c ${SRC}/main/display_widgets.c ${SRC}/main/display_tool.c ${SRC}/main/display_scene_card.c ${SRC}/main/display_scene_row.c ${SRC}/main/display_save.c
    ${SRC}/main/display_korean.c ${SRC}/main/display_preset_list.c ${SRC}/main/display_performance.c ${SRC}/main/display_setlist.c ${SRC}/main/display_setlists.c ${SRC}/main/display_song.c ${SRC}/main/display_text_editor.c ${SRC}/main/display_copy.c ${SRC}/main/effect_clipboard.c ${SRC}/main/display_lock.c ${SRC}/main/display_language.c ${SRC}/main/display_ws349.c ${SRC}/main/display_ws349_knobs.c ${SRC}/main/display_device.c ${SRC}/main/display_reset.c ${SRC}/main/display_details.c ${SRC}/main/display_keyboard.c ${SRC}/main/hangul_input.c ${SRC}/main/display_case.c ${SRC}/main/ui_language.c ${SRC}/main/setlist.c ${SRC}/main/setlist_storage.c
    ${SRC}/main/display_dialog.c ${SRC}/main/display_cabinet.c ${SRC}/main/display_mic_field.c ${SRC}/main/display_mic_icon.c ${SRC}/main/display_speaker.c ${SRC}/main/mic_perspective.c ${SRC}/main/display_backup.c
    ${SRC}/main/tone_scenes.c ${SRC}/main/tone_memory.c ${SRC}/main/event_log.c ${SRC}/main/display_tone_sync.c ${SRC}/main/solo_boost.c ${SRC}/main/cabinet_choice.c fake_nvs.c ${SRC}/main/display_param.c ${SRC}/main/display_plate.c ${SRC}/main/display_slider.c ${SRC}/main/display_dial.c ${SRC}/main/display_knobs.c ${SRC}/main/display_knob_zoom.c ${SRC}/main/display_knob_tap.c ${SRC}/main/display_toggle.c
    ${SRC}/main/display_skin.c ${SRC}/main/display_front.c ${SRC}/main/display_chain.c ${SRC}/main/display_stage.c ${SRC}/main/display_main.c ${SRC}/main/display_skin_list.c ${SRC}/main/display_skin_tabs.c ${SRC}/main/skin_merge.c ${SRC}/main/skin_order.c ${SRC}/main/display_help.c ${SRC}/main/display_help_korean.c ${SRC}/main/display_help_english.c ${SRC}/main/display_eq.c ${SRC}/main/display_dynamics.c ${SRC}/main/display_echo.c ${SRC}/main/display_echo_graph.c ${SRC}/main/note_time.c ${SRC}/main/display_value_box.c ${SRC}/main/display_eq_graph.c ${SRC}/main/display_graph_tag.c ${SRC}/main/eq_curve.c ${SRC}/main/display_main_top.c ${SRC}/main/tone_backup.c ${SRC}/main/tone_origin.c ${SRC}/main/images/ui_images.c
    ${SRC}/main/fonts/ui_font_korean_20.c ${SRC}/main/fonts/ui_font_korean_24.c ${SRC}/main/fonts/ui_font_16.c ${SRC}/main/fonts/ui_font_30.c ${SRC}/main/fonts/ui_font_34.c ${SRC}/main/fonts/ui_font_48.c
    ${SRC}/main/fonts/ui_font_digits_160.c ${UI_SOURCES} ${LVGL_SOURCES})
# stubs first, so they replace the ESP-IDF headers
target_include_directories(simulator PRIVATE stubs . ${UI} ${SRC}/main ${SRC}/components/lvgl__lvgl)
file(STRINGS ${SRC}/CMakeLists.txt VERSION_LINE REGEX "PROJECT_VER")
string(REGEX REPLACE ".*\"(.*)\".*" "\\1" APP_VERSION ${VERSION_LINE})
target_compile_definitions(simulator PRIVATE APP_VERSION="${APP_VERSION}" LIMIT_HEAP LV_CONF_INCLUDE_SIMPLE LV_LVGL_H_INCLUDE_SIMPLE _CRT_SECURE_NO_WARNINGS)

# firmware modules that need no display
add_executable(module_tests module_tests.c ${SRC}/main/message_reassembler.c ${SRC}/main/tone_snapshot.c
    ${SRC}/main/tone_scenes.c ${SRC}/main/tone_memory.c ${SRC}/main/tone_sync.c ${SRC}/main/event_log.c ${SRC}/main/restart_reason.c ${SRC}/main/crash_record.c ${SRC}/main/skin_match.c ${SRC}/main/skin_merge.c ${SRC}/main/skin_order.c ${SRC}/main/skin_words.c ${SRC}/main/skin_names.c ${SRC}/main/skin_choice.c ${SRC}/main/midi_actions.c ${SRC}/main/bluetooth_name.c ${SRC}/main/bluetooth_log.c ${SRC}/main/tone_backup.c ${SRC}/main/tone_origin.c ${SRC}/main/tap_tempo.c ${SRC}/main/eq_curve.c ${SRC}/main/mic_perspective.c ${SRC}/main/note_time.c ${SRC}/main/solo_boost.c ${SRC}/main/cabinet_choice.c ${SRC}/main/kept_messages.c ${SRC}/main/web_origin.c small_tests.c ${SRC}/main/setlist.c ${SRC}/main/setlist_storage.c ${SRC}/main/ui_language.c ${SRC}/main/midi_parser.c ${SRC}/main/utf8_text.c math_tests.c skin_tests.c setlist_tests.c show_tests.c ${SRC}/main/effect_clipboard.c sync_tests.c flow_tests.c midi_tests.c utf8_tests.c hangul_tests.c ${SRC}/main/hangul_input.c fake_nvs.c)
target_include_directories(module_tests PRIVATE stubs ${SRC}/main)

# firmware update over WiFi
add_executable(update_tests update_tests.c ${SRC}/main/firmware_update.c)
target_include_directories(update_tests PRIVATE stubs_ota stubs ${SRC}/main)

# data from the pedal. usb_tests.c includes usb_tonex_one.c
add_executable(usb_tests usb_tests.c song_tests.c ${SRC}/main/effect_clipboard.c usb_stubs.c fake_nvs.c ${SRC}/main/usb_commands.c ${SRC}/main/usb_tonex_common.c ${SRC}/main/tonex_params.c ${SRC}/main/message_reassembler.c
    ${SRC}/main/utf8_text.c ${SRC}/main/tone_snapshot.c ${SRC}/main/tone_backup.c ${SRC}/main/tone_origin.c ${SRC}/main/tone_scenes.c ${SRC}/main/tone_memory.c ${SRC}/main/tone_sync.c ${SRC}/main/solo_boost.c ${SRC}/main/event_log.c ${SRC}/main/ui_language.c)
target_include_directories(usb_tests PRIVATE stubs_usb stubs . ${SRC}/main ${SRC}/components/lvgl__lvgl)
target_compile_definitions(usb_tests PRIVATE LV_CONF_INCLUDE_SIMPLE LV_LVGL_H_INCLUDE_SIMPLE _CRT_SECURE_NO_WARNINGS)

# the USB plug and the WiFi. connection_tests.c includes usb_comms.c
add_executable(connection_tests connection_tests.c ${SRC}/main/usb_commands.c ${SRC}/main/wifi_access.c)
target_include_directories(connection_tests PRIVATE stubs_connection stubs_control stubs stubs_usb . ${SRC}/main ${SRC}/components/lvgl__lvgl)
target_compile_definitions(connection_tests PRIVATE LV_CONF_INCLUDE_SIMPLE LV_LVGL_H_INCLUDE_SIMPLE _CRT_SECURE_NO_WARNINGS)

# the two chips with the inputs and outputs
add_executable(io_tests io_tests.c ${SRC}/main/CH422G.c ${SRC}/main/SX1509.c)
target_include_directories(io_tests PRIVATE stubs_io stubs_control stubs stubs_usb . ${SRC}/main)
target_compile_definitions(io_tests PRIVATE _CRT_SECURE_NO_WARNINGS)

# what a MIDI controller hears back. feedback_tests.c includes midi_feedback.c
add_executable(feedback_tests feedback_tests.c ${SRC}/main/tonex_params.c)
target_include_directories(feedback_tests PRIVATE stubs_feedback stubs_control stubs stubs_usb . ${SRC}/main)
target_compile_definitions(feedback_tests PRIVATE _CRT_SECURE_NO_WARNINGS)

# how the pictures get to the panel
add_executable(flush_tests flush_tests.c ${SRC}/main/display_flush.c ${SRC}/main/dirty_areas.c)
target_include_directories(flush_tests PRIVATE stubs_flush stubs . ${SRC}/main ${SRC}/components/lvgl__lvgl)
target_compile_definitions(flush_tests PRIVATE LV_CONF_INCLUDE_SIMPLE LV_LVGL_H_INCLUDE_SIMPLE _CRT_SECURE_NO_WARNINGS)

# settings, footswitches and MIDI. control_tests.c includes control.c, input_tests.c includes footswitches.c
set(JSON ${SRC}/managed_components/espressif__json)
set(HOST_TESTS module_tests update_tests usb_tests connection_tests flush_tests io_tests feedback_tests)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT
   (EXISTS "${JSON}_parser/src/json_parser.c" AND EXISTS "${JSON}_generator/src/json_generator.c"
    AND EXISTS "${SRC}/managed_components/espressif__jsmn/include/jsmn.h"))
    message(STATUS "Skipping control_tests. Build the firmware first to fetch the ESP-IDF JSON components.")
else()
    add_executable(control_tests control_tests.c input_tests.c backup_tests.c memory_tests.c control_stubs.c fake_nvs.c ${SRC}/main/crash_record.c ${SRC}/main/web_extras.c ${SRC}/main/web_setlists.c ${SRC}/main/web_tones.c ${SRC}/main/effect_clipboard.c file_tests.c ${SRC}/main/preset_favorites.c ${SRC}/main/setlist.c ${SRC}/main/setlist_storage.c ${SRC}/main/skin_choice.c ${SRC}/main/skin_match.c ${SRC}/main/skin_merge.c ${SRC}/main/skin_words.c ${SRC}/main/skin_names.c
        ${SRC}/main/midi_helper.c ${SRC}/main/midi_helper_tonex.c ${SRC}/main/midi_parser.c ${SRC}/main/midi_actions.c ${SRC}/main/tonex_params.c ${SRC}/main/solo_boost.c ${SRC}/main/kept_messages.c ${SRC}/main/tap_tempo.c ${SRC}/main/event_log.c ${SRC}/main/ui_language.c ${SRC}/main/utf8_text.c
        ${SRC}/main/tone_scenes.c ${SRC}/main/tone_memory.c ${SRC}/main/tone_sync.c ${SRC}/main/tone_snapshot.c ${SRC}/main/tone_backup.c ${SRC}/main/tone_origin.c ${JSON}_parser/src/json_parser.c ${JSON}_generator/src/json_generator.c)
    target_include_directories(control_tests PRIVATE stubs_control stubs stubs_usb . ${SRC}/main ${SRC}/components/lvgl__lvgl ${JSON}_parser/include ${JSON}_generator/include ${SRC}/managed_components/espressif__jsmn/include)
    target_compile_definitions(control_tests PRIVATE LV_CONF_INCLUDE_SIMPLE LV_LVGL_H_INCLUDE_SIMPLE _CRT_SECURE_NO_WARNINGS COUNT_HEAP WEB_FOLDER="${SRC}/main/web")
    list(APPEND HOST_TESTS control_tests)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(SDL2 REQUIRED)
    target_link_libraries(simulator PRIVATE SDL2::SDL2 m)
    target_compile_definitions(usb_tests PRIVATE _GNU_SOURCE)
    target_link_libraries(usb_tests PRIVATE m)
    target_link_libraries(module_tests PRIVATE m)
    target_link_libraries(feedback_tests PRIVATE m)
    if(TARGET control_tests)
        target_link_libraries(control_tests PRIVATE m)
        get_target_property(gpio_sources control_tests SOURCES)
        list(REMOVE_ITEM gpio_sources input_tests.c)
        foreach(board JC3248W535 WS35B)
            set(target gpio_tests_${board})
            add_executable(${target} gpio_switch_tests.c ${gpio_sources})
            target_include_directories(${target} PRIVATE $<TARGET_PROPERTY:control_tests,INCLUDE_DIRECTORIES>)
            target_compile_definitions(${target} PRIVATE $<TARGET_PROPERTY:control_tests,COMPILE_DEFINITIONS>
                CONFIG_BOARD_AXS15231B=1 CONFIG_BOARD_${board}=1)
            target_link_libraries(${target} PRIVATE m)
            list(APPEND HOST_TESTS ${target})
        endforeach()
    endif()

    enable_testing()
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/pictures")
    foreach(target IN LISTS HOST_TESTS)
        add_test(NAME ${target} COMMAND ${target})
    endforeach()
    add_test(NAME ui COMMAND simulator --test "${CMAKE_CURRENT_BINARY_DIR}/pictures")
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/numeric")
    add_test(NAME ui_compact COMMAND simulator --test-compact "${CMAKE_CURRENT_BINARY_DIR}/numeric")
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/stale_rows")
    add_test(NAME ui_stale_skin_rows COMMAND simulator --test-compact "${CMAKE_CURRENT_BINARY_DIR}/stale_rows")
    set_tests_properties(ui_stale_skin_rows PROPERTIES WORKING_DIRECTORY "${SRC}/.."
        ENVIRONMENT "TLX_STALE_SKIN_ROWS=1;GLIBC_TUNABLES=glibc.malloc.tcache_count=0")
    add_test(NAME personas COMMAND simulator --personas 1)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/ws349")
    add_test(NAME ui_ws349 COMMAND simulator --test-ws349 "${CMAKE_CURRENT_BINARY_DIR}/ws349")
    set_tests_properties(ui ui_compact ui_ws349 personas PROPERTIES WORKING_DIRECTORY "${SRC}/..")
    # mallinfo2 counts glibc's per-thread freelist as live allocations.
    # Keep the heap-growth assertion independent of the order of UI tests.
    set_tests_properties(ui ui_compact PROPERTIES ENVIRONMENT "GLIBC_TUNABLES=glibc.malloc.tcache_count=0")
endif()

option(SANITIZE "stop at each wrong memory access" OFF)
if(SANITIZE)
    foreach(target simulator ${HOST_TESTS})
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
    target_compile_options(connection_tests PRIVATE /utf-8 /wd5287 /FI${CMAKE_CURRENT_SOURCE_DIR}/stubs/msvc_compat.h)
    target_compile_options(usb_tests PRIVATE /utf-8 /wd5287 /FI${CMAKE_CURRENT_SOURCE_DIR}/stubs/msvc_compat.h)
    target_compile_options(control_tests PRIVATE /utf-8 /wd5287 /FI${CMAKE_CURRENT_SOURCE_DIR}/stubs/msvc_compat.h)
    target_compile_options(io_tests PRIVATE /utf-8 /FI${CMAKE_CURRENT_SOURCE_DIR}/stubs/msvc_compat.h)
    target_compile_options(feedback_tests PRIVATE /utf-8 /wd5287 /FI${CMAKE_CURRENT_SOURCE_DIR}/stubs/msvc_compat.h)
    target_compile_options(flush_tests PRIVATE /utf-8 /FI${CMAKE_CURRENT_SOURCE_DIR}/stubs/msvc_compat.h)
    target_compile_options(update_tests PRIVATE /utf-8 /FI${CMAKE_CURRENT_SOURCE_DIR}/stubs/msvc_compat.h)
    target_compile_options(simulator PRIVATE /utf-8 /wd5287 /FI${CMAKE_CURRENT_SOURCE_DIR}/stubs/msvc_compat.h)
    target_compile_options(module_tests PRIVATE /utf-8 /FI${CMAKE_CURRENT_SOURCE_DIR}/stubs/msvc_compat.h)
endif()
