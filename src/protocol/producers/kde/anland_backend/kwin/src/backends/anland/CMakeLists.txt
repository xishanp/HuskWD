# KWin anland backend: KWin-side glue over the HuskWD presentation chain.
target_sources(kwin PRIVATE
    anland_backend.cpp
    anland_output.cpp
    anland_egl_backend.cpp
    anland_egl_layer.cpp
    anland_input_backend.cpp
)

# The shared C presentation layer is the same one Mutter consumes. It is
# symlinked from src/protocol/{libdisplay_producer,common}.
target_sources(kwin PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/libdisplay_producer/anland_device.c
    ${CMAKE_CURRENT_SOURCE_DIR}/libdisplay_producer/display_producer.c
    ${CMAKE_CURRENT_SOURCE_DIR}/common/socket_utils.c
    ${CMAKE_CURRENT_SOURCE_DIR}/libdisplay_producer/anland_scene.c
    ${CMAKE_CURRENT_SOURCE_DIR}/libdisplay_producer/anland_scene_legacy.c
    ${CMAKE_CURRENT_SOURCE_DIR}/libdisplay_producer/anland_pacing.c
    ${CMAKE_CURRENT_SOURCE_DIR}/libdisplay_producer/anland_present.c
    ${CMAKE_CURRENT_SOURCE_DIR}/libdisplay_producer/anland_buffer_registry.c
    ${CMAKE_CURRENT_SOURCE_DIR}/libdisplay_producer/anland_window_map.c
    ${CMAKE_CURRENT_SOURCE_DIR}/libdisplay_producer/anland_de_backend.c
    ${CMAKE_CURRENT_SOURCE_DIR}/libdisplay_producer/anland_audio.c
)

target_include_directories(kwin PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/libdisplay_producer
    ${CMAKE_CURRENT_SOURCE_DIR}/common
)

if (PipeWire_FOUND)
    target_link_libraries(kwin PRIVATE PkgConfig::PipeWire)
endif()
