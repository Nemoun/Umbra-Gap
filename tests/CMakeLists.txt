add_test(NAME window_smoke COMMAND umbra_gap --smoke-test)
set_tests_properties(window_smoke PROPERTIES TIMEOUT 20)
add_test(NAME m2_movement_and_resize COMMAND umbra_gap --m2-test)
set_tests_properties(m2_movement_and_resize PROPERTIES TIMEOUT 20)
