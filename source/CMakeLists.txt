# Modified in 2026 for an unofficial version, see NOTICE
cmake_minimum_required(VERSION 3.16)

# This allows building development and production configs side by side,
# without having them influence each other.
set(SDKCONFIG "${CMAKE_BINARY_DIR}/sdkconfig")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Force Ninja to use response files so command lines stay under the Windows limit
set(CMAKE_NINJA_FORCE_RESPONSE_FILE ON CACHE INTERNAL "")

# shown in the boot log, on the web page and in the manual
set(PROJECT_VER "0.2.0-jc3248w535.1")
project(TonexController)

# Flash the custom skins partition
set(partition skins)
idf_build_get_property(project_dir PROJECT_DIR)
set(image_file ${project_dir}/skin_images/16bit/skins.bin)
partition_table_get_partition_info(offset "--partition-name ${partition}" "offset")
esptool_py_flash_target_image(flash "${partition}" "${offset}" "${image_file}")
