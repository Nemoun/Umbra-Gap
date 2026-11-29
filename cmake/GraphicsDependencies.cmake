if(NOT WIN32 OR NOT MINGW)
    message(FATAL_ERROR "Umbra Gap currently targets Windows with MinGW-w64.")
endif()

set(GL_LIBS_ROOT "$ENV{GL_LIBS_ROOT}" CACHE PATH "Directory containing glew.c, include/ and lib/")
foreach(required IN ITEMS glew.c include/GL/glew.h include/GL/wglew.h include/GLFW/glfw3.h
                          lib/libglfw3dll.a lib/glfw3.dll)
    if(NOT EXISTS "${GL_LIBS_ROOT}/${required}")
        message(FATAL_ERROR "Missing ${required}. Configure with -DGL_LIBS_ROOT=<OpenGL library directory>.")
    endif()
endforeach()

add_library(umbra_glew STATIC "${GL_LIBS_ROOT}/glew.c")
target_compile_definitions(umbra_glew PUBLIC GLEW_STATIC)
target_include_directories(umbra_glew PUBLIC "${GL_LIBS_ROOT}/include")

add_library(glfw_local SHARED IMPORTED GLOBAL)
set_target_properties(glfw_local PROPERTIES
    IMPORTED_IMPLIB "${GL_LIBS_ROOT}/lib/libglfw3dll.a"
    IMPORTED_LOCATION "${GL_LIBS_ROOT}/lib/glfw3.dll"
    INTERFACE_INCLUDE_DIRECTORIES "${GL_LIBS_ROOT}/include")
