add_test(NAME window_smoke COMMAND umbra_gap --smoke-test)
set_tests_properties(window_smoke PROPERTIES TIMEOUT 20)
