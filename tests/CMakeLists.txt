add_test(NAME window_smoke COMMAND umbra_gap --smoke-test)
set_tests_properties(window_smoke PROPERTIES TIMEOUT 20)
add_test(NAME m2_movement_and_resize COMMAND umbra_checks --m2-test)
set_tests_properties(m2_movement_and_resize PROPERTIES TIMEOUT 20)
add_test(NAME m3_scene_snapshot COMMAND umbra_checks --m3-test)
set_tests_properties(m3_scene_snapshot PROPERTIES TIMEOUT 20)
add_test(NAME m4_spotlight_shadows COMMAND umbra_checks --m4-test)
set_tests_properties(m4_spotlight_shadows PROPERTIES TIMEOUT 20)
add_test(NAME m5_gpu_light_probes COMMAND umbra_checks --m5-test)
set_tests_properties(m5_gpu_light_probes PROPERTIES TIMEOUT 20)
add_test(NAME m6_collision_and_occlusion COMMAND umbra_checks --m6-test)
set_tests_properties(m6_collision_and_occlusion PROPERTIES TIMEOUT 20)
add_test(NAME m7_cpu_light_fallback COMMAND umbra_checks --m7-test)
set_tests_properties(m7_cpu_light_fallback PROPERTIES TIMEOUT 20)
add_test(NAME m8_grab_and_shadow_routes COMMAND umbra_checks --m8-test)
set_tests_properties(m8_grab_and_shadow_routes PROPERTIES TIMEOUT 20)
add_test(NAME m9_level_reload COMMAND umbra_checks --m9-test)
set_tests_properties(m9_level_reload PROPERTIES TIMEOUT 20)
add_test(NAME m9_level_validation
    COMMAND ${CMAKE_COMMAND}
        "-DAPP=$<TARGET_FILE:umbra_checks>"
        "-DLEVEL=${CMAKE_SOURCE_DIR}/tests/fixtures/legacy.json"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/ValidateLevels.cmake")
set_tests_properties(m9_level_validation PROPERTIES TIMEOUT 20)
add_test(NAME m10_guard_perception COMMAND umbra_checks --m10-test)
set_tests_properties(m10_guard_perception PROPERTIES TIMEOUT 20)
add_test(NAME m11_guard_hearing COMMAND umbra_checks --m11-test)
set_tests_properties(m11_guard_hearing PROPERTIES TIMEOUT 20)
add_test(NAME m12_session_flow COMMAND umbra_checks --m12-test)
set_tests_properties(m12_session_flow PROPERTIES TIMEOUT 20)
add_test(NAME m13_museum_route COMMAND umbra_checks --m13-test)
set_tests_properties(m13_museum_route PROPERTIES TIMEOUT 20)
add_test(NAME m14_fixed_monitors COMMAND umbra_checks --m14-test)
set_tests_properties(m14_fixed_monitors PROPERTIES TIMEOUT 20)
add_test(NAME m15_mixed_lights_and_shadows COMMAND umbra_checks --m15-test)
set_tests_properties(m15_mixed_lights_and_shadows PROPERTIES TIMEOUT 20)
add_test(NAME m16_volumetric_spotlight COMMAND umbra_checks --m16-test)
set_tests_properties(m16_volumetric_spotlight PROPERTIES TIMEOUT 20)
add_test(NAME m17_hdr_post_processing COMMAND umbra_checks --m17-test)
set_tests_properties(m17_hdr_post_processing PROPERTIES TIMEOUT 20)
add_test(NAME m18_museum_materials_and_animation COMMAND umbra_checks --m18-test)
set_tests_properties(m18_museum_materials_and_animation PROPERTIES TIMEOUT 20)
add_test(NAME m19_workshop_route COMMAND umbra_checks --m19-test)
set_tests_properties(m19_workshop_route PROPERTIES TIMEOUT 20)
add_test(NAME m20_reception_window COMMAND umbra_checks --m20-test)
set_tests_properties(m20_reception_window PROPERTIES TIMEOUT 20)

add_executable(obj_mesh_test ObjMeshTest.cpp ../src/render/ObjMesh.cpp)
target_compile_features(obj_mesh_test PRIVATE cxx_std_17)
target_link_options(obj_mesh_test PRIVATE -static)
add_test(NAME m21_authored_model_normals COMMAND obj_mesh_test "${check_dir}/assets/models")

add_test(NAME m22_gallery_materials COMMAND umbra_checks --m22-test)
set_tests_properties(m22_gallery_materials PROPERTIES TIMEOUT 20)

add_test(NAME m23_interior_art COMMAND umbra_checks --m23-test)
set_tests_properties(m23_interior_art PROPERTIES TIMEOUT 20)

add_test(NAME m24_event_particles COMMAND umbra_checks --m24-test)
set_tests_properties(m24_event_particles PROPERTIES TIMEOUT 20)

set(museum_v2 "${CMAKE_SOURCE_DIR}/tests/fixtures/graybox.json")
add_executable(museum_v2_geometry MuseumV2GeometryTest.cpp ../src/scene/LevelLoader.cpp
    ../src/physics/CollisionWorld.cpp ../src/app/ThirdPersonCamera.cpp)
target_include_directories(museum_v2_geometry SYSTEM PRIVATE ../third_party)
target_compile_features(museum_v2_geometry PRIVATE cxx_std_17)
target_link_options(museum_v2_geometry PRIVATE -static)
add_test(NAME m27a_level_load COMMAND umbra_checks --validate-level "${museum_v2}" museum-v2)
add_test(NAME m27a_geometry COMMAND museum_v2_geometry "${museum_v2}")
set_tests_properties(m27a_geometry PROPERTIES TIMEOUT 30)

find_program(UMBRA_NODE node)
if(UMBRA_NODE)
    add_test(NAME m30c_pbr_layers COMMAND "${UMBRA_NODE}" "${CMAKE_SOURCE_DIR}/tools/import-pbr.js" --verify)
    add_test(NAME m30b_gallery_textures COMMAND "${UMBRA_NODE}" "${CMAKE_SOURCE_DIR}/tools/author-night-textures.js" --check)
    add_test(NAME m27a_generated_level COMMAND "${UMBRA_NODE}" "${CMAKE_SOURCE_DIR}/tools/author-level-v2.js" --check)
endif()

add_test(NAME m27b_region_lighting_and_session COMMAND umbra_checks --m27b-test)
set_tests_properties(m27b_region_lighting_and_session PROPERTIES TIMEOUT 30)
add_test(NAME m28_look_exposure_invariance COMMAND umbra_checks --m28-test)
set_tests_properties(m28_look_exposure_invariance PROPERTIES TIMEOUT 30)
add_test(NAME m29_decorated_passages COMMAND museum_v2_geometry
    "${CMAKE_SOURCE_DIR}/assets/levels/museum.json" --playable)
add_test(NAME m29_imported_models COMMAND obj_mesh_test
    "${CMAKE_SOURCE_DIR}/assets/models/imported" --imported)

add_test(NAME m32e_audio COMMAND umbra_checks --m32e-test)
add_test(NAME m32d_camera COMMAND umbra_checks --m32d-test)
set_tests_properties(m32d_camera PROPERTIES TIMEOUT 90)
add_test(NAME m32c_atmosphere COMMAND umbra_checks --m32c-test)
set_tests_properties(m32c_atmosphere PROPERTIES TIMEOUT 90)
add_test(NAME m32b_wind COMMAND umbra_checks --m32b-test)
set_tests_properties(m32b_wind PROPERTIES TIMEOUT 90)
add_test(NAME m32a_environment COMMAND umbra_checks --m32a-test)
set_tests_properties(m32a_environment PROPERTIES TIMEOUT 90)
add_test(NAME m31e_results COMMAND umbra_checks --m31e-test)
set_tests_properties(m31e_results PROPERTIES TIMEOUT 60)
add_test(NAME m31d_world_hud COMMAND umbra_checks --m31d-test)
set_tests_properties(m31d_world_hud PROPERTIES TIMEOUT 45)

add_test(NAME m31c_game_hud COMMAND umbra_checks --m31c-test)
set_tests_properties(m31c_game_hud PROPERTIES TIMEOUT 45)

add_test(NAME m31b_menu_flow COMMAND umbra_checks --m31b-test)
set_tests_properties(m31b_menu_flow PROPERTIES TIMEOUT 45)

add_test(NAME m31a_title_menu COMMAND umbra_checks --m31a-test)
set_tests_properties(m31a_title_menu PROPERTIES TIMEOUT 45)

add_test(NAME m30_character_motion COMMAND umbra_checks --m30-test)
set_tests_properties(m30_character_motion PROPERTIES TIMEOUT 30)

add_test(NAME m30h_release_layout
    COMMAND ${CMAKE_COMMAND} "-DBUILD_DIR=${CMAKE_BINARY_DIR}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/ReleaseLayout.cmake")
set_tests_properties(m30h_release_layout PROPERTIES TIMEOUT 60)

# Compile the shipping input bindings, with no UMBRA_TEST_BUILD definition.
add_executable(release_input_test ReleaseInputTest.cpp ../src/app/Input.cpp)
target_compile_features(release_input_test PRIVATE cxx_std_17)
target_include_directories(release_input_test PRIVATE "${GL_LIBS_ROOT}/include")
target_link_options(release_input_test PRIVATE -static)
add_test(NAME m30h_release_input COMMAND release_input_test)
