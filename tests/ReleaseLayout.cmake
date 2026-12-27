# Stage outside the working dist so development assets cannot satisfy missing files.
set(stage "${BUILD_DIR}/tests/m30h-package")
execute_process(COMMAND "${CMAKE_COMMAND}" --install "${BUILD_DIR}" --prefix "${stage}"
    OUTPUT_QUIET COMMAND_ERROR_IS_FATAL ANY)

file(GLOB_RECURSE programs RELATIVE "${stage}" "${stage}/*.exe")
foreach(item IN ITEMS assets/audio/night.wav licenses/mixkit-crickets.txt)
    if(NOT EXISTS "${stage}/${item}")
        message(FATAL_ERROR "Missing courtyard audio or credit: ${item}")
    endif()
endforeach()
file(GLOB_RECURSE levels RELATIVE "${stage}" "${stage}/*.json")
# The imported model catalogue describes meshes, not playable levels.
list(REMOVE_ITEM levels "assets/models/imported/catalog.json")
if(NOT programs STREQUAL "umbra_gap.exe" OR NOT levels STREQUAL "assets/levels/museum.json")
    message(FATAL_ERROR "Unexpected programs or levels: ${programs} / ${levels}")
endif()
file(GLOB_RECURSE fixtures RELATIVE "${CMAKE_CURRENT_LIST_DIR}/fixtures"
    "${CMAKE_CURRENT_LIST_DIR}/fixtures/assets/*")
foreach(resource IN LISTS fixtures)
    if(EXISTS "${stage}/${resource}")
        message(FATAL_ERROR "Test resource shipped: ${resource}")
    endif()
endforeach()

set(app "${stage}/umbra_gap.exe")
foreach(option IN ITEMS --museum-v2 --graybox-v2 --graybox --m19-test --validate-level)
    execute_process(COMMAND "${app}" "${option}" RESULT_VARIABLE status TIMEOUT 5 ERROR_VARIABLE error)
    if(NOT status STREQUAL "2" OR NOT error MATCHES "Usage: umbra_gap")
        message(FATAL_ERROR "Unexpected response to ${option}: ${status} ${error}")
    endif()
endforeach()
execute_process(COMMAND "${app}" --smoke-test COMMAND_ERROR_IS_FATAL ANY)
