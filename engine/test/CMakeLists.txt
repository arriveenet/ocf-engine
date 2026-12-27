# ==================================================================================================
# Tests
# ==================================================================================================
add_executable(test_${TARGET}
    test_allocator.cpp
    test_apu.cpp
    test_audio_mixer.cpp
    test_audio_tracker_source.cpp
    test_base64.cpp
    test_dpcm.cpp
    test_event_dispatcher.cpp
    test_file_system.cpp
    test_geometric.cpp
    test_imgui.cpp
    test_input_system.cpp
    test_jobsystem.cpp
    test_main.cpp
    test_mat2.cpp
    test_mat3.cpp
    test_mat4.cpp
    test_noise.cpp
    test_primitive_mesh.cpp
    test_matrix_transform.cpp
    test_quat.cpp
    test_rect.cpp
    test_reference.cpp
    test_result.cpp
    test_sample_songs.cpp
    test_scene_graph.cpp
    test_scene_manager.cpp
    test_vec.cpp
    test_texture_sampler.cpp
    test_text_layout.cpp
    test_text_utility.cpp
    test_tilemap.cpp
    test_tiled_map_loader.cpp
    test_sprite_sheet.cpp
    test_sprite_animator.cpp
    test_tween.cpp
    test_song_exporter.cpp
    test_song_player.cpp
    test_song_serializer.cpp
    test_tracker_notation.cpp
    test_tracker_song.cpp
)
target_link_libraries(test_${TARGET} PRIVATE gtest ocfengine)

# For tests of the files in assets, wherever the tests run from
target_compile_definitions(test_${TARGET} PRIVATE OCF_TEST_ASSETS_DIR="${CMAKE_SOURCE_DIR}/assets")

set_target_properties(test_${TARGET} PROPERTIES FOLDER Tests)

# ==================================================================================================
#  Compiler flags
# ==================================================================================================
if (MSVC)
    target_compile_options(test_${TARGET} PRIVATE "$<$<C_COMPILER_ID:MSVC>:/utf-8>")
    target_compile_options(test_${TARGET} PRIVATE "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")
endif()
