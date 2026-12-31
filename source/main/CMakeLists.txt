if(CONFIG_BOARD_AXS15231B)
    set(board_source platform_axs15231b.c)
else()
    set(board_source platform_ws43.c)
endif()
# Modified in 2026 for an unofficial version, see NOTICE
idf_component_register(SRCS "midi_control.c" "control.c" "footswitches.c" "CH422G.c" "display.c" "display_flush.c" "dirty_areas.c" "main.c" "tonex_params.c" "SX1509.c" "display_tonex.c" "display_menu.c" "display_notice.c" "display_widgets.c" "display_tool.c" "display_scene_card.c" "display_scene_row.c" "display_save.c" "display_korean.c" "display_preset_list.c" "display_performance.c" "display_setlist.c" "display_lock.c" "display_language.c" "display_ws349.c" "display_ws349_knobs.c" "display_device.c" "display_reset.c" "display_details.c" "display_keyboard.c" "hangul_input.c" "display_case.c" "ui_language.c" "setlist.c" "setlist_storage.c" "effect_clipboard.c" "display_song.c" "display_text_editor.c" "display_setlists.c" "display_copy.c" "web_tones.c" "web_setlists.c" "display_dialog.c" "display_help.c" "display_help_korean.c" "display_help_english.c" "display_eq.c" "display_dynamics.c" "display_value_box.c" "display_eq_graph.c" "display_graph_tag.c" "eq_curve.c" "mic_perspective.c" "note_time.c" "display_echo.c" "display_echo_graph.c" "display_speaker.c" "display_mic_icon.c" "display_cabinet.c" "display_mic_field.c" "display_backup.c" "tone_scenes.c" "solo_boost.c" "cabinet_choice.c" "kept_messages.c" "web_origin.c" "tone_memory.c" "tone_sync.c" "event_log.c" "crash_record.c" "crash_catch.c" "memory_status.c" "restart_reason.c" "midi_actions.c" "bluetooth_name.c" "bluetooth_log.c" "display_tone_sync.c" "display_param.c" "display_plate.c" "display_toggle.c" "display_slider.c" "display_dial.c" "display_knobs.c" "display_knob_zoom.c" "display_knob_tap.c" "display_skin.c" "display_front.c" "display_chain.c" "display_stage.c" "display_main.c" "display_main_top.c" "images/ui_images.c" "fonts/ui_font_korean_20.c" "fonts/ui_font_korean_24.c" "fonts/ui_font_16.c" "fonts/ui_font_30.c" "fonts/ui_font_34.c" "fonts/ui_font_48.c" "fonts/ui_font_digits_160.c" "message_reassembler.c" "tone_snapshot.c" "tone_backup.c" "tone_origin.c" "skin_match.c" "skin_merge.c" "skin_order.c" "skin_words.c" "skin_names.c" "skin_choice.c" "skin_image.c" "display_skin_list.c" "display_skin_tabs.c" "tap_tempo.c" "firmware_update.c" "wifi_access.c" "preset_favorites.c" "web_extras.c"
                            "usb_comms.c" "usb_commands.c" "usb_tonex_one.c" "usb_tonex_common.c" "usb_midi_device.c" "midi_serial.c" "wifi_config.c" "midi_helper.c" "midi_parser.c" "utf8_text.c" "midi_helper_tonex.c" "midi_feedback.c"
                            "${board_source}"
                            INCLUDE_DIRS "." "./" 
                            LDFRAGMENTS "linker.lf"
)

# compressed to a seventh of their size. All browsers can read them like this
foreach(web_file index.html favicon.ico index.css language.js script.js midi_functions.js footswitch.js presets.js setlists.js events.js backup.js tones.js update.js)
    set(compressed_file "${CMAKE_CURRENT_BINARY_DIR}/web/${web_file}")
    add_custom_command(OUTPUT ${compressed_file}
                       COMMAND ${CMAKE_COMMAND} -DINPUT=${CMAKE_CURRENT_LIST_DIR}/web/${web_file} -DOUTPUT=${compressed_file} -P ${CMAKE_CURRENT_LIST_DIR}/web/compress.cmake
                       DEPENDS ${CMAKE_CURRENT_LIST_DIR}/web/${web_file} ${CMAKE_CURRENT_LIST_DIR}/web/compress.cmake)
    target_add_binary_data(${COMPONENT_LIB} ${compressed_file} BINARY)
endforeach()                           

target_include_directories(${COMPONENT_LIB} PRIVATE include "ui_generated_800x480land")

target_sources(${COMPONENT_LIB} PRIVATE "ui_generated_800x480land/ui.c" "ui_generated_800x480land/styles.c"
                           "ui_generated_800x480land/screens.c" "ui_generated_800x480land/images.c" "ui_generated_800x480land/ui_image_skin_jcm.c")

target_compile_options(${COMPONENT_LIB} PRIVATE -Werror)

# crash_catch.c is called first when the program crashes
target_link_options(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=esp_panic_handler")
