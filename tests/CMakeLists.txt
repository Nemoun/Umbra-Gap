add_test(NAME window_smoke COMMAND umbra_gap --smoke-test)
set_tests_properties(window_smoke PROPERTIES TIMEOUT 20)
add_test(NAME m2_movement_and_resize COMMAND umbra_gap --m2-test)
set_tests_properties(m2_movement_and_resize PROPERTIES TIMEOUT 20)
add_test(NAME m3_scene_snapshot COMMAND umbra_gap --m3-test)
set_tests_properties(m3_scene_snapshot PROPERTIES TIMEOUT 20)
add_test(NAME m4_spotlight_shadows COMMAND umbra_gap --m4-test)
set_tests_properties(m4_spotlight_shadows PROPERTIES TIMEOUT 20)
add_test(NAME m5_gpu_light_probes COMMAND umbra_gap --m5-test)
set_tests_properties(m5_gpu_light_probes PROPERTIES TIMEOUT 20)
add_test(NAME m6_collision_and_occlusion COMMAND umbra_gap --m6-test)
set_tests_properties(m6_collision_and_occlusion PROPERTIES TIMEOUT 20)
add_test(NAME m7_cpu_light_fallback COMMAND umbra_gap --m7-test)
set_tests_properties(m7_cpu_light_fallback PROPERTIES TIMEOUT 20)
add_test(NAME m8_grab_and_shadow_routes COMMAND umbra_gap --m8-test)
set_tests_properties(m8_grab_and_shadow_routes PROPERTIES TIMEOUT 20)
add_test(NAME m9_level_reload COMMAND umbra_gap --m9-test)
set_tests_properties(m9_level_reload PROPERTIES TIMEOUT 20)
add_test(NAME m9_level_validation
    COMMAND ${CMAKE_COMMAND}
        "-DAPP=$<TARGET_FILE:umbra_gap>"
        "-DLEVEL=${CMAKE_SOURCE_DIR}/assets/levels/museum.json"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/ValidateLevels.cmake")
set_tests_properties(m9_level_validation PROPERTIES TIMEOUT 20)
