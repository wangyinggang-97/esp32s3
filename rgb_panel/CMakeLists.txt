cmake_minimum_required(VERSION 3.16)

set(IDF_TARGET "esp32s3" CACHE STRING "ATK-DNESP32S3 target")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(rgb_panel)

# esp_audio_codec 2.7.0 also passes a raw "-L <dir>" alongside its two
# imported archives. It splits at spaces in the checkout path. Both archives
# already use absolute paths, so omit just the redundant flag.
idf_component_get_property(codec espressif__esp_audio_codec COMPONENT_LIB)
foreach(prop IN ITEMS LINK_LIBRARIES INTERFACE_LINK_LIBRARIES)
    get_target_property(libs ${codec} ${prop})
    if(libs)
        list(FILTER libs EXCLUDE REGEX "-L .*/esp_audio_codec/lib/|-L .*/espressif__esp_audio_codec/lib/")
        set_property(TARGET ${codec} PROPERTY ${prop} "${libs}")
    endif()
endforeach()
