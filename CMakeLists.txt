cmake_minimum_required(VERSION 3.20)
project(UmbraGap LANGUAGES C CXX)

include(cmake/GraphicsDependencies.cmake)

add_library(umbra_common STATIC
    src/scene/LevelLoader.cpp
    src/app/ThirdPersonCamera.cpp
    src/app/CameraSequence.cpp
    src/audio/GameAudio.cpp
    src/app/Window.cpp
    src/gameplay/PlayerController.cpp
    src/gameplay/GrabInteraction.cpp
    src/gameplay/GameSession.cpp
    src/gameplay/GuardAI.cpp
    src/gameplay/Monitor.cpp
    src/gameplay/NoiseActions.cpp
    src/gameplay/LightExposure.cpp
    src/physics/CollisionWorld.cpp
    src/render/LightProbePass.cpp
    src/render/ObjMesh.cpp
    src/render/PostProcess.cpp
    src/render/ShaderProgram.cpp
    src/render/ShadowPass.cpp
    src/render/LightUniforms.cpp
    src/render/VolumetricLightPass.cpp
    src/scene/EventParticles.cpp
    src/scene/CharacterMotion.cpp
    src/scene/World.cpp
    src/ui/GameHud.cpp
    src/ui/WorldHud.cpp
    src/ui/UiCanvas.cpp
    src/ui/TitleMenu.cpp
    src/ui/SessionPanel.cpp)
target_include_directories(umbra_common SYSTEM PUBLIC third_party)
target_include_directories(umbra_common PUBLIC src)
target_compile_features(umbra_common PUBLIC cxx_std_17)
set_target_properties(umbra_common PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(umbra_common PUBLIC umbra_glew glfw_local opengl32 gdi32 winmm shell32)

set(app_sources src/app/Settings.cpp src/app/Application.cpp src/app/Input.cpp src/render/ArtAssets.cpp src/render/Renderer.cpp)
add_executable(umbra_gap src/main.cpp ${app_sources})
set_target_properties(umbra_gap PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(umbra_gap PRIVATE umbra_common)
target_link_options(umbra_gap PRIVATE -static)

add_executable(menu_font tools/MenuFont.cpp)
target_compile_features(menu_font PRIVATE cxx_std_17)
target_link_libraries(menu_font PRIVATE gdi32)
target_link_options(menu_font PRIVATE -static)
add_custom_target(check_menu_font
    COMMAND menu_font --check assets/ui/menu.atlas
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    VERBATIM)
add_dependencies(umbra_gap check_menu_font)

set(umbra_asset_dirs audio levels models shaders textures ui)
set(copy_runtime_assets)
set(install_runtime_assets)
foreach(asset_dir IN LISTS umbra_asset_dirs)
    list(APPEND copy_runtime_assets COMMAND ${CMAKE_COMMAND} -E copy_directory
         "${CMAKE_CURRENT_SOURCE_DIR}/assets/${asset_dir}" "$<TARGET_FILE_DIR:umbra_gap>/assets/${asset_dir}")
    list(APPEND install_runtime_assets "assets/${asset_dir}")
endforeach()
add_custom_target(umbra_runtime ALL
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:glfw_local>" "$<TARGET_FILE_DIR:umbra_gap>/glfw3.dll"
    ${copy_runtime_assets}
    DEPENDS umbra_gap
    VERBATIM)

install(TARGETS umbra_gap RUNTIME DESTINATION .)
install(FILES "$<TARGET_FILE:glfw_local>" DESTINATION .)
install(DIRECTORY ${install_runtime_assets} DESTINATION assets PATTERN ".gitkeep" EXCLUDE)
install(DIRECTORY docs/licenses DESTINATION .)
install(FILES third_party/nlohmann/LICENSE.MIT DESTINATION licenses RENAME nlohmann-json.txt)

include(CTest)
if(BUILD_TESTING)
    set(check_dir "${CMAKE_CURRENT_BINARY_DIR}/checks")
    add_library(umbra_test_app STATIC ${app_sources} tests/ApplicationChecks.cpp)
    add_dependencies(umbra_test_app check_menu_font)
    target_compile_definitions(umbra_test_app PUBLIC UMBRA_TEST_BUILD)
    target_link_libraries(umbra_test_app PUBLIC umbra_common)
    add_executable(umbra_checks tests/main.cpp)
    add_executable(museum-audit EXCLUDE_FROM_ALL tools/museum-audit.cpp)
    target_compile_options(museum-audit PRIVATE -fno-access-control)
    target_link_options(museum-audit PRIVATE -Wl,--wrap=glDrawArrays,--wrap=glDrawElements)
    set_target_properties(umbra_test_app umbra_checks museum-audit PROPERTIES CXX_EXTENSIONS OFF)

    set(copy_check_assets)
    foreach(asset_dir IN LISTS umbra_asset_dirs)
        list(APPEND copy_check_assets COMMAND ${CMAKE_COMMAND} -E copy_directory
             "${CMAKE_CURRENT_SOURCE_DIR}/assets/${asset_dir}" "${check_dir}/assets/${asset_dir}")
    endforeach()
    add_custom_target(umbra_fixtures
        COMMAND ${CMAKE_COMMAND} -E make_directory "${check_dir}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:glfw_local>" "${check_dir}/glfw3.dll"
        ${copy_check_assets}
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures" "${check_dir}"
        VERBATIM)
    foreach(target IN ITEMS umbra_checks museum-audit)
        add_dependencies(${target} umbra_fixtures)
        set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${check_dir}")
        target_link_libraries(${target} PRIVATE umbra_test_app)
        target_link_options(${target} PRIVATE -static)
    endforeach()
    add_subdirectory(tests)
endif()
